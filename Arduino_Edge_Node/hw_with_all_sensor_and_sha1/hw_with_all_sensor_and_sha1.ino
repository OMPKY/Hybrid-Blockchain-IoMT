#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include "DHT.h" 
#include <Hash.h>

// my Wi-Fi
const char* ssid = "iQOO 7";         
const char* password = "statusbariqoo"; 

// --- Raspberry Pi Server Settings ---
const char* serverName = "http://10.179.251.82:5000/api/healthdata";

// --- SECURITY: SHARED SECRET KEY ---
// This never goes over the Wi-Fi! It is hidden inside the hardware.
const String SECRET_KEY = "MySecretKey2026"; 

// --- Pin Definitions ---
const int trigPin = 5;  // D1
const int echoPin = 4;  // D2
const int irPin = 14;   // D5 
#define DHTPIN 12       // D6 
#define DHTTYPE DHT11   

DHT dht(DHTPIN, DHTTYPE); 

void setup() {
  Serial.begin(115200);
  
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(irPin, INPUT);
  
  dht.begin(); 

  Serial.println();
  Serial.println("--- Booting SECURE Edge Node ---");
  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(ssid);
  
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWi-Fi connected successfully!");
  Serial.print("ESP8266 IP Address: ");
  Serial.println(WiFi.localIP());
  Serial.println("-------------------------");
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClient client;
    HTTPClient http;

    // --- 1. Read Sensors ---
    float t = dht.readTemperature(); 
    float h = dht.readHumidity();    
    if (isnan(t) || isnan(h)) {
      t = 37.0; 
      h = 50.0;
    }

    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
    
    long duration = pulseIn(echoPin, HIGH, 30000); 
    int distance = (duration == 0) ? 0 : duration * 0.034 / 2;
    int simulatedHeartRate = distance; 
    if (simulatedHeartRate > 200) simulatedHeartRate = 200; 

    int irState = digitalRead(irPin);
    int simulatedSpO2 = (irState == LOW) ? 85 : 98; 

    String deviceId = "ESP8266_Node_1";

    // ---  SECURITY LAYER: CRYPTOGRAPHIC SIGNATURE ---
    // Convert floats to Strings with exactly 2 decimal places to match Python
    String t_str = String(t, 2); 
    String h_str = String(h, 2);
    String hr_str = String(simulatedHeartRate);
    String spo2_str = String(simulatedSpO2);

    // Mixing all the data together with the secret key
    String messageToHash = deviceId + t_str + h_str + hr_str + spo2_str + SECRET_KEY;
    
    // Hash it! (Creates a 40-character tamper-proof mathematical string)
    String digitalSignature = sha1(messageToHash); 

    // ---  Package Data as JSON ---
    String jsonPayload = "{";
    jsonPayload += "\"signature\":\"" + digitalSignature + "\","; // Send signature instead of password
    jsonPayload += "\"device_id\":\"" + deviceId + "\",";
    jsonPayload += "\"temperature\":" + t_str + ","; 
    jsonPayload += "\"humidity\":" + h_str + ",";    
    jsonPayload += "\"heart_rate\":" + hr_str + ",";
    jsonPayload += "\"spo2\":" + spo2_str + ",";
    jsonPayload += "\"status\":\"active\"";
    jsonPayload += "}";

    // ---  Sending Data to Raspberry Pi ---
    Serial.println("\n[SECURE] Sending Payload: " + jsonPayload);
    
    http.begin(client, serverName);
    http.addHeader("Content-Type", "application/json"); 
    
    int httpResponseCode = http.POST(jsonPayload);
    
    if (httpResponseCode > 0) {
      Serial.print("HTTP Response code: ");
      Serial.println(httpResponseCode); 
    } else {
      Serial.print("Connection Error: ");
      Serial.println(httpResponseCode); 
    }
    http.end(); 
  } else {
    Serial.println("Wi-Fi Disconnected. Trying to reconnect...");
  }
  delay(3000); 
}