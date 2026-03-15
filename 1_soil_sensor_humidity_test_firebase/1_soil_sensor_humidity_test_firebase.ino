#include <ESP8266WiFi.h>
#include <FirebaseESP8266.h>
#include <DHT.h>

// WiFi Credentials
#define WIFI_SSID "Vishesh-5g"
#define WIFI_PASSWORD "Vishesh8864#"

// Firebase Credentials
#define FIREBASE_HOST "smart-farming-app-8eba8-default-rtdb.firebaseio.com"
#define FIREBASE_AUTH "AIzaSyBZUKjZMQZWH-U_CC64UXoP6YhYCrvXQ44"

// DHT11 Sensor Setup
#define DHTPIN 2  // D4 on ESP8266
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// Firebase Setup
FirebaseData firebaseData;
FirebaseAuth auth;
FirebaseConfig config;

int soilMoisturePin = A0;

void setup() {
  Serial.begin(115200);
  
  // Connect to WiFi
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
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
}

void loop() {
  // Read Sensor Data
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();
  int soilMoisture = analogRead(soilMoisturePin);
  int moisturePercent = map(soilMoisture, 1023, 300, 0, 100);

  // Display Sensor Data
  Serial.print("Temp: "); Serial.print(temperature); Serial.print("°C ");
  Serial.print("Humidity: "); Serial.print(humidity); Serial.print("% ");
  Serial.print("Soil Moisture: "); Serial.print(moisturePercent); Serial.println("%");

  // Send Data to Firebase
  Firebase.setFloat(firebaseData, "/SmartFarming/Temperature", temperature);
  Firebase.setFloat(firebaseData, "/SmartFarming/Humidity", humidity);
  Firebase.setInt(firebaseData, "/SmartFarming/SoilMoisture", moisturePercent);

  delay(5000);  // Send data every 5 seconds
}
