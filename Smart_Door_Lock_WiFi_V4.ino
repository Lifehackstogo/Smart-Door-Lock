// Educational prototype only. Not a certified security system.
// Wi-Fi clients can issue lock/unlock commands without additional authentication.

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <SoftwareSerial.h>

// UART RX normal
SoftwareSerial unoSerial(D6, -1);

// UART TX inverted via BC140
SoftwareSerial unoTX(-1, D5, true);

const char* ssid = "Lifehackstogo-Lock";
const char* password = "CHANGE_ME_123"; // Replace with your own unique AP password

ESP8266WebServer server(80);

bool unlocked = false;
bool receivedStatus = false;
int remaining = 0;

unsigned long lastUpdate = 0;

String incoming = "";

const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport"
content="width=device-width, initial-scale=1">

<title>SMART DOOR LOCK V4</title>

<style>
body {
  background: #101318;
  color: white;
  font-family: Arial, sans-serif;
  text-align: center;
  margin: 0;
  padding: 20px;
}

.panel {
  background: #20252c;
  border-radius: 20px;
  padding: 25px 15px;
  max-width: 420px;
  margin: auto;
}

h1 {
  font-size: 25px;
}

.brand {
  color: #999;
  letter-spacing: 3px;
  font-size: 13px;
}

#symbol {
  font-size: 90px;
  margin-top: 30px;
}

#status {
  font-size: 30px;
  font-weight: bold;
}

button {
  width: 45%;
  padding: 20px 5px;
  margin: 10px 2px;
  border: none;
  border-radius: 12px;
  font-size: 20px;
  font-weight: bold;
  color: white;
  cursor: pointer;
  touch-action: manipulation;
  -webkit-tap-highlight-color: transparent;
}

button:active {
  transform: scale(0.95);
  opacity: 0.8;
}

button:disabled {
  opacity: 0.4;
}

.unlock {
  background: #16a34a;
}

.lock {
  background: #dc2626;
}

#timer {
  color: #ffcc00;
  height: 30px;
  font-size: 18px;
}

#feedback {
  min-height: 22px;
  font-size: 14px;
  color: #22c55e;
}

.footer {
  color: #aaa;
  font-size: 13px;
  line-height: 2;
}

.version {
  color: #666;
  font-size: 11px;
}
</style>
</head>

<body>

<div class="panel">

<p id="connection" style="color:#22c55e">
WiFi Connected
</p>

<h1>SMART DOOR LOCK</h1>
<p class="brand">LIFEHACKSTOGO</p>

<div id="symbol">&#128274;</div>

<p id="status">CONNECTING...</p>
<p id="timer"></p>

<button type="button" id="openBtn"
class="unlock" disabled>
UNLOCK
</button>

<button type="button" id="lockBtn"
class="lock" disabled>
LOCK
</button>

<p id="feedback"></p>

<hr>

<p class="footer">
RFID ACCESS<br>
PIN CODE ACCESS<br>
SMARTPHONE CONTROL<br>
AUTO LOCK - 5 SECONDS
</p>

<p class="version">WIFI V4</p>

</div>

<script>

var statusEl = document.getElementById('status');
var symbolEl = document.getElementById('symbol');
var timerEl = document.getElementById('timer');
var connectionEl = document.getElementById('connection');
var feedbackEl = document.getElementById('feedback');

var openBtn = document.getElementById('openBtn');
var lockBtn = document.getElementById('lockBtn');

var connected = false;
var sending = false;
var polling = false;

function updateButtons() {
  openBtn.disabled = !connected || sending;
  lockBtn.disabled = !connected || sending;
}

function offline() {

  connected = false;

  statusEl.textContent = 'OFFLINE';
  statusEl.style.color = '#ffcc00';

  symbolEl.textContent = '?';

  timerEl.textContent = 'Waiting for Arduino';

  connectionEl.textContent = 'Controller disconnected';
  connectionEl.style.color = '#ffcc00';

  updateButtons();
}

function sendCommand(cmd) {

  if (sending || !connected) {
    return;
  }

  sending = true;
  updateButtons();

  feedbackEl.style.color = '#ffcc00';
  feedbackEl.textContent =
    'Sending ' + cmd.toUpperCase() + '...';

  var xhr = new XMLHttpRequest();

  xhr.open(
    'POST',
    '/' + cmd + '?t=' + Date.now(),
    true
  );

  xhr.timeout = 3000;

  xhr.onload = function() {

    sending = false;

    if (xhr.status === 200) {

      feedbackEl.style.color = '#22c55e';

      feedbackEl.textContent =
        cmd.toUpperCase() + ' command sent';

    } else {

      feedbackEl.style.color = '#ff4444';
      feedbackEl.textContent =
        'Error: ' + xhr.status;
    }

    updateButtons();
  };

  xhr.onerror = function() {

    sending = false;

    feedbackEl.style.color = '#ff4444';
    feedbackEl.textContent = 'Connection error';

    updateButtons();
  };

  xhr.ontimeout = function() {

    sending = false;

    feedbackEl.style.color = '#ff4444';
    feedbackEl.textContent = 'Command timeout';

    updateButtons();
  };

  xhr.send(null);
}

openBtn.addEventListener('click', function(event) {

  event.preventDefault();

  sendCommand('unlock');

});

lockBtn.addEventListener('click', function(event) {

  event.preventDefault();

  sendCommand('lock');

});

function updateStatus() {

  if (polling || sending) {
    return;
  }

  polling = true;

  var xhr = new XMLHttpRequest();

  xhr.open(
    'GET',
    '/status?t=' + Date.now(),
    true
  );

  xhr.timeout = 2000;

  xhr.onload = function() {

    polling = false;

    if (xhr.status !== 200) {
      offline();
      return;
    }

    try {

      var data = JSON.parse(xhr.responseText);

      connected = data.connected;

      if (!connected) {
        offline();
        return;
      }

      connectionEl.textContent = 'WiFi Connected';
      connectionEl.style.color = '#22c55e';

      if (data.unlocked) {

        statusEl.textContent = 'UNLOCKED';
        statusEl.style.color = '#22c55e';

        symbolEl.innerHTML = '&#128275;';

        timerEl.textContent =
          'Auto lock in ' + data.remaining + ' s';

      } else {

        statusEl.textContent = 'LOCKED';
        statusEl.style.color = '#ff4444';

        symbolEl.innerHTML = '&#128274;';

        timerEl.textContent = '';
      }

      updateButtons();

    } catch(e) {

      offline();

    }
  };

  xhr.onerror = function() {
    polling = false;
    offline();
  };

  xhr.ontimeout = function() {
    polling = false;
    offline();
  };

  xhr.send(null);
}

updateStatus();

setInterval(updateStatus, 700);

</script>

</body>
</html>
)rawliteral";


// Check Arduino connection

bool controllerConnected() {

  return receivedStatus &&
         millis() - lastUpdate < 2000;
}


// Receive Arduino status

void readArduino() {

  while (unoSerial.available()) {

    char c = unoSerial.read();

    if (c == '\n') {

      incoming.trim();

      if (incoming.startsWith("STATE:OPEN:")) {

        unlocked = true;

        remaining =
          incoming.substring(11).toInt();

        receivedStatus = true;
        lastUpdate = millis();

      }

      else if (incoming == "STATE:LOCKED:0") {

        unlocked = false;
        remaining = 0;

        receivedStatus = true;
        lastUpdate = millis();
      }

      incoming = "";

    }

    else if (c != '\r') {

      if (incoming.length() < 80) {

        incoming += c;

      } else {

        incoming = "";

      }
    }
  }
}


// Send command to Arduino

void sendArduinoCommand(const char* cmd) {

  Serial.println();
  Serial.print("HTTP COMMAND: ");
  Serial.println(cmd);

  Serial.print("CLIENT IP: ");
  Serial.println(server.client().remoteIP());

  server.sendHeader("Cache-Control", "no-store");

  if (!controllerConnected()) {

    Serial.println("ERROR: ARDUINO OFFLINE");

    server.send(
      503,
      "text/plain",
      "OFFLINE"
    );

    return;
  }

  unoTX.println(cmd);

  Serial.print("UART COMMAND SENT: ");
  Serial.println(cmd);

  server.send(
    200,
    "text/plain",
    "SENT"
  );
}


void setup() {

  Serial.begin(115200);

  unoSerial.begin(9600);

  unoTX.begin(9600);

  WiFi.mode(WIFI_AP);

  WiFi.softAP(ssid, password);

  Serial.println();
  Serial.println("========================");
  Serial.println("LIFEHACKSTOGO");
  Serial.println("SMART DOOR LOCK WIFI V4");
  Serial.println("BC140 UART INTERFACE");
  Serial.println("========================");

  Serial.print("IP ADDRESS: ");
  Serial.println(WiFi.softAPIP());


  // Web interface

  server.on("/", HTTP_GET, []() {

    Serial.print("WEBPAGE REQUEST FROM: ");
    Serial.println(server.client().remoteIP());

    server.sendHeader(
      "Cache-Control",
      "no-store, no-cache, must-revalidate"
    );

    server.sendHeader("Pragma", "no-cache");

    server.send_P(
      200,
      "text/html; charset=UTF-8",
      webpage
    );
  });


  // UNLOCK

  server.on("/unlock", HTTP_POST, []() {

    sendArduinoCommand("UNLOCK");

  });


  // LOCK

  server.on("/lock", HTTP_POST, []() {

    sendArduinoCommand("LOCK");

  });


  // Status information

  server.on("/status", HTTP_GET, []() {

    String json = "{\"connected\":";

    json += controllerConnected()
      ? "true" : "false";

    json += ",\"unlocked\":";

    json += unlocked
      ? "true" : "false";

    json += ",\"remaining\":";
    json += String(remaining);

    json += "}";

    server.sendHeader(
      "Cache-Control",
      "no-store"
    );

    server.send(
      200,
      "application/json",
      json
    );
  });


  // Diagnostic information

  server.onNotFound([]() {

    Serial.print("UNKNOWN REQUEST: ");
    Serial.println(server.uri());

    server.send(
      404,
      "text/plain",
      "NOT FOUND"
    );
  });


  server.begin();

  Serial.println("WEB SERVER READY");
}


void loop() {

  readArduino();

  server.handleClient();

  yield();
}
