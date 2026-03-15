#include <ESP8266WiFi.h>
#include <FirebaseESP8266.h>
#include <WiFiClientSecure.h>
#include <DHT.h>
#include <time.h>

// ========== Firebase Credentials ==========
#define FIREBASE_HOST "smart-farming-app-8eba8-default-rtdb.firebaseio.com"
#define FIREBASE_AUTH "AIzaSyBZUKjZMQZWH-U_CC64UXoP6YhYCrvXQ44"

// ========== Telegram Bot ==========
#define BOT_TOKEN "8042105525:AAGn2k7Fi4Yv42B6ZAea0FIw9now"
#define CHAT_ID "6611217480"

// ========== Sensor Setup ==========
#define DHTPIN 2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);
int soilMoisturePin = A0;

// ========== Firebase Setup ==========
FirebaseData firebaseData;
FirebaseAuth auth;
FirebaseConfig config;
WiFiClientSecure client;

// ========== Time Tracking ==========
unsigned long lastCriticalAlert = 0;
unsigned long lastDailyAlert = 0;
unsigned long lastHistorySave = 0;
const unsigned long criticalInterval = 30 * 60 * 1000UL;
const unsigned long dailyInterval = 24 * 60 * 60 * 1000UL;
const unsigned long historyInterval = 60 * 60 * 1000UL;

String lastSoilStatus = "";
const String deviceID = "device_aryan_003";

// ========== Default WiFi ==========
const String defaultSSID = "Vishesh-5g";
const String defaultPASS = "Vishesh8864#";

// ========== WiFi Connect ==========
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

// ========== Setup ==========
void setup() {
  Serial.begin(115200);
  dht.begin();
  client.setInsecure();
  configTime(0, 0, "pool.ntp.org");

  connectToWiFi(defaultSSID, defaultPASS);

  // Firebase Setup
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("✅ Firebase Initialized");

    // Upload default credentials to Firebase
    Firebase.setString(firebaseData, "/DeviceConfig/" + deviceID + "/wifiSSID", defaultSSID);
    Firebase.setString(firebaseData, "/DeviceConfig/" + deviceID + "/wifiPassword", defaultPASS);
    Serial.println("📤 Default WiFi credentials uploaded to Firebase.");
  }
}

// ========== Telegram Send ==========
void sendTelegramMessage(String message) {
  if (WiFi.status() != WL_CONNECTED) return;
  String url = "https://api.telegram.org/bot" + String(BOT_TOKEN) +
               "/sendMessage?chat_id=" + String(CHAT_ID) +
               "&text=" + message;
  client.stop();
  if (client.connect("api.telegram.org", 443)) {
    client.print("GET " + url + " HTTP/1.1\r\nHost: api.telegram.org\r\nConnection: close\r\n\r\n");
  }
}

// ========== Time Format ==========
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

// ========== Loop ==========
void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectToWiFi(defaultSSID, defaultPASS);
  }

  // Sensor Readings
  int soilValue = analogRead(soilMoisturePin);
  int moisturePercent = map(soilValue, 1023, 300, 0, 100);
  moisturePercent = constrain(moisturePercent, 0, 100);
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();
  if (isnan(humidity) || isnan(temperature)) return;

  String msg = "🌱 Soil: " + String(moisturePercent) + "%\n";
  msg += "🌡️ Temp: " + String(temperature) + "°C\n";
  msg += "💧 Humidity: " + String(humidity) + "%";

  if (WiFi.status() == WL_CONNECTED) {
    String basePath = "/SmartFarming/" + deviceID;
    Firebase.setInt(firebaseData, basePath + "/SoilMoisture", moisturePercent);
    Firebase.setFloat(firebaseData, basePath + "/Temperature", temperature);
    Firebase.setFloat(firebaseData, basePath + "/Humidity", humidity);

    if (millis() - lastHistorySave >= historyInterval) {
      lastHistorySave = millis();
      String ts = getTimestamp();
      String histPath = "/SmartFarmingHistory/" + deviceID + "/" + ts;
      Firebase.setInt(firebaseData, histPath + "/SoilMoisture", moisturePercent);
      Firebase.setFloat(firebaseData, histPath + "/Temperature", temperature);
      Firebase.setFloat(firebaseData, histPath + "/Humidity", humidity);
    }

    unsigned long now = millis();
    if ((moisturePercent <= 10 || moisturePercent >= 81) &&
        (now - lastCriticalAlert >= criticalInterval)) {
      sendTelegramMessage("🚨 Critical Alert!\n" + msg);
      lastCriticalAlert = now;
    } else if ((moisturePercent >= 11 && moisturePercent <= 30) ||
               (moisturePercent >= 61 && moisturePercent <= 80)) {
      if (lastSoilStatus != "DailyAlert" &&
          (now - lastDailyAlert >= dailyInterval)) {
        sendTelegramMessage("⚠️ Warning!\n" + msg);
        lastDailyAlert = now;
        lastSoilStatus = "DailyAlert";
      }
    } else {
      lastSoilStatus = "Optimal";
    }
  }

  delay(10000);  // every 10 seconds
}
