#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

// --- Mobile Hotspot Credentials ---
const char* WIFI_SSID = "Prateek";
const char* WIFI_PASS = "justdoelectronics";

// --- Pin Definitions ---
#define TRIG_PIN 26
#define ECHO_PIN 27
#define FLOAT_PIN 25     
#define BUZZER_PIN 14
#define RELAY_PIN 33    
#define GSM_RX 16       
#define GSM_TX 17       


const int FLOAT_TRIGGER_STATE = HIGH;

const bool RELAY_ACTIVE_LOW = true;

LiquidCrystal_I2C lcd(0x27, 16, 2);
HardwareSerial gsmSerial(2);
WebServer server(80);
Preferences preferences;

String targetPhone = "+91xxxxxxxxx";
int damDepthCm = 100;
int thresholdLevel = 80;
bool gateOpen = false;

float currentDistanceCm = 100.0;
int currentLevelPct = 0;
bool thresholdCrossed = false;
bool floatTriggered = false;
bool isCritical = false;
bool smsSent = false;
int gsmSignal = 0;

unsigned long lastCheckTime = 0;
unsigned long lastGsmPoll = 0;
unsigned long lastBuzzerToggle = 0;
bool buzzerState = false;
String gsmRxBuffer = "";

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32 Dam Monitoring & Female Voice Alert GUI</title>
<style>
  :root {
    --bg: #0f172a; --card: #1e293b; --text: #f8fafc; --muted: #94a3b8;
    --safe: #10b981; --warn: #f59e0b; --danger: #ef4444; --water: #0284c7;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; font-family: 'Segoe UI', system-ui, sans-serif; }
  body { background: var(--bg); color: var(--text); padding: 16px; max-width: 980px; margin: auto; }
  header { display: flex; justify-content: space-between; align-items: center; border-bottom: 1px solid #334155; padding-bottom: 12px; margin-bottom: 18px; flex-wrap: wrap; gap: 10px; }
  .title-blk h1 { font-size: 1.35rem; letter-spacing: 0.5px; }
  .title-blk p { font-size: 0.84rem; color: var(--muted); }
  .hdr-right { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; }
  .badge { padding: 7px 14px; border-radius: 999px; font-weight: 700; font-size: 0.82rem; background: var(--safe); color: #fff; }
  .voice-select { padding: 6px 10px; border-radius: 8px; border: 1px solid #475569; background: #1e293b; color: #38bdf8; font-size: 0.78rem; font-weight: 600; max-width: 210px; }
  .voice-btn { padding: 7px 13px; border-radius: 999px; border: 1px solid #ec4899; background: #db2777; color: #fff; font-weight: 700; font-size: 0.8rem; cursor: pointer; transition: 0.2s; }
  .voice-btn:hover { background: #be185d; }
  .voice-btn.muted { background: #334155; border-color: #64748b; color: var(--muted); }

  /* Emergency Voice Banner */
  .voice-banner { display: none; background: rgba(239, 68, 68, 0.18); border: 1px solid var(--danger); color: #fecaca; padding: 10px 14px; border-radius: 10px; margin-bottom: 16px; font-size: 0.88rem; font-weight: 600; align-items: center; justify-content: space-between; gap: 10px; }

  .grid { display: grid; grid-template-columns: 1.25fr 1fr; gap: 20px; }
  @media (max-width: 740px) { .grid { grid-template-columns: 1fr; } }
  .card { background: var(--card); border-radius: 14px; padding: 20px; border: 1px solid #334155; box-shadow: 0 8px 20px rgba(0,0,0,0.3); }
  .card h2 { font-size: 1.02rem; color: #38bdf8; margin-bottom: 14px; text-transform: uppercase; letter-spacing: 0.8px; }
  
  /* Dam Graphic Visualizer */
  .dam-stage { position: relative; height: 320px; background: #090d16; border-radius: 12px; overflow: hidden; border: 2px solid #475569; }
  .sensor-bridge { position: absolute; top: 0; left: 50%; transform: translateX(-50%); background: #334155; padding: 6px 16px; border-radius: 0 0 10px 10px; font-size: 0.75rem; font-weight: 700; z-index: 6; border: 1px solid #64748b; color: #38bdf8; }
  .sonic-cone { position: absolute; top: 28px; left: 50%; transform: translateX(-50%); width: 0; height: 0; border-left: 35px solid transparent; border-right: 35px solid transparent; border-bottom: 290px solid rgba(56, 189, 248, 0.08); z-index: 2; pointer-events: none; }
  
  /* Concrete Dam Walls */
  .wall-left { position: absolute; left: 0; bottom: 0; width: 32px; height: 270px; background: linear-gradient(90deg, #475569, #64748b); z-index: 4; border-right: 2px solid #94a3b8; }
  .wall-right { position: absolute; right: 0; bottom: 0; width: 45px; height: 270px; background: linear-gradient(90deg, #64748b, #475569); z-index: 4; border-left: 2px solid #94a3b8; }
  
  /* Animated Spillway Gate on Bottom Right Wall */
  .gate-slot { position: absolute; right: 0; bottom: 0; width: 45px; height: 95px; background: #0f172a; z-index: 5; border-top: 2px solid #94a3b8; overflow: hidden; }
  .gate-door { width: 100%; height: 100%; background: repeating-linear-gradient(45deg, #f59e0b, #f59e0b 8px, #d97706 8px, #d97706 16px); transition: transform 0.5s ease; border-left: 3px solid #fef08a; }
  .gate-stream { position: absolute; right: 0; bottom: 0; width: 45px; height: 65px; background: linear-gradient(90deg, #0284c7, #38bdf8); opacity: 0; transition: 0.4s; z-index: 4; }

  /* Float Sensor on Dam Side */
  .float-mount { position: absolute; right: 45px; top: 65px; z-index: 7; display: flex; align-items: center; }
  .float-arm { width: 22px; height: 4px; background: #cbd5e1; }
  .float-bob { width: 20px; height: 20px; border-radius: 50%; background: var(--safe); border: 2px solid #fff; transition: 0.3s; box-shadow: 0 0 8px var(--safe); }
  .float-tag { position: absolute; right: 75px; top: 62px; z-index: 7; font-size: 0.75rem; background: rgba(15,23,42,0.85); padding: 3px 8px; border-radius: 4px; border: 1px solid #475569; white-space: nowrap; }
  
  /* Threshold Line */
  .thresh-line { position: absolute; left: 32px; right: 45px; border-top: 2px dashed rgba(245, 158, 11, 0.75); z-index: 5; font-size: 0.7rem; color: var(--warn); padding-left: 6px; pointer-events: none; transition: bottom 0.4s; }

  /* Rising Water Animation */
  .water-body { position: absolute; bottom: 0; left: 32px; right: 45px; height: 0%; background: linear-gradient(180deg, rgba(56,189,248,0.85) 0%, rgba(2,132,199,0.95) 100%); transition: height 0.5s ease; z-index: 3; border-top: 3px solid #bae6fd; }
  .water-pct { position: absolute; width: 100%; text-align: center; bottom: 45%; z-index: 8; font-size: 2.3rem; font-weight: 800; text-shadow: 0 2px 10px rgba(0,0,0,0.85); }

  /* Telemetry Cards */
  .metrics { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; margin-top: 14px; }
  .m-box { background: #0f172a; padding: 10px 12px; border-radius: 8px; border: 1px solid #334155; }
  .m-label { font-size: 0.75rem; color: var(--muted); }
  .m-val { font-size: 1.1rem; font-weight: 700; margin-top: 3px; }

  /* Relay Gate Control Panel */
  .gate-ctrl-box { background: #0f172a; border: 1px solid #334155; padding: 14px; border-radius: 10px; margin-bottom: 18px; }
  .gate-header { display: flex; justify-content: space-between; align-items: center; margin-bottom: 10px; }
  .btn-row { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; }
  .btn-open { background: var(--safe); color: #fff; font-weight: 700; padding: 11px; border: none; border-radius: 8px; cursor: pointer; }
  .btn-close { background: var(--danger); color: #fff; font-weight: 700; padding: 11px; border: none; border-radius: 8px; cursor: pointer; }
  .btn-open:hover, .btn-close:hover { opacity: 0.9; }

  /* EEPROM Settings Form */
  .form-group { margin-bottom: 12px; }
  label { display: block; font-size: 0.82rem; color: var(--muted); margin-bottom: 5px; }
  input { width: 100%; padding: 10px 12px; border-radius: 8px; border: 1px solid #475569; background: #0f172a; color: #fff; font-size: 0.95rem; }
  .btn-save { width: 100%; padding: 12px; border-radius: 8px; border: none; background: #0284c7; color: #fff; font-weight: 700; font-size: 0.95rem; cursor: pointer; transition: 0.2s; margin-top: 4px; }
  .btn-save:hover { background: #0369a1; }
  .toast { margin-top: 10px; font-size: 0.85rem; text-align: center; color: var(--safe); display: none; }
</style>
</head>
<body>
  <header>
    <div class="title-blk">
      <h1>DAM MONITORING</h1>
      <p>Dual-Confirmation Safety Interlock: Threshold + Float Switch</p>
    </div>
    <div class="hdr-right">
      <select id="voiceSelect" class="voice-select" title="Select Female Voice"></select>
      <button id="voiceToggleBtn" class="voice-btn" onclick="activateOrToggleVoice()">👩🔊 Activate Voice (Tap Here)</button>
      <div id="sysBadge" class="badge">SYSTEM SAFE</div>
    </div>
  </header>

  <div id="voiceBanner" class="voice-banner">
    <span>👩🔊 <b>VOICE ALERT ACTIVE:</b> Level crossed Threshold AND Float Sensor is HIGH!</span>
    <button onclick="speakAlertNow()" style="background:#ef4444; color:#fff; border:none; padding:6px 12px; border-radius:6px; cursor:pointer; font-weight:700;">Speak Alert Now</button>
  </div>

  <div class="grid">
    <!-- Left Column: Visual Dam Graphic -->
    <div class="card">
      <h2>Live Dam</h2>
      <div class="dam-stage">
        <div class="sensor-bridge">HC-SR04 ULTRASONIC</div>
        <div class="sonic-cone"></div>
        <div class="wall-left"></div>
        <div class="wall-right"></div>

        <!-- Animated Spillway Gate on Bottom Right -->
        <div class="gate-slot">
          <div class="gate-stream" id="gateStream"></div>
          <div class="gate-door" id="gateDoor"></div>
        </div>

        <div class="float-tag" id="floatTag">Float Sensor: SAFE</div>
        <div class="float-mount">
          <div class="float-bob" id="floatBob"></div>
          <div class="float-arm"></div>
        </div>

        <div class="thresh-line" id="threshLine" style="bottom: 80%;">Threshold (80%)</div>
        <div class="water-pct" id="waterPctTxt">0%</div>
        <div class="water-body" id="waterFill"></div>
      </div>

      <div class="metrics">
        <div class="m-box">
          <div class="m-label">Ultrasonic Distance</div>
          <div class="m-val" id="distTxt">-- cm</div>
        </div>
        <div class="m-box">
          <div class="m-label">Side Float Switch</div>
          <div class="m-val" id="floatTxt">SAFE (LOW)</div>
        </div>
        <div class="m-box">
          <div class="m-label">GSM Signal Strength</div>
          <div class="m-val" id="gsmTxt">-- %</div>
        </div>
        <div class="m-box">
          <div class="m-label">Spillway Gate Relay</div>
          <div class="m-val" id="gateTxt">CLOSED (OFF)</div>
        </div>
      </div>
    </div>

    <!-- Right Column: Gate Relay Control & EEPROM Configuration -->
    <div class="card">
      <h2>Spillway Gate</h2>
      <div class="gate-ctrl-box">
        <div class="gate-header">
          <span style="font-size: 0.85rem; color: var(--muted);">Current Gate State:</span>
          <strong id="gateBadge" style="color: var(--danger); font-size: 0.95rem;">GATE CLOSED (OFF)</strong>
        </div>
        <div class="btn-row">
          <button type="button" class="btn-open" onclick="setGate(1)">OPEN GATE (ON)</button>
          <button type="button" class="btn-close" onclick="setGate(0)">CLOSE GATE (OFF)</button>
        </div>
      </div>

      <h2>EEPROM Saved Configuration</h2>
      <form id="cfgForm" onsubmit="saveSettings(event)">
        <div class="form-group">
          <label>GSM Alert Mobile Number (with Country Code)</label>
          <input type="text" id="phoneInput" placeholder="+919975617490" required>
        </div>
        <div class="form-group">
          <label>Total Dam Depth (Sensor to Floor in cm)</label>
          <input type="number" id="depthInput" min="10" max="500" required>
        </div>
        <div class="form-group">
          <label>Warning Level Threshold (%)</label>
          <input type="number" id="threshInput" min="5" max="100" required>
        </div>
        <button type="submit" class="btn-save">Save to ESP32 EEPROM</button>
        <div id="saveToast" class="toast">Saved to EEPROM! Persists after power-off.</div>
      </form>
    </div>
  </div>

<script>
  let formInitialized = false;
  let voiceEnabled = true;
  let voiceUnlocked = false;
  let lastVoiceTime = 0;
  let latestLevel = 0;
  let availableVoices = [];
  let audioCtx = null;

  // 1. Load & Prioritize Smooth Female Voices
  function loadFemaleVoices() {
    if (!('speechSynthesis' in window)) return;
    const rawVoices = window.speechSynthesis.getVoices();
    if (!rawVoices.length) return;

    availableVoices = rawVoices;
    const select = document.getElementById('voiceSelect');
    const prevVal = select.value;
    select.innerHTML = '';

    const femaleKeywords = [
      'female', 'woman', 'samantha', 'victoria', 'karen', 'moira', 'tessa',
      'veena', 'lekha', 'heera', 'kalpana', 'neerja', 'swara', 'zira',
      'aria', 'jenny', 'sonia', 'hazel', 'susan', 'linda', 'google हिन्दी',
      'google uk english female', 'google us english'
    ];

    let bestIndex = 0;
    let bestScore = -1;

    rawVoices.forEach((v, idx) => {
      const opt = document.createElement('option');
      opt.value = idx;
      opt.textContent = v.name + ' (' + v.lang + ')';
      select.appendChild(opt);

      const nameLow = v.name.toLowerCase();
      const langLow = v.lang.toLowerCase();
      let score = 0;

      if (langLow.includes('en-in') || langLow.includes('en-gb') || langLow.includes('en-us') || langLow.includes('hi-in')) {
        score += 3;
      }
      if (langLow.includes('en-in')) score += 2;

      femaleKeywords.forEach(k => {
        if (nameLow.includes(k)) score += 6;
      });

      if (nameLow.includes('male') && !nameLow.includes('female')) score -= 10;
      if (nameLow.includes('david') || nameLow.includes('mark') || nameLow.includes('ravi') || nameLow.includes('daniel')) score -= 8;

      if (score > bestScore) {
        bestScore = score;
        bestIndex = idx;
      }
    });

    select.value = prevVal !== '' ? prevVal : bestIndex;
  }

  if ('speechSynthesis' in window) {
    loadFemaleVoices();
    window.speechSynthesis.onvoiceschanged = loadFemaleVoices;
  }

  // 2. Loud Dual-Tone Pre-Announcement Chime
  function playLoudChime(callback) {
    try {
      if (!audioCtx) {
        const AudioContextClass = window.AudioContext || window.webkitAudioContext;
        audioCtx = new AudioContextClass();
      }
      if (audioCtx.state === 'suspended') {
        audioCtx.resume();
      }

      const now = audioCtx.currentTime;
      const osc = audioCtx.createOscillator();
      const gain = audioCtx.createGain();

      osc.type = 'sine';
      osc.frequency.setValueAtTime(880, now);
      osc.frequency.setValueAtTime(1174.66, now + 0.18);

      gain.gain.setValueAtTime(0.35, now);
      gain.gain.exponentialRampToValueAtTime(0.001, now + 0.45);

      osc.connect(gain);
      gain.connect(audioCtx.destination);

      osc.start(now);
      osc.stop(now + 0.45);
      setTimeout(callback, 460);
    } catch (e) {
      callback();
    }
  }

  // 3. Smooth & Loud Ladies Voice Synthesizer
  function speakLadiesSmooth(message, withChime = true) {
    if (!voiceEnabled || !('speechSynthesis' in window)) return;

    const runSpeech = () => {
      window.speechSynthesis.cancel();
      const utter = new SpeechSynthesisUtterance(message);

      const select = document.getElementById('voiceSelect');
      if (availableVoices.length > 0 && select.value !== '') {
        const chosen = availableVoices[parseInt(select.value)];
        if (chosen) {
          utter.voice = chosen;
          utter.lang = chosen.lang;
        }
      } else {
        utter.lang = 'en-IN';
      }

      utter.volume = 1.0; // Maximum volume (100%)
      utter.rate = 0.92;  // Smooth, natural articulation
      utter.pitch = 1.12; // Clear feminine pitch

      window.speechSynthesis.speak(utter);
    };

    if (withChime) {
      playLoudChime(runSpeech);
    } else {
      runSpeech();
    }
  }

  function speakAlertNow() {
    const smoothMsg = "Attention please. Emergency Dam Alert! Water level has crossed the warning threshold and triggered the safety float sensor. Current reservoir level is " + latestLevel + " percent. Please open the spillway gate immediately.";
    speakLadiesSmooth(smoothMsg, true);
  }

  function activateOrToggleVoice() {
    const btn = document.getElementById('voiceToggleBtn');
    if (!voiceUnlocked) {
      voiceUnlocked = true;
      voiceEnabled = true;
      loadFemaleVoices();
      speakLadiesSmooth("Hello! Ladies voice alert system is now active, loud, and ready for dam monitoring.", true);
      btn.innerText = "👩🔊 Ladies Voice: ON (Tap to Mute)";
      btn.classList.remove('muted');
      return;
    }

    voiceEnabled = !voiceEnabled;
    if (voiceEnabled) {
      btn.innerText = "👩🔊 Ladies Voice: ON (Tap to Mute)";
      btn.classList.remove('muted');
      speakLadiesSmooth("Ladies voice alert enabled.", false);
    } else {
      window.speechSynthesis.cancel();
      btn.innerText = "🔇 Ladies Voice: MUTED";
      btn.classList.add('muted');
    }
  }

  async function pollTelemetry() {
    try {
      const res = await fetch('/api/status');
      const d = await res.json();

      latestLevel = d.level;

      // Update Water Level Graphic
      document.getElementById('waterFill').style.height = (d.level * 0.84) + '%';
      document.getElementById('waterPctTxt').innerText = d.level + '%';
      document.getElementById('distTxt').innerText = d.distance.toFixed(1) + ' cm';
      document.getElementById('gsmTxt').innerText = d.gsmPct + '% (CSQ:' + d.csq + ')';

      // Update Threshold Line
      const tLine = document.getElementById('threshLine');
      tLine.style.bottom = (d.threshold * 0.84) + '%';
      tLine.innerText = 'Threshold (' + d.threshold + '%)';

      // Update Float Switch Graphic & Trigger Voice Alert ONLY when d.critical is true (Threshold + Float)
      const bob = document.getElementById('floatBob');
      const fTag = document.getElementById('floatTag');
      const fTxt = document.getElementById('floatTxt');
      const vBanner = document.getElementById('voiceBanner');

      if (d.critical) {
        // BOTH Ultrasonic >= Threshold AND Float == HIGH -> Full Emergency Alert
        bob.style.background = 'var(--danger)';
        bob.style.boxShadow = '0 0 14px var(--danger)';
        fTag.innerText = 'Float: HIGH (ALERT!)';
        fTag.style.borderColor = 'var(--danger)';
        fTxt.innerText = 'CROSSED (ALERT!)';
        fTxt.style.color = 'var(--danger)';
        vBanner.style.display = 'flex';

        const now = Date.now();
        if (now - lastVoiceTime > 11000) {
          lastVoiceTime = now;
          speakAlertNow();
        }
      } else if (d.floatTrig && !d.threshCrossed) {
        // Float is HIGH, but Ultrasonic is BELOW Threshold -> Alert Blocked!
        bob.style.background = 'var(--warn)';
        bob.style.boxShadow = '0 0 10px var(--warn)';
        fTag.innerText = 'Float: HIGH (Lvl Low - No Alert)';
        fTag.style.borderColor = 'var(--warn)';
        fTxt.innerText = 'HIGH (WAITING LVL)';
        fTxt.style.color = 'var(--warn)';
        vBanner.style.display = 'none';
        lastVoiceTime = 0;
      } else {
        // Float is LOW (SAFE)
        bob.style.background = 'var(--safe)';
        bob.style.boxShadow = '0 0 8px var(--safe)';
        fTag.innerText = 'Float: SAFE';
        fTag.style.borderColor = '#475569';
        fTxt.innerText = 'SAFE (LOW)';
        fTxt.style.color = 'var(--safe)';
        vBanner.style.display = 'none';
        lastVoiceTime = 0;
      }

      // Update Spillway Gate Relay Graphic & Status
      const gDoor = document.getElementById('gateDoor');
      const gStream = document.getElementById('gateStream');
      const gTxt = document.getElementById('gateTxt');
      const gBadge = document.getElementById('gateBadge');
      if (d.gateOpen) {
        gDoor.style.transform = 'translateY(-85%)';
        gStream.style.opacity = '1';
        gTxt.innerText = 'OPEN';
        gTxt.style.color = 'var(--safe)';
        gBadge.innerText = 'GATE OPEN (ON)';
        gBadge.style.color = 'var(--safe)';
      } else {
        gDoor.style.transform = 'translateY(0%)';
        gStream.style.opacity = '0';
        gTxt.innerText = 'CLOSED (RELAY OFF)';
        gTxt.style.color = 'var(--muted)';
        gBadge.innerText = 'GATE CLOSED (OFF)';
        gBadge.style.color = 'var(--danger)';
      }

      // Update System Status Badge
      const badge = document.getElementById('sysBadge');
      if (d.critical) {
        badge.style.background = 'var(--danger)';
        badge.innerText = 'CRITICAL ALERT!';
      } else if (d.threshCrossed) {
        badge.style.background = 'var(--warn)';
        badge.innerText = 'THRESHOLD CROSSED (WAIT FLOAT)';
      } else {
        badge.style.background = 'var(--safe)';
        badge.innerText = 'SYSTEM SAFE';
      }

      // Populate EEPROM values into form once on page load
      if (!formInitialized) {
        document.getElementById('phoneInput').value = d.phone;
        document.getElementById('depthInput').value = d.depth;
        document.getElementById('threshInput').value = d.threshold;
        formInitialized = true;
      }
    } catch (e) {
      console.error('Telemetry fetch error:', e);
    }
  }

  async function setGate(stateVal) {
    const params = new URLSearchParams();
    params.append('state', stateVal);
    await fetch('/api/gate', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: params.toString()
    });
    if (voiceEnabled) {
      speakLadiesSmooth(stateVal === 1 ? "Spillway gate is now opening." : "Spillway gate is now closing.", false);
    }
    pollTelemetry();
  }

  async function saveSettings(e) {
    e.preventDefault();
    const params = new URLSearchParams();
    params.append('phone', document.getElementById('phoneInput').value.trim());
    params.append('depth', document.getElementById('depthInput').value);
    params.append('threshold', document.getElementById('threshInput').value);

    const res = await fetch('/api/settings', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: params.toString()
    });

    if (res.ok) {
      const toast = document.getElementById('saveToast');
      toast.style.display = 'block';
      if (voiceEnabled) {
        speakLadiesSmooth("Configuration saved to memory.", false);
      }
      setTimeout(() => { toast.style.display = 'none'; }, 3500);
      pollTelemetry();
    }
  }

  setInterval(pollTelemetry, 1000);
  pollTelemetry();
</script>
</body>
</html>
)rawliteral";

// Function Prototypes
void setGateRelay(bool openState, bool notifySms);
void checkIncomingGSM();
float getDistanceCM();
int getGsmSignalStrength();
void sendSMS(const char* phone, const char* message);
void updateDisplay(int levelPct, bool floatTrig, bool gateState, int csq);
void setupWebServer();

void setup() {
  Serial.begin(115200);
  gsmSerial.begin(9600, SERIAL_8N1, GSM_RX, GSM_TX);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(FLOAT_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  preferences.begin("dam_cfg", false);
  targetPhone = preferences.getString("phone", "+919975617490");
  damDepthCm = preferences.getInt("depth", 100);
  thresholdLevel = preferences.getInt("thresh", 80);
  gateOpen = preferences.getBool("gate", false);

  setGateRelay(gateOpen, false);

  Serial.println("--- EEPROM Loaded Settings ---");
  Serial.println("Target Phone: " + targetPhone);
  Serial.printf("Dam Depth: %d cm | Threshold: %d%% | Gate Open: %s\n",
                damDepthCm, thresholdLevel, gateOpen ? "YES" : "NO");

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("CONNECTING WIFI");
  lcd.setCursor(0, 1);
  lcd.print(WIFI_SSID);


  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - wifiStart) < 15000) {
    delay(500);
    Serial.print(".");
  }

  lcd.clear();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected! Dashboard IP: " + WiFi.localIP().toString());
    lcd.setCursor(0, 0);
    lcd.print("GUI IP ADDRESS:");
    lcd.setCursor(0, 1);
    lcd.print(WiFi.localIP().toString());
    delay(4000);
  } else {
    Serial.println("\nHotspot timeout. Running offline monitoring.");
    lcd.setCursor(0, 0);
    lcd.print("WIFI TIMEOUT!");
    lcd.setCursor(0, 1);
    lcd.print("Offline Mode ON");
    delay(2000);
  }

  setupWebServer();

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("DAM MONITOR INIT");
  lcd.setCursor(0, 1);
  lcd.print("Wait for GSM...");

  delay(2500);
  gsmSerial.println("AT");
  delay(500);
  gsmSerial.println("AT+CMGF=1"); 
  delay(500);
  gsmSerial.println("AT+CNMI=2,2,0,0,0");
  delay(500);

  gsmSignal = getGsmSignalStrength();
  lcd.clear();
}

void loop() {

  server.handleClient();

  checkIncomingGSM();

  unsigned long currentMillis = millis();

  if (currentMillis - lastGsmPoll >= 10000) {
    lastGsmPoll = currentMillis;
    gsmSignal = getGsmSignalStrength();
  }

  if (currentMillis - lastCheckTime >= 500) {
    lastCheckTime = currentMillis;

    currentDistanceCm = getDistanceCM();

    float waterHeight = damDepthCm - currentDistanceCm;
    if (waterHeight < 0) waterHeight = 0;
    if (waterHeight > damDepthCm) waterHeight = damDepthCm;
    currentLevelPct = (int)((waterHeight / (float)damDepthCm) * 100.0);

    thresholdCrossed = (currentLevelPct >= thresholdLevel);

    floatTriggered = (digitalRead(FLOAT_PIN) == FLOAT_TRIGGER_STATE);

    isCritical = thresholdCrossed && floatTriggered;

    if (isCritical) {
      if (!smsSent) {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("CRITICAL ALERT!");
        lcd.setCursor(0, 1);
        lcd.print("Sending SMS...");

        char alertMsg[160];
        snprintf(alertMsg, sizeof(alertMsg),
                 "DAM ALERT: Level crossed %d%% Threshold (Now: %d%%) AND Float Sensor is HIGH! Reply 'GATE ON' to open gate.",
                 thresholdLevel, currentLevelPct);

        sendSMS(targetPhone.c_str(), alertMsg);
        smsSent = true; 
        lcd.clear();
      }
    } else {
     
      smsSent = false;
      digitalWrite(BUZZER_PIN, LOW);
      buzzerState = false;
    }

    updateDisplay(currentLevelPct, floatTriggered, gateOpen, gsmSignal);
  }

  if (isCritical) {
    if (currentMillis - lastBuzzerToggle >= 250) {
      lastBuzzerToggle = currentMillis;
      buzzerState = !buzzerState;
      digitalWrite(BUZZER_PIN, buzzerState ? HIGH : LOW);
    }
  }
}

void setGateRelay(bool openState, bool notifySms) {
  gateOpen = openState;
  preferences.putBool("gate", gateOpen); 

  if (RELAY_ACTIVE_LOW) {
    digitalWrite(RELAY_PIN, gateOpen ? LOW : HIGH);
  } else {
    digitalWrite(RELAY_PIN, gateOpen ? HIGH : LOW);
  }

  Serial.printf("Spillway Gate Relay -> %s\n", gateOpen ? "OPEN (ON)" : "CLOSED (OFF)");

  if (notifySms) {
    char reply[100];
    snprintf(reply, sizeof(reply), "DAM STATUS: Spillway Gate is now %s. Current Water Level: %d%%.",
             gateOpen ? "OPEN (ON)" : "CLOSED (OFF)", currentLevelPct);
    sendSMS(targetPhone.c_str(), reply);
  }
}


void checkIncomingGSM() {
  while (gsmSerial.available()) {
    char c = gsmSerial.read();
    gsmRxBuffer += c;

    if (c == '\n') {
      String line = gsmRxBuffer;
      line.toUpperCase();
      gsmRxBuffer = "";

      if (line.indexOf("GATE ON") != -1 || line.indexOf("GATE OPEN") != -1 || line.indexOf("#OPEN") != -1) {
        Serial.println("SMS Command Received: OPEN GATE");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("SMS CMD RECEIVED");
        lcd.setCursor(0, 1);
        lcd.print("GATE: OPEN (ON)");
        setGateRelay(true, true);
        delay(1000);
        lcd.clear();
      }
  
      else if (line.indexOf("GATE OFF") != -1 || line.indexOf("GATE CLOSE") != -1 || line.indexOf("#CLOSE") != -1) {
        Serial.println("SMS Command Received: CLOSE GATE");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("SMS CMD RECEIVED");
        lcd.setCursor(0, 1);
        lcd.print("GATE: CLOSE(OFF)");
        setGateRelay(false, true);
        delay(1000);
        lcd.clear();
      }
    }
  }

  if (gsmRxBuffer.length() > 250) {
    gsmRxBuffer = "";
  }
}

void setupWebServer() {
  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html", INDEX_HTML);
  });

  server.on("/api/status", HTTP_GET, []() {
    int sigPct = (gsmSignal > 0 && gsmSignal <= 31) ? map(gsmSignal, 0, 31, 0, 100) : 0;
    String json = "{";
    json += "\"level\":" + String(currentLevelPct) + ",";
    json += "\"distance\":" + String(currentDistanceCm, 1) + ",";
    json += "\"threshCrossed\":" + String(thresholdCrossed ? "true" : "false") + ",";
    json += "\"floatTrig\":" + String(floatTriggered ? "true" : "false") + ",";
    json += "\"critical\":" + String(isCritical ? "true" : "false") + ",";
    json += "\"gateOpen\":" + String(gateOpen ? "true" : "false") + ",";
    json += "\"smsSent\":" + String(smsSent ? "true" : "false") + ",";
    json += "\"csq\":" + String(gsmSignal) + ",";
    json += "\"gsmPct\":" + String(sigPct) + ",";
    json += "\"phone\":\"" + targetPhone + "\",";
    json += "\"depth\":" + String(damDepthCm) + ",";
    json += "\"threshold\":" + String(thresholdLevel);
    json += "}";
    server.send(200, "application/json", json);
  });

  server.on("/api/gate", HTTP_POST, []() {
    if (server.hasArg("state")) {
      bool newState = (server.arg("state").toInt() == 1);
      setGateRelay(newState, false);
    }
    server.send(200, "application/json", "{\"status\":\"ok\"}");
  });

  server.on("/api/settings", HTTP_POST, []() {
    if (server.hasArg("phone")) {
      targetPhone = server.arg("phone");
      preferences.putString("phone", targetPhone);
    }
    if (server.hasArg("depth")) {
      int d = server.arg("depth").toInt();
      if (d >= 10 && d <= 500) {
        damDepthCm = d;
        preferences.putInt("depth", damDepthCm);
      }
    }
    if (server.hasArg("threshold")) {
      int t = server.arg("threshold").toInt();
      if (t >= 5 && t <= 100) {
        thresholdLevel = t;
        preferences.putInt("thresh", thresholdLevel);
      }
    }
    Serial.println("EEPROM Updated -> Phone: " + targetPhone + " | Depth: " + String(damDepthCm) + "cm | Thresh: " + String(thresholdLevel) + "%");
    server.send(200, "application/json", "{\"status\":\"saved\"}");
  });

  server.begin();
}

float getDistanceCM() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) {
    return damDepthCm;
  }
  return (duration * 0.0343) / 2.0;
}

int getGsmSignalStrength() {
  gsmSerial.println("AT+CSQ");
  unsigned long start = millis();
  String response = "";

  while ((millis() - start) < 1000) {
    while (gsmSerial.available()) {
      char c = gsmSerial.read();
      response += c;
    }
  }

  String upperResp = response;
  upperResp.toUpperCase();
  if (upperResp.indexOf("GATE ON") != -1 || upperResp.indexOf("GATE OPEN") != -1) {
    setGateRelay(true, true);
  } else if (upperResp.indexOf("GATE OFF") != -1 || upperResp.indexOf("GATE CLOSE") != -1) {
    setGateRelay(false, true);
  }

  int idx = response.indexOf("+CSQ:");
  if (idx != -1) {
    int commaIdx = response.indexOf(",", idx);
    if (commaIdx != -1) {
      String rssiStr = response.substring(idx + 5, commaIdx);
      rssiStr.trim();
      int rssi = rssiStr.toInt();
      if (rssi == 99) return 0;
      return rssi;
    }
  }
  return 0;
}

void sendSMS(const char* phone, const char* message) {
  gsmSerial.println("AT+CMGF=1");
  delay(500);
  gsmSerial.print("AT+CMGS=\"");
  gsmSerial.print(phone);
  gsmSerial.println("\"");
  delay(1000);
  gsmSerial.print(message);
  delay(200);
  gsmSerial.write(26); 
  delay(3000);
  Serial.print("SMS Dispatched to: ");
  Serial.println(phone);
}

void updateDisplay(int levelPct, bool floatTrig, bool gateState, int csq) {
  int sigPct = (csq > 0 && csq <= 31) ? map(csq, 0, 31, 0, 100) : 0;

  char row0[17];
  snprintf(row0, sizeof(row0), "Lvl:%3d%% Sig:%2d%%", levelPct, sigPct);
  lcd.setCursor(0, 0);
  lcd.print(row0);

  char row1[17];
  snprintf(row1, sizeof(row1), "Flt:%s Gate:%s",
           floatTrig ? "HI" : "OK",
           gateState ? "OPEN" : "CLSD");
  lcd.setCursor(0, 1);
  lcd.print(row1);
}