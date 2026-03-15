#include <ESP8266WiFi.h>
#include <FirebaseESP8266.h>
#include <WiFiClientSecure.h>
#include <DHT.h>
#include <EEPROM.h>
#include <time.h>

// WiFi Credentials
#define WIFI_SSID "Vishesh-5g"
#define WIFI_PASSWORD "Vishesh8864#"

// Firebase Credentials
#define FIREBASE_HOST "smart-farming-app-8eba8-default-rtdb.firebaseio.com"
#define FIREBASE_AUTH "AIzaSyBZUKjZMQZWH-U_CC64UXoP6YhYCrvXQ44"

// Telegram Bot Credentials
#define BOT_TOKEN "8042105525:AAGn2k7Fi4Yv42B6ZAea0FIw9now"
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

// Track last alert times
unsigned long lastCriticalAlert = 0;
unsigned long lastDailyAlert = 0;
const unsigned long criticalInterval = 1800000; // 30 minutes
const unsigned long dailyInterval = 86400000;   // 24 hours

// Track last status to avoid duplicate alerts
String lastSoilStatus = "";
unsigned long lastHistorySave = 0;
const unsigned long historyInterval = 100000; // Save history every 100 sec

// Unique Device ID
String deviceID;

void generateDeviceID() {
    deviceID = "ESP" + String(ESP.getChipId(), HEX);
    Serial.println("Device ID: " + deviceID);
}

void setup() {
    Serial.begin(115200);
    EEPROM.begin(512);
    generateDeviceID();

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\n✅ Connected to WiFi!");

    config.host = FIREBASE_HOST;
    config.signer.tokens.legacy_token = FIREBASE_AUTH;
    Firebase.begin(&config, &auth);
    Firebase.reconnectWiFi(true);
    Serial.println("✅ Firebase Connected!");

    dht.begin();
    client.setInsecure();
    configTime(0, 0, "pool.ntp.org");
}

void sendTelegramMessage(String message) {
    if (WiFi.status() != WL_CONNECTED) return;
    String url = "https://api.telegram.org/bot" + String(BOT_TOKEN) + "/sendMessage?chat_id=" + String(CHAT_ID) + "&text=" + message;
    client.stop();
    if (client.connect("api.telegram.org", 443)) {
        client.print("GET " + url + " HTTP/1.1\r\nHost: api.telegram.org\r\nConnection: close\r\n\r\n");
        while (client.available()) {
            String response = client.readString();
            if (response.indexOf("\"ok\":true") != -1) return;
        }
    }
}

String getTimestamp() {
    time_t now = time(nullptr);
    struct tm *tm_struct = localtime(&now);
    char timestamp[30];
    sprintf(timestamp, "%04d-%02d-%02d_%02d-%02d-%02d", tm_struct->tm_year + 1900, tm_struct->tm_mon + 1, tm_struct->tm_mday, tm_struct->tm_hour, tm_struct->tm_min, tm_struct->tm_sec);
    return String(timestamp);
}

void loop() {
    if (WiFi.status() != WL_CONNECTED) WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    
    int soilMoisture = analogRead(soilMoisturePin);
    int moisturePercent = map(soilMoisture, 1023, 300, 0, 100);
    float humidity = dht.readHumidity();
    float temperature = dht.readTemperature();
    if (isnan(humidity) || isnan(temperature)) return;

    String basePath = "/SmartFarming/" + deviceID;
    Firebase.setInt(firebaseData, basePath + "/SoilMoisture", moisturePercent);
    Firebase.setFloat(firebaseData, basePath + "/Temperature", temperature);
    Firebase.setFloat(firebaseData, basePath + "/Humidity", humidity);

    if (millis() - lastHistorySave >= historyInterval) {
        lastHistorySave = millis();
        String timestamp = getTimestamp();
        String historyPath = "/SmartFarmingHistory/" + deviceID + "/" + timestamp;
        Firebase.setInt(firebaseData, historyPath + "/SoilMoisture", moisturePercent);
        Firebase.setFloat(firebaseData, historyPath + "/Temperature", temperature);
        Firebase.setFloat(firebaseData, historyPath + "/Humidity", humidity);
    }

    String message = "🌱 Soil Moisture: " + String(moisturePercent) + "%\n";
    message += "🌡 Temperature: " + String(temperature) + "°C\n";
    message += "💧 Humidity: " + String(humidity) + "%\n";

    unsigned long currentMillis = millis();
    if ((moisturePercent <= 10 || moisturePercent >= 81) && (currentMillis - lastCriticalAlert >= criticalInterval)) {
        sendTelegramMessage("🚨 Critical Alert!\n" + message);
        lastCriticalAlert = currentMillis;
    } 
    else if ((moisturePercent >= 11 && moisturePercent <= 30) || (moisturePercent >= 61 && moisturePercent <= 80)) {
        if (lastSoilStatus != "DailyAlert" && (currentMillis - lastDailyAlert >= dailyInterval)) {
            sendTelegramMessage("⚠️ Warning!\n" + message);
            lastDailyAlert = currentMillis;
            lastSoilStatus = "DailyAlert";
        }
    } 
    else {
        lastSoilStatus = "Optimal";
    }

    delay(10000);
}
