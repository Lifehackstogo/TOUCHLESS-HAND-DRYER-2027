
#include <WiFi.h>
#include <WebServer.h>

// Lifehackstogo
// TOUCHLESS HAND DRYER 2027

#define TRIG 25
#define ECHO 34
#define FAN  26
#define RED  16
#define GREEN 17

const char* ssid = "Lifehackstogo-Dryer";
const char* password = "Dryer2027";

WebServer server(80);

const float MIN_DISTANCE = 5.0;
const float MAX_DISTANCE = 20.0;

const unsigned long AFTER_RUN = 2000;
const unsigned long MAX_RUNTIME = 30000;

unsigned long lastDetection = 0;
unsigned long startTime = 0;
unsigned long lastMeasurement = 0;
unsigned long cycles = 0;

float distance = -1;
bool detected = false;
bool fanRunning = false;
bool safetyLock = false;

const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport"
content="width=device-width, initial-scale=1">
<title>Smart Hand Dryer</title>

<style>
* { box-sizing:border-box; }

body {
  background:#101827;
  color:white;
  font-family:Arial,sans-serif;
  text-align:center;
  margin:0;
  padding:18px;
}

h1 {
  font-size:25px;
  margin-bottom:5px;
}

.subtitle {
  color:#94a3b8;
  margin-bottom:20px;
}

.connected {
  color:#4ade80;
  font-size:12px;
}

.fanbox {
  width:160px;
  height:160px;
  margin:20px auto;
  border:3px solid #ef4444;
  border-radius:50%;
  padding:10px;
}

#fan {
  width:100%;
  height:100%;
}

.running {
  animation:spin 0.6s linear infinite;
}

@keyframes spin {
  from { transform:rotate(0deg); }
  to { transform:rotate(360deg); }
}

#status {
  color:#ef4444;
  font-size:30px;
  font-weight:bold;
  margin:15px;
}

.grid {
  display:grid;
  grid-template-columns:1fr 1fr;
  gap:12px;
  max-width:500px;
  margin:auto;
}

.card {
  background:#1e293b;
  padding:17px 5px;
  border-radius:12px;
}

.label {
  color:#94a3b8;
  font-size:11px;
}

.value {
  color:#38bdf8;
  font-size:23px;
  font-weight:bold;
  margin-top:10px;
}

.footer {
  margin-top:25px;
  color:#64748b;
  font-size:12px;
}
</style>
</head>

<body>

<div class="connected" id="connection">
  WIFI CONNECTED
</div>

<h1>SMART HAND DRYER</h1>
<div class="subtitle">Lifehackstogo 2027</div>

<div class="fanbox" id="fanbox">
<svg id="fan" viewBox="0 0 120 120">

<defs>
<path id="blade"
d="M60 60 Q18 48 36 15 Q76 12 70 48 Z"
fill="#38bdf8"/>
</defs>

<use href="#blade"/>
<use href="#blade" transform="rotate(60 60 60)"/>
<use href="#blade" transform="rotate(120 60 60)"/>
<use href="#blade" transform="rotate(180 60 60)"/>
<use href="#blade" transform="rotate(240 60 60)"/>
<use href="#blade" transform="rotate(300 60 60)"/>

<circle cx="60" cy="60" r="13" fill="#64748b"/>

</svg>
</div>

<div id="status">STANDBY</div>

<div class="grid">

<div class="card">
<div class="label">HAND DETECTION</div>
<div class="value" id="hand">NO HAND</div>
</div>

<div class="card">
<div class="label">DISTANCE</div>
<div class="value" id="distance">--</div>
</div>

<div class="card">
<div class="label">FAN OUTPUT</div>
<div class="value" id="power">0%</div>
</div>

<div class="card">
<div class="label">DRYING TIME</div>
<div class="value" id="time">0.0 s</div>
</div>

<div class="card">
<div class="label">TOTAL CYCLES</div>
<div class="value" id="cycles">0</div>
</div>

<div class="card">
<div class="label">MODE</div>
<div class="value">AUTO</div>
</div>

</div>

<div class="footer">
TOUCHLESS TECHNOLOGY | ESP32
</div>

<script>

async function update() {
  try {
    const response = await fetch('/data',
      {cache:'no-store'});

    const d = await response.json();

    document.getElementById('connection')
      .textContent = 'WIFI CONNECTED';

    document.getElementById('hand')
      .textContent = d.hand ? 'DETECTED' : 'NO HAND';

    document.getElementById('distance')
      .textContent = d.distance < 0
      ? '--' : d.distance.toFixed(1) + ' cm';

    document.getElementById('power')
      .textContent = d.fan ? '100%' : '0%';

    document.getElementById('time')
      .textContent = d.time.toFixed(1) + ' s';

    document.getElementById('cycles')
      .textContent = d.cycles;

    const status = document.getElementById('status');
    const fan = document.getElementById('fan');
    const fanbox = document.getElementById('fanbox');

    if(d.fan) {
      status.textContent = 'DRYING';
      status.style.color = '#4ade80';
      fanbox.style.borderColor = '#4ade80';
      fan.classList.add('running');
    } else {
      status.textContent =
        d.lock ? 'SAFETY STOP' : 'STANDBY';
      status.style.color = '#ef4444';
      fanbox.style.borderColor = '#ef4444';
      fan.classList.remove('running');
    }

  } catch(e) {
    document.getElementById('connection')
      .textContent = 'CONNECTION LOST';

    document.getElementById('status')
      .textContent = 'OFFLINE';

    document.getElementById('fan')
      .classList.remove('running');
  }

  setTimeout(update,300);
}

update();

</script>

</body>
</html>
)rawliteral";

float getDistance() {

  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG, LOW);

  unsigned long duration =
    pulseIn(ECHO, HIGH, 30000);

  if (duration == 0) return -1;

  return duration * 0.0343 / 2.0;
}

void setFan(bool state) {

  fanRunning = state;

  digitalWrite(FAN, state);
  digitalWrite(GREEN, state);
  digitalWrite(RED, !state);
}

void handleData() {

  float runningTime = fanRunning
    ? (millis() - startTime) / 1000.0
    : 0.0;

  String json = "{";

  json += "\"distance\":" + String(distance,1);
  json += ",\"hand\":";
  json += detected ? "true" : "false";
  json += ",\"fan\":";
  json += fanRunning ? "true" : "false";
  json += ",\"lock\":";
  json += safetyLock ? "true" : "false";
  json += ",\"time\":" + String(runningTime,1);
  json += ",\"cycles\":" + String(cycles);
  json += "}";

  server.sendHeader("Cache-Control","no-store");
  server.send(200,"application/json",json);
}

void setup() {

  Serial.begin(115200);

  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  pinMode(FAN, OUTPUT);
  pinMode(RED, OUTPUT);
  pinMode(GREEN, OUTPUT);

  setFan(false);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid,password);

  server.on("/", []() {
    server.send_P(200,"text/html",webpage);
  });

  server.on("/data",handleData);
  server.begin();

  Serial.println("HAND DRYER READY");
  Serial.print("IP ADDRESS: ");
  Serial.println(WiFi.softAPIP());
}

void loop() {

  server.handleClient();

  unsigned long now = millis();

  if (now - lastMeasurement >= 100) {

    lastMeasurement = now;
    distance = getDistance();
    now = millis();

    detected =
      distance >= MIN_DISTANCE &&
      distance <= MAX_DISTANCE;

    if (distance > MAX_DISTANCE) {
      safetyLock = false;
    }

    if (detected && !safetyLock) {

      lastDetection = now;

      if (!fanRunning) {
        startTime = now;
        cycles++;
        setFan(true);
      }
    }

    if (fanRunning) {

      if (now - startTime >= MAX_RUNTIME) {
        setFan(false);
        safetyLock = true;
      }

      else if (!detected &&
               now - lastDetection >= AFTER_RUN) {
        setFan(false);
      }
    }

    Serial.print("Distance: ");
    Serial.print(distance);
    Serial.print(" cm | FAN: ");
    Serial.print(fanRunning ? "ON" : "OFF");
    Serial.print(" | Cycles: ");
    Serial.println(cycles);
  }
}
