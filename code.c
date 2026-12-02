```cpp
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

// WiFi details
const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";

// MQTT Broker
const char* mqtt_server = "192.168.1.10";

// HTTP event server
const char* httpServer = "http://192.168.1.10:1880/event";

// Pin connections
#define IR_PIN D5
#define TRIG_PIN D6
#define ECHO_PIN D7
#define RELAY_PIN D0

// Relay configuration
// Change this if your relay is active HIGH.
#define RELAY_ON LOW
#define RELAY_OFF HIGH

WiFiClient espClient;
PubSubClient client(espClient);
Adafruit_MPU6050 mpu;

// Variables
bool motorRunning = false;
bool objectDetected = false;

int objectCount = 0;

float distance = 0;
float vibration = 0;

float previousDistance = -1;

unsigned long lastPublish = 0;
unsigned long lastObjectChange = 0;
unsigned long lastEvent = 0;

const float vibrationLimit = 15.0;
const unsigned long stuckTime = 10000;

bool faultStopped = false;
bool manualStop = false;

// Motor control
void stopMotor() {
  motorRunning = false;
  digitalWrite(RELAY_PIN, RELAY_OFF);
}

void startMotor() {
  motorRunning = true;
  digitalWrite(RELAY_PIN, RELAY_ON);
}

// HTTP event logging
void sendEvent(String message) {

  if (WiFi.status() == WL_CONNECTED) {

    WiFiClient httpClient;
    HTTPClient http;

    http.begin(httpClient, httpServer);
    http.addHeader("Content-Type", "application/json");

    String data = "{\"event\":\"" + message + "\"}";

    http.POST(data);

    http.end();
  }
}

// MQTT commands
void callback(char* topic, byte* payload, unsigned int length) {

  String command = "";

  for (int i = 0; i < length; i++) {
    command += (char)payload[i];
  }

  command.trim();
  command.toUpperCase();

  if (String(topic) == "conveyor/control") {

    if (command == "START" && !faultStopped) {

      manualStop = false;
      startMotor();
      sendEvent("Manual START command");

    }

    else if (command == "STOP") {

      manualStop = true;
      stopMotor();
      sendEvent("Manual STOP command");

    }
  }
}

// MQTT connection
void reconnect() {

  while (!client.connected()) {

    if (client.connect("ConveyorNodeMCU")) {

      client.subscribe("conveyor/control");

    } else {

      delay(2000);
    }
  }
}

// Ultrasonic sensor
float getDistance() {

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);

  if (duration == 0) return -1;

  return duration * 0.0343 / 2;
}

// Vibration sensor
float getVibration() {

  sensors_event_t a, g, temp;

  mpu.getEvent(&a, &g, &temp);

  float magnitude = sqrt(
    a.acceleration.x * a.acceleration.x +
    a.acceleration.y * a.acceleration.y +
    a.acceleration.z * a.acceleration.z
  );

  return abs(magnitude - 9.81);
}

void setup() {

  Serial.begin(115200);

  pinMode(IR_PIN, INPUT);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);

  stopMotor();

  Wire.begin(D2, D1);

  if (!mpu.begin()) {
    Serial.println("MPU6050 not found!");
    while (true) {
      stopMotor();
      delay(1000);
    }
  }

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);

  Serial.println("Conveyor System Ready");
}

void loop() {

  if (!client.connected()) {
    reconnect();
  }

  client.loop();

  // Read sensors
  objectDetected = (digitalRead(IR_PIN) == LOW);

  distance = getDistance();

  vibration = getVibration();

  // Count new objects
  static bool previousObject = false;

  if (objectDetected && !previousObject) {

    objectCount++;

    sendEvent("Object detected");

  }

  previousObject = objectDetected;

  // Detect vibration fault
  if (motorRunning && vibration > vibrationLimit) {

    faultStopped = true;

    stopMotor();

    sendEvent("Abnormal vibration detected - Conveyor stopped");
  }

  // Detect stuck object
  if (motorRunning && objectDetected && distance > 0) {

    if (previousDistance > 0 &&
        abs(distance - previousDistance) < 1.0) {

      if (millis() - lastObjectChange > stuckTime) {

        faultStopped = true;

        stopMotor();

        sendEvent("Object stuck - Conveyor stopped");
      }

    } else {

      lastObjectChange = millis();
    }

    previousDistance = distance;

  } else {

    previousDistance = -1;
    lastObjectChange = millis();
  }

  // Publish sensor readings every 2 seconds
  if (millis() - lastPublish > 2000) {

    lastPublish = millis();

    client.publish(
      "conveyor/presence",
      objectDetected ? "OBJECT_DETECTED" : "NO_OBJECT"
    );

    client.publish(
      "conveyor/distance",
      String(distance).c_str()
    );

    client.publish(
      "conveyor/vibration",
      String(vibration).c_str()
    );

    client.publish(
      "conveyor/status",
      motorRunning ? "RUNNING" : "STOPPED"
    );
  }

  delay(100);
}