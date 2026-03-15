#include <ESP8266WiFi.h>
#include <FirebaseESP8266.h>
#include <DHT.h>
#include <WiFiClientSecure.h>
#include <time.h>

// Firebase Credentials
#define FIREBASE_HOST "smart-farming-app-8eba8-default-rtdb.firebaseio.com"
#define FIREBASE_AUTH "AIzaSyBZUKjZMQZWH-U_CC64UXoP6YhYCrvXQ44"

// Sensor Setup
#define DHTPIN 2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);
int soilMoisturePin = A0;

// Firebase Setup
FirebaseData firebaseData;
FirebaseAuth auth;
FirebaseConfig config;
WiFiClientSecure client;

// Time Tracking
unsigned long lastHistorySave = 0;
const unsigned long historyInterval = 60 * 60 * 1000UL;  // 1 hour

// Default WiFi Credentials
const String defaultSSID = "Vishesh-5g";
const String defaultPASS = "Vishesh8864#";

// Device Info
const String deviceID = "device_003";  // Unique device ID

// Function to connect to WiFi
bool connectToWiFi(String ssid, String password) {
  Serial.print("🔌 Connecting to: ");
  Serial.println(ssid);
  WiFi.begin(ssid.c_str(), password.c_str());

  int retries = 20;
  while (WiFi.status() != WL_CONNECTED && retries-- > 0) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ Connected to WiFi: " + ssid);
    return true;
  } else {
    Serial.println("\n❌ Failed to connect to: " + ssid);
    return false;
  }
}

// Function to get current timestamp (IST)
String getTimestamp() {
  time_t now = time(nullptr);
  struct tm *tm_struct = localtime(&now);
  char timestamp[30];
  sprintf(timestamp, "%04d-%02d-%02d_%02d-%02d-%02d",
          tm_struct->tm_year + 1900, tm_struct->tm_mon + 1,
          tm_struct->tm_mday, tm_struct->tm_hour,
          tm_struct->tm_min, tm_struct->tm_sec);
  return String(timestamp);
}

// Function to send alert to Firebase
void sendFirebaseAlert(String type, String message) {
  String ts = getTimestamp();
  String alertPath = "/Alerts/" + deviceID + "/" + ts;

  Firebase.setString(firebaseData, alertPath + "/type", type);
  Firebase.setString(firebaseData, alertPath + "/message", message);
  Firebase.setString(firebaseData, alertPath + "/timestamp", ts);

  if (firebaseData.errorReason() != "") {
    Serial.println("Error sending alert: " + firebaseData.errorReason());
  } else {
    Serial.println("✅ Alert sent to Firebase: " + message);
  }
}

// Function to send sensor data to Firebase
void sendSensorDataToFirebase(int soilMoisture, float temperature, float humidity, bool saveHistory) {
  String ts = getTimestamp();

  // Save real-time data
  String realTimePath = "/SmartFarming/" + deviceID;
  Firebase.setInt(firebaseData, realTimePath + "/SoilMoisture", soilMoisture);
  Firebase.setFloat(firebaseData, realTimePath + "/Temperature", temperature);
  Firebase.setFloat(firebaseData, realTimePath + "/Humidity", humidity);

  // Save history if required
  if (saveHistory) {
    String historyPath = "/SmartFarmingHistory/" + deviceID + "/" + ts;
    Firebase.setInt(firebaseData, historyPath + "/SoilMoisture", soilMoisture);
    Firebase.setFloat(firebaseData, historyPath + "/Temperature", temperature);
    Firebase.setFloat(firebaseData, historyPath + "/Humidity", humidity);
    Serial.println("📦 History saved at: " + ts);
  }
}

// Setup function
void setup() {
  Serial.begin(115200);
  dht.begin();
  client.setInsecure();

  // Set timezone to IST (UTC+5:30 = 19800 seconds)
  configTime(19800, 0, "pool.ntp.org");

  connectToWiFi(defaultSSID, defaultPASS);

  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("✅ Firebase Initialized");
    Firebase.setString(firebaseData, "/DeviceConfig/" + deviceID + "/wifiSSID", defaultSSID);
    Firebase.setString(firebaseData, "/DeviceConfig/" + deviceID + "/wifiPassword", defaultPASS);
    Serial.println("📤 Default WiFi credentials uploaded to Firebase.");
  }

  lastHistorySave = millis(); // Initialize history timer
}

// Main loop function
void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectToWiFi(defaultSSID, defaultPASS);
  }

  // Read sensor values
  int soilValue = analogRead(soilMoisturePin);
  int moisturePercent = map(soilValue, 1023, 300, 0, 100);
  moisturePercent = constrain(moisturePercent, 0, 100);
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();

  if (isnan(humidity) || isnan(temperature)) return;

  // Determine if it's time to save history
  unsigned long now = millis();
  bool saveHistory = (now - lastHistorySave >= historyInterval);
  if (saveHistory) {
    lastHistorySave = now;
  }

  // Send data to Firebase
  sendSensorDataToFirebase(moisturePercent, temperature, humidity, saveHistory);

  // Generate alerts
  if (moisturePercent <= 10 || moisturePercent >= 80) {
    sendFirebaseAlert("Critical", "🚨 Critical soil moisture: " + String(moisturePercent) + "%");
  }
  if (temperature > 35) {
    sendFirebaseAlert("Warning", "⚠️ High temperature: " + String(temperature) + "°C");
  }
  if (humidity > 90) {
    sendFirebaseAlert("Warning", "⚠️ High humidity: " + String(humidity) + "%");
  }

  delay(10000);  // Check every 10 seconds
}
