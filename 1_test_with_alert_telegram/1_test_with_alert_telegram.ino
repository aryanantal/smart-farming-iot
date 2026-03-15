#include <ESP8266WiFi.h>
#include <FirebaseESP8266.h>
#include <WiFiClientSecure.h>
#include <DHT.h>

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

void setup() {
  Serial.begin(115200);
  
  // Connect to WiFi
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\nConnected to WiFi!");

  // Initialize Firebase
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);

  // Start DHT11 Sensor
  dht.begin();
  Serial.println("Firebase Connected!");
  client.setInsecure(); // Required for HTTPS
}

// Function to Encode Message for Telegram
String urlEncode(String msg) {
  msg.replace(" ", "%20");
  msg.replace("\n", "%0A");
  return msg;
}

// Function to Send Telegram Alerts
void sendTelegramMessage(String message) {
  Serial.println("Sending Telegram Alert...");
  String url = "https://api.telegram.org/bot" + String(BOT_TOKEN) + "/sendMessage?chat_id=" + String(CHAT_ID) + "&text=" + urlEncode(message);

  if (client.connect("api.telegram.org", 443)) {
    client.print(String("GET ") + url + " HTTP/1.1\r\n" +
                 "Host: api.telegram.org\r\n" +
                 "Connection: close\r\n\r\n");

    Serial.println("Request Sent to Telegram...");
    while (client.available()) {
      String response = client.readString();
      Serial.println("Telegram Response: " + response);
    }

  } else {
    Serial.println("⚠️ Connection to Telegram failed!");
  }
  client.stop();  // Close connection properly
}

void loop() {
  int soilMoisture = analogRead(soilMoisturePin);
  int moisturePercent = map(soilMoisture, 1023, 300, 0, 100);
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();

  // Check if DHT11 is returning valid data
  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("⚠️ DHT11 Sensor Error: Failed to read data!");
    return;  // Skip this loop iteration
  }

  Serial.print("Temp: "); Serial.print(temperature); Serial.print("°C ");
  Serial.print("Humidity: "); Serial.print(humidity); Serial.print("% ");
  Serial.print("Soil Moisture: "); Serial.print(moisturePercent); Serial.println("%");

  // Determine Soil Status
  String soilStatus;
  if (moisturePercent < 15) {
    soilStatus = "Too Dry";  
  } else if (moisturePercent > 100) {
    soilStatus = "Too Wet";  
  } else {
    soilStatus = "Fine";
  }

  // Determine Temperature Status
  String tempStatus;
  if (temperature > 35) {
    tempStatus = "High Temp";  
  } else {
    tempStatus = "Normal";
  }

  // Determine Humidity Status
  String humidityStatus;
  if (humidity < 20) {
    humidityStatus = "Low Humidity";  
  } else {
    humidityStatus = "Normal";
  }

  // Send data to Firebase
  Firebase.setInt(firebaseData, "/SmartFarming/SoilMoisture", moisturePercent);
  Firebase.setString(firebaseData, "/SmartFarming/SoilStatus", soilStatus);
  Firebase.setFloat(firebaseData, "/SmartFarming/Temperature", temperature);
  Firebase.setString(firebaseData, "/SmartFarming/TempStatus", tempStatus);
  Firebase.setFloat(firebaseData, "/SmartFarming/Humidity", humidity);
  Firebase.setString(firebaseData, "/SmartFarming/HumidityStatus", humidityStatus);

  // Alert Only When Status Changes
  if (soilStatus != lastSoilStatus) {
    if (soilStatus == "Too Dry") {
      sendTelegramMessage("⚠️ Soil is too dry! Add water. 🌧");
    } else if (soilStatus == "Too Wet") {
      sendTelegramMessage("🚫 Soil is too wet! Stop watering.");
    } else if (soilStatus == "Fine") {
      sendTelegramMessage("✅ Soil moisture is now fine. 🌿");
    }
    lastSoilStatus = soilStatus;
  }

  if (tempStatus != lastTempStatus) {
    if (tempStatus == "High Temp") {
      sendTelegramMessage("🔥 Temperature is too high! Keep plants cool. 🌡️");
    } else {
      sendTelegramMessage("✅ Temperature is normal. 🌡️");
    }
    lastTempStatus = tempStatus;
  }

  if (humidityStatus != lastHumidityStatus) {
    if (humidityStatus == "Low Humidity") {
      sendTelegramMessage("💨 Humidity is too low! Consider misting plants. 🌱");
    } else {
      sendTelegramMessage("✅ Humidity is normal. 💧");
    }
    lastHumidityStatus = humidityStatus;
  }

  delay(10000); // Check data every 10 seconds
}
