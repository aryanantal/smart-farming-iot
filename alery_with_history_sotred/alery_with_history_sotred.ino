#include <ESP8266WiFi.h>
#include <FirebaseESP8266.h>
#include <WiFiClientSecure.h>
#include <DHT.h>
#include <time.h>

// WiFi Credentials
#define WIFI_SSID "Vishesh-5g"
#define WIFI_PASSWORD "Vishesh8864#"

// Firebase Credentials
#define FIREBASE_HOST "smart-farming-app-8eba8-default-rtdb.firebaseio.com"
#define FIREBASE_AUTH "AIzaSyBZUKjZMQZWH-U_CC64UXoP6YhYCrvXQ44"

// Telegram Bot Credentials
#define BOT_TOKEN "8042105525:AAGB9AeXoXz2k7Fi4Yv42B6ZAea0FIw9now"
#define CHAT_ID "6611217480"

// DHT11 Sensor Setup
#define DHTPIN 2  // D4 on ESP8266
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// Firebase & Sensor Setup
FirebaseData firebaseData;
FirebaseAuth auth;
FirebaseConfig config;
WiFiClientSecure client;
int soilMoisturePin = A0;

// Track last status to avoid duplicate alerts
String lastSoilStatus = "";
String lastTempStatus = "";
String lastHumidityStatus = "";
unsigned long lastHistorySave = 0;
const unsigned long historyInterval = 100000; // Save history every 100 sec (for testing)

void setup() {
  Serial.begin(115200);

  // **Connect to WiFi**
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("🔄 Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\n✅ Connected to WiFi!");

  // **Initialize Firebase**
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true); // Auto-reconnect WiFi & Firebase
  Serial.println("✅ Firebase Connected!");

  // **Start DHT11 Sensor**
  dht.begin();
  client.setInsecure(); // Required for HTTPS

  // **Set up NTP Time Sync**
  configTime(0, 0, "pool.ntp.org");
}

// **Function to Ensure WiFi is Connected**
void ensureWiFi() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("⚠️ WiFi Disconnected. Reconnecting...");
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    int retries = 0;
    while (WiFi.status() != WL_CONNECTED && retries < 10) {
      Serial.print(".");
      delay(500);
      retries++;
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\n✅ WiFi Reconnected!");
    } else {
      Serial.println("\n❌ WiFi Reconnection Failed!");
    }
  }
}

// **Function to Send Telegram Alerts**
void sendTelegramMessage(String message) {
  ensureWiFi(); // Ensure WiFi is connected before sending alert
  Serial.println("📩 Sending Telegram Alert...");

  String url = "https://api.telegram.org/bot" + String(BOT_TOKEN) + "/sendMessage?chat_id=" + String(CHAT_ID) + "&text=" + message;
  
  for (int i = 0; i < 3; i++) { // Retry 3 times if fails
    client.stop(); // Close any previous connection
    client.setInsecure(); // Force reconnect

    if (client.connect("api.telegram.org", 443)) {
      client.print(String("GET ") + url + " HTTP/1.1\r\n" +
                   "Host: api.telegram.org\r\n" +
                   "Connection: close\r\n\r\n");

      Serial.println("✅ Request Sent to Telegram...");
      while (client.available()) {
        String response = client.readString();
        Serial.println("📨 Telegram Response: " + response);
        if (response.indexOf("\"ok\":true") != -1) {
          return; // Exit if successful
        }
      }
    } else {
      Serial.println("⚠️ Connection to Telegram failed. Retrying...");
      delay(2000);
    }
  }

  Serial.println("❌ Failed to send Telegram alert after 3 attempts.");
}

// **Function to Get Current Timestamp**
String getTimestamp() {
  time_t now = time(nullptr);
  struct tm *tm_struct = localtime(&now);
  char timestamp[30];
  sprintf(timestamp, "%04d-%02d-%02d_%02d-%02d-%02d", tm_struct->tm_year + 1900, tm_struct->tm_mon + 1, tm_struct->tm_mday, tm_struct->tm_hour, tm_struct->tm_min, tm_struct->tm_sec);
  return String(timestamp);
}

void loop() {
  ensureWiFi(); // Ensure WiFi stays connected

  int soilMoisture = analogRead(soilMoisturePin);
  int moisturePercent = map(soilMoisture, 1023, 300, 0, 100);
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();

  // **Check if DHT11 is returning valid data**
  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("⚠️ DHT11 Sensor Error: Failed to read data!");
    return;
  }

  Serial.print("🌡 Temp: "); Serial.print(temperature); Serial.print("°C ");
  Serial.print("💧 Humidity: "); Serial.print(humidity); Serial.print("% ");
  Serial.print("🌱 Soil Moisture: "); Serial.print(moisturePercent); Serial.println("%");

  // **Send Real-time Data to Firebase**
  Firebase.setInt(firebaseData, "/SmartFarming/SoilMoisture", moisturePercent);
  Firebase.setFloat(firebaseData, "/SmartFarming/Temperature", temperature);
  Firebase.setFloat(firebaseData, "/SmartFarming/Humidity", humidity);

  // **Save History Every 100 Seconds**
  if (millis() - lastHistorySave >= historyInterval) {
    lastHistorySave = millis();
    String timestamp = getTimestamp();
    String path = "/SmartFarmingHistory/" + timestamp;

    Serial.println("📤 Trying to save history at: " + path);

    bool success = Firebase.setInt(firebaseData, path + "/SoilMoisture", moisturePercent) &&
                   Firebase.setFloat(firebaseData, path + "/Temperature", temperature) &&
                   Firebase.setFloat(firebaseData, path + "/Humidity", humidity);

    if (success) {
      Serial.println("✅ History saved successfully at " + timestamp);
    } else {
      Serial.println("❌ Failed to save history. ERROR: " + firebaseData.errorReason());
    }
  }

  // **Send Telegram Alerts Only When Status Changes**
  if (moisturePercent < 15 && lastSoilStatus != "Too Dry") {
    sendTelegramMessage("⚠️ Soil is too dry! Add water. 🌧");
    lastSoilStatus = "Too Dry";
  }

  if (temperature > 35 && lastTempStatus != "High Temp") {
    sendTelegramMessage("🔥 Temperature is too high! Keep plants cool. 🌡️");
    lastTempStatus = "High Temp";
  }

  if (humidity < 20 && lastHumidityStatus != "Low Humidity") {
    sendTelegramMessage("💨 Humidity is too low! Consider misting plants. 🌱");
    lastHumidityStatus = "Low Humidity";
  }

  delay(10000); // **Update every 10 seconds**
}
