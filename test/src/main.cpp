#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WebServer.h>

// WiFi credentials
const char* ssid = "";
const char* password = "";

// mDNS name
const char* mdnsName = "test";

// Fan PWM Configuration (GPIO16)
#define FAN_PWM_PIN 17
#define FAN_PWM_CHANNEL 0       // Use PWM channel 0
const int PWM_FREQ = 5000;      // 5kHz
const int PWM_RESOLUTION = 8;   // 8-bit (0-255)

// Pump Digital Output (GPIO17)
#define PUMP_PIN 16

// Current states
int currentFanPWM = 0;
bool currentPumpState = false;

// Web server on port 80
WebServer server(80);

// HTML page with fan PWM control and pump ON/OFF control
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Fan & Pump Test Controller</title>
  <style>
    body {
      font-family: Arial, sans-serif;
      max-width: 600px;
      margin: 50px auto;
      padding: 20px;
      background-color: #f0f0f0;
    }
    h1 {
      color: #333;
      text-align: center;
    }
    h2 {
      color: #555;
      margin-top: 30px;
      margin-bottom: 15px;
      border-bottom: 2px solid #007bff;
      padding-bottom: 10px;
    }
    .control-group {
      background: white;
      padding: 20px;
      border-radius: 8px;
      margin-bottom: 20px;
      box-shadow: 0 2px 4px rgba(0,0,0,0.1);
    }
    label {
      display: block;
      margin-bottom: 10px;
      font-weight: bold;
      color: #555;
    }
    input[type="range"] {
      width: 100%;
      height: 40px;
      margin-bottom: 10px;
    }
    input[type="number"] {
      width: 100%;
      padding: 10px;
      font-size: 18px;
      border: 2px solid #ddd;
      border-radius: 4px;
      box-sizing: border-box;
    }
    .value-display {
      text-align: center;
      font-size: 48px;
      font-weight: bold;
      color: #007bff;
      margin: 20px 0;
    }
    .voltage-display {
      text-align: center;
      font-size: 24px;
      color: #666;
      margin-bottom: 20px;
    }
    .pump-state {
      text-align: center;
      font-size: 36px;
      font-weight: bold;
      padding: 20px;
      border-radius: 8px;
      margin-bottom: 20px;
    }
    .pump-off {
      background-color: #d4edda;
      color: #155724;
    }
    .pump-on {
      background-color: #f8d7da;
      color: #721c24;
    }
    .button-group {
      display: flex;
      justify-content: space-around;
      margin-top: 15px;
      gap: 10px;
    }
    button {
      padding: 15px 25px;
      font-size: 18px;
      border: none;
      border-radius: 4px;
      cursor: pointer;
      color: white;
      transition: background-color 0.3s;
      flex: 1;
    }
    .btn-off {
      background-color: #28a745;
    }
    .btn-off:hover {
      background-color: #218838;
    }
    .btn-on {
      background-color: #dc3545;
    }
    .btn-on:hover {
      background-color: #c82333;
    }
    .btn-preset {
      background-color: #007bff;
      flex: 0 0 auto;
      padding: 10px 15px;
      font-size: 14px;
    }
    .btn-preset:hover {
      background-color: #0056b3;
    }
    button:active {
      opacity: 0.8;
    }
  </style>
</head>
<body>
  <h1>Fan & Pump Test Controller</h1>

  <!-- FAN CONTROL SECTION (GPIO17) -->
  <h2>Fan Control (GPIO17 - PWM)</h2>

  <div class="value-display" id="fanPwmValue">0</div>
  <div class="voltage-display" id="fanVoltageValue">Expected: 5.70V (fan OFF)</div>

  <div class="control-group">
    <label for="fanPwmSlider">Fan PWM (0-255):</label>
    <input type="range" id="fanPwmSlider" min="0" max="255" value="0" oninput="updateFanPWM(this.value)">
  </div>

  <div class="control-group">
    <label for="fanPwmInput">Exact PWM Value:</label>
    <input type="number" id="fanPwmInput" min="0" max="255" value="0" oninput="updateFanPWM(this.value)">
  </div>

  <div class="control-group">
    <label>Fan Presets:</label>
    <div class="button-group">
      <button class="btn-preset" onclick="updateFanPWM(0)">OFF<br>(0)</button>
      <button class="btn-preset" onclick="updateFanPWM(53)">10%<br>(53)</button>
      <button class="btn-preset" onclick="updateFanPWM(58)">50%<br>(58)</button>
      <button class="btn-preset" onclick="updateFanPWM(62)">100%<br>(62)</button>
      <button class="btn-preset" onclick="updateFanPWM(255)">MAX<br>(255)</button>
    </div>
  </div>

  <!-- PUMP CONTROL SECTION (GPIO16) -->
  <h2>Pump Control (GPIO16 - Digital ON/OFF)</h2>

  <div id="pumpState" class="pump-state pump-off">PUMP OFF</div>

  <div class="control-group">
    <label>Pump Control:</label>
    <div class="button-group">
      <button class="btn-off" onclick="setPump(false)">PUMP OFF</button>
      <button class="btn-on" onclick="setPump(true)">PUMP ON</button>
    </div>
  </div>

  <script>
    // Fan PWM Control
    function updateFanPWM(value) {
      // Update both controls
      document.getElementById('fanPwmSlider').value = value;
      document.getElementById('fanPwmInput').value = value;
      document.getElementById('fanPwmValue').innerText = value;

      // Calculate expected FAN pin voltage with 10k pull-up
      // Based on measured values: PWM 0→5.70V, 53→3.30V (10% min), 62→1.12V (100% max)
      let expectedVoltage;
      if (value == 0) {
        expectedVoltage = 5.70;
      } else if (value <= 53) {
        // Interpolate between 0 (5.70V) and 53 (3.30V)
        expectedVoltage = 5.70 - ((value / 53.0) * (5.70 - 3.30));
      } else if (value <= 62) {
        // Interpolate between 53 (3.30V) and 62 (1.12V)
        expectedVoltage = 3.30 - (((value - 53) / 9.0) * (3.30 - 1.12));
      } else {
        // Extrapolate beyond 62 toward 255 (0.00V)
        expectedVoltage = 1.12 - (((value - 62) / 193.0) * (1.12 - 0.00));
      }

      let fanState = value == 0 ? 'OFF' : (value < 53 ? 'OFF' : (value < 62 ? 'LOW-MID' : 'HIGH'));
      document.getElementById('fanVoltageValue').innerText =
        'Expected: ' + expectedVoltage.toFixed(2) + 'V (fan ' + fanState + ')';

      // Send to ESP32
      fetch('/setFanPWM?value=' + value)
        .then(response => response.text())
        .then(data => console.log('Fan PWM set to:', value))
        .catch(error => console.error('Error:', error));
    }

    // Pump Digital Control
    function setPump(state) {
      const stateDiv = document.getElementById('pumpState');
      if (state) {
        stateDiv.innerText = 'PUMP ON';
        stateDiv.className = 'pump-state pump-on';
      } else {
        stateDiv.innerText = 'PUMP OFF';
        stateDiv.className = 'pump-state pump-off';
      }

      // Send to ESP32
      fetch('/setPump?state=' + (state ? '1' : '0'))
        .then(response => response.text())
        .then(data => console.log('Pump set to:', state ? 'ON' : 'OFF'))
        .catch(error => console.error('Error:', error));
    }

    // Poll current values on page load
    fetch('/getFanPWM')
      .then(response => response.text())
      .then(value => updateFanPWM(value))
      .catch(error => console.error('Error:', error));

    fetch('/getPump')
      .then(response => response.text())
      .then(state => setPump(state === '1'))
      .catch(error => console.error('Error:', error));
  </script>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", index_html);
}

void handleSetFanPWM() {
  if (server.hasArg("value")) {
    int value = server.arg("value").toInt();
    if (value >= 0 && value <= 255) {
      currentFanPWM = value;
      ledcWrite(FAN_PWM_CHANNEL, currentFanPWM);

      // Calculate expected FAN pin voltage based on measured values
      float expectedFanVoltage;
      if (value == 0) {
        expectedFanVoltage = 5.70;
      } else if (value <= 53) {
        expectedFanVoltage = 5.70 - ((value / 53.0) * (5.70 - 3.30));
      } else if (value <= 62) {
        expectedFanVoltage = 3.30 - (((value - 53) / 9.0) * (3.30 - 1.12));
      } else {
        expectedFanVoltage = 1.12 - (((value - 62) / 193.0) * (1.12 - 0.00));
      }

      const char* fanState = value == 0 ? "OFF" : (value < 53 ? "OFF" : (value < 62 ? "LOW-MID" : "HIGH"));
      Serial.printf("[Fan] PWM: %d, RC filter: %.2fV, Expected FAN: %.2fV (%s)\n",
                    currentFanPWM, currentFanPWM / 255.0 * 3.3, expectedFanVoltage, fanState);
      server.send(200, "text/plain", "OK");
      return;
    }
  }
  server.send(400, "text/plain", "Bad Request");
}

void handleGetFanPWM() {
  server.send(200, "text/plain", String(currentFanPWM));
}

void handleSetPump() {
  if (server.hasArg("state")) {
    int state = server.arg("state").toInt();
    currentPumpState = (state == 1);
    digitalWrite(PUMP_PIN, currentPumpState ? HIGH : LOW);

    // Expected PUMP voltage: OFF→5.7V (pulled up), ON→2.85V (voltage divider)
    float expectedPumpVoltage = currentPumpState ? 2.85 : 5.70;
    Serial.printf("[Pump] State: %s, Expected PUMP: %.2fV\n",
                  currentPumpState ? "ON" : "OFF", expectedPumpVoltage);
    server.send(200, "text/plain", "OK");
    return;
  }
  server.send(400, "text/plain", "Bad Request");
}

void handleGetPump() {
  server.send(200, "text/plain", currentPumpState ? "1" : "0");
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n\n=== Fan & Pump Test Controller ===");

  // Configure Fan PWM on GPIO16 (using old API for ESP32 Arduino Core v2.x)
  ledcSetup(FAN_PWM_CHANNEL, PWM_FREQ, PWM_RESOLUTION);
  ledcAttachPin(FAN_PWM_PIN, FAN_PWM_CHANNEL);
  ledcWrite(FAN_PWM_CHANNEL, 0);
  Serial.printf("Fan PWM configured: GPIO%d, channel %d, %dHz, %d-bit resolution\n",
                FAN_PWM_PIN, FAN_PWM_CHANNEL, PWM_FREQ, PWM_RESOLUTION);
  Serial.println("Fan circuit: GPIO17 -> 1k -> 10uF -> 100k -> 2N2222 base");
  Serial.println("             Collector -> 10k pull-up -> VCC, Collector -> WALL FAN");
  Serial.println("             Emitter -> GND");

  // Configure Pump as digital output on GPIO16
  pinMode(PUMP_PIN, OUTPUT);
  digitalWrite(PUMP_PIN, LOW);
  Serial.printf("Pump digital output configured: GPIO%d\n", PUMP_PIN);
  Serial.println("Pump circuit: GPIO16 -> 1k -> 10uF -> 100k -> 2N2222 base");
  Serial.println("              Collector -> 4.7k -> PUMP -> 4.7k pull-up -> VCC");
  Serial.println("              Emitter -> GND");

  // Connect to WiFi
  Serial.printf("Connecting to WiFi: %s\n", ssid);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    // Start mDNS
    if (MDNS.begin(mdnsName)) {
      Serial.printf("mDNS started: http://%s.local\n", mdnsName);
      MDNS.addService("http", "tcp", 80);
    } else {
      Serial.println("Error starting mDNS");
    }
  } else {
    Serial.println("\nWiFi connection failed!");
  }

  // Configure web server routes
  server.on("/", handleRoot);
  server.on("/setFanPWM", handleSetFanPWM);
  server.on("/getFanPWM", handleGetFanPWM);
  server.on("/setPump", handleSetPump);
  server.on("/getPump", handleGetPump);

  // Start web server
  server.begin();
  Serial.println("Web server started");
  Serial.printf("Access at: http://%s.local or http://%s\n", mdnsName, WiFi.localIP().toString().c_str());
}

void loop() {
  server.handleClient();
}
