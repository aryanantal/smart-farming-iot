#include <ESP8266WiFi.h>
#include <FirebaseESP8266.h>
#include <DHT.h>

#define WIFI_SSID "Vishesh-5g"
#define WIFI_PASSWORD "Vishesh8864#"

// Firebase Credentials
#define FIREBASE_HOST "smart-farming-app-8eba8-default-rtdb.firebaseio.com"
#define FIREBASE_AUTH "AIzaSyBZUKjZMQZWH-U_CC64UXoP6YhYCrvXQ44"

#define DHTPIN D4  // Connect DHT sensor to GPIO2 (D4 on NodeMCU)
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

#define SOIL_MOISTURE_PIN A0  // Analog pin for soil moisture sensor

// Manually assigned unique device ID
String deviceID = "DEVICE_001";

// Firebase setup
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n🚀 Smart Farming Device Starting...");
  Serial.print("📌 Device ID: ");
  Serial.println(deviceID);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("🔗 Connecting to WiFi");
  
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(1000);
  }
  
  Serial.println("\n✅ Connected to WiFi!");
  Serial.print("🛜 IP Address: ");
  Serial.println(WiFi.localIP());

  // Firebase setup
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  dht.begin();
}

void loop() {
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();
  int soilMoisture = analogRead(SOIL_MOISTURE_PIN);

  Serial.println("📡 Sending Data to Firebase...");
  Serial.print("🌡 Temp: "); Serial.print(temperature); Serial.println("°C");
  Serial.print("💧 Humidity: "); Serial.print(humidity); Serial.println("%");
  Serial.print("🌱 Soil Moisture: "); Serial.print(soilMoisture); Serial.println("%");
  
  // Firebase JSON structure
  FirebaseJson json;
  json.set("Temperature", temperature);
  json.set("Humidity", humidity);
  json.set("SoilMoisture", soilMoisture);

  // Firebase Path: /SmartFarming/DEVICE_001
  String firebasePath = "/SmartFarming/" + deviceID;

  if (Firebase.setJSON(fbdo, firebasePath.c_str(), json)) { // ✅ FIXED CODE
    Serial.println("✅ Data Sent Successfully!");
  } else {
    Serial.print("❌ Firebase Error: ");
    Serial.println(fbdo.errorReason());
  }

  delay(5000);  // Wait 5 seconds before sending data again
}
