#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ESP32Servo.h>

// ------------------- Pin Configuration -------------------
#define TRIG_PIN 5
#define ECHO_PIN 18
#define IR_PIN 19
#define LED_PIN 23
#define FAN_PIN 22
#define BUZZER_PIN 21
#define SERVO_PIN 13

// ------------------- Global Variables -------------------
Servo doorServo;
AsyncWebServer server(80);

bool lightState = false;
bool fanState = false;
bool securityArmed = false;

// ------------------- Helper Functions -------------------
long getDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH);
  return duration * 0.034 / 2; // distance in cm
}

void updateOutputs() {
  digitalWrite(LED_PIN, lightState ? HIGH : LOW);
  digitalWrite(FAN_PIN, fanState ? HIGH : LOW);
}

void intruderAlert() {
  doorServo.write(90);  // Lock door
  digitalWrite(BUZZER_PIN, HIGH);
  delay(1000);
  digitalWrite(BUZZER_PIN, LOW);
  doorServo.write(0);   // Unlock door
}

// ------------------- HTML Web Page -------------------
const char htmlPage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <title>Smart Home Control</title>
  <style>
    body { font-family: Arial; text-align:center; background:#121212; color:white; }
    .btn { padding:15px 30px; margin:10px; border:none; border-radius:8px; font-size:18px; cursor:pointer; }
    .on { background:#4CAF50; color:white; }
    .off { background:#f44336; color:white; }
    .status { font-size:20px; margin-top:20px; }
  </style>
</head>
<body>
  <h2>🏠 Smart Home Dashboard</h2>
  <button class="btn on" onclick="toggle('light')">💡 Toggle Light</button>
  <button class="btn on" onclick="toggle('fan')">🌬️ Toggle Fan</button>
  <button class="btn off" onclick="toggle('security')">🔐 Arm/Disarm Security</button>
  <div class="status" id="status">Status: Waiting...</div>

  <script>
    function toggle(device) {
      fetch('/toggle?device=' + device)
        .then(res => res.text())
        .then(txt => { document.getElementById('status').innerText = txt; });
    }
    setInterval(() => { 
      fetch('/status')
        .then(r => r.text())
        .then(t => { document.getElementById('status').innerText = t; });
    }, 2000);
  </script>
</body>
</html>
)rawliteral";

// ------------------- Setup -------------------
void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(IR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  doorServo.attach(SERVO_PIN);
  doorServo.write(0);
  updateOutputs();

  // ------------------- WiFi Access Point -------------------
  const char* apSSID = "SmartHomeESP";
  const char* apPassword = "12345678";

  WiFi.softAP(apSSID, apPassword);
  IPAddress IP = WiFi.softAPIP();
  Serial.println("WiFi Access Point started!");
  Serial.print("Connect to WiFi: ");
  Serial.println(apSSID);
  Serial.print("Password: ");
  Serial.println(apPassword);
  Serial.print("Access via: http://");
  Serial.println(IP);

  // ------------------- Web Server -------------------
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/html", htmlPage);
  });

  server.on("/toggle", HTTP_GET, [](AsyncWebServerRequest *request){
    if (request->hasParam("device")) {
      String device = request->getParam("device")->value();
      if (device == "light") {
        lightState = !lightState;
      } else if (device == "fan") {
        fanState = !fanState;
      } else if (device == "security") {
        securityArmed = !securityArmed;
      }
      updateOutputs();
      request->send(200, "text/plain",
                    "Updated: Light=" + String(lightState) +
                    " Fan=" + String(fanState) +
                    " Security=" + String(securityArmed));
    } else {
      request->send(400, "text/plain", "Missing parameter");
    }
  });

  server.on("/status", HTTP_GET, [](AsyncWebServerRequest *request){
    String msg = "Light: " + String(lightState ? "ON" : "OFF");
    msg += " | Fan: " + String(fanState ? "ON" : "OFF");
    msg += " | Security: " + String(securityArmed ? "Armed" : "Disarmed");
    request->send(200, "text/plain", msg);
  });

  server.begin();
}

// ------------------- Loop -------------------
void loop() {
  if (securityArmed) {
    long distance = getDistance();
    int irVal = digitalRead(IR_PIN);

    if (irVal == LOW || distance < 10) {
      Serial.println("🚨 Intruder detected!");
      intruderAlert();
      delay(3000);
    }
  }
}
