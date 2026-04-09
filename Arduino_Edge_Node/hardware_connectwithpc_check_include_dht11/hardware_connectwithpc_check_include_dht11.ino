#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include "DHT.h" // NEW: Include the DHT library

// my Wi-Fi
const char* ssid = "iQOO 7";         
const char* password = "statusbariqoo"; 

// --- Raspberry Pi Server Settings ---
// i will update this IP later.
const char* serverName = "http://10.179.251.82:5000/api/healthdata";

// --- Pin Definitions ---
const int trigPin = 5;  // D1 (Ultrasonic Trig)
const int echoPin = 4;  // D2 (Ultrasonic Echo)
const int irPin = 14;   // D5 (IR Sensor OUT) 
#define DHTPIN 12 // D6 (Safe Pin)
#define DHTTYPE DHT11   // Define sensor type

DHT dht(DHTPIN, DHTTYPE); // Initialize DHT sensor

void setup() {
  Serial.begin(115200);
  
  // Initialize Pins
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(irPin, INPUT);
  
  dht.begin(); // NEW: Start the DHT11 sensor

  // Connect to Wi-Fi
  Serial.println();
  Serial.println("--- Booting Edge Node ---");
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

    // --- 1. Read DHT11 (REAL Temperature & Humidity) ---
    float t = dht.readTemperature(); // Read temp in Celsius
    float h = dht.readHumidity();    // Read humidity
    
    // If DHT11 fails to read, set safe default values so it doesn't crash
    if (isnan(t) || isnan(h)) {
      t = 37.0; // Normal body temp
      h = 50.0;
    }

    // --- 2. Read Ultrasonic Sensor (Simulated Heart Rate) ---
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
    
    // 30ms timeout to prevent the 4000+ cm garbage readings
    long duration = pulseIn(echoPin, HIGH, 30000); 
    
    int distance;
    if (duration == 0) {
      distance = 0; // Handled timeout
    } else {
      distance = duration * 0.034 / 2; // Convert to cm
    }
    
    // Constrain distance to simulate realistic/abnormal HR (0 to 200)
    int simulatedHeartRate = distance; 
    if (simulatedHeartRate > 200) simulatedHeartRate = 200; 

    // --- 3. Read IR Sensor (Simulated SpO2) ---
    int irState = digitalRead(irPin);
    int simulatedSpO2;
    
    // REVERSED LOGIC FOR EASIER TESTING:
    if (irState == LOW) {
      // OBJECT DETECTED (0): You put your hand in front of it.
      simulatedSpO2 = 85; // Simulate a CRITICAL drop in oxygen
    } else {
      // CLEAR (1): Sensor is just sitting idle on the desk.
      simulatedSpO2 = 98; // Simulate a HEALTHY oxygen level
    }

    // --- 4. Package Data as JSON (Now including DHT11!) ---
    String jsonPayload = "{";
    jsonPayload += "\"auth_token\":\"Secure_IoMT_Pass_2026\",";
    jsonPayload += "\"device_id\":\"ESP8266_Node_1\",";
    jsonPayload += "\"temperature\":" + String(t) + ","; // NEW
    jsonPayload += "\"humidity\":" + String(h) + ",";    // NEW
    jsonPayload += "\"heart_rate\":" + String(simulatedHeartRate) + ",";
    jsonPayload += "\"spo2\":" + String(simulatedSpO2) + ",";
    jsonPayload += "\"status\":\"active\"";
    jsonPayload += "}";

    // --- 5. Send Data to Raspberry Pi ---
    Serial.println("\nSending Data: " + jsonPayload);
    
    http.begin(client, serverName);
    http.addHeader("Content-Type", "application/json"); 
    
    int httpResponseCode = http.POST(jsonPayload);
    
    if (httpResponseCode > 0) {
      Serial.print("HTTP Response code: ");
      Serial.println(httpResponseCode); // Should print 200 when the Pi is running
    } else {
      Serial.print("Connection Error (Is the Pi server running?): ");
      Serial.println(httpResponseCode); // Will print an error until we set up the Pi
    }
    
    http.end(); // Free resources
  } else {
    Serial.println("Wi-Fi Disconnected. Trying to reconnect...");
  }

  // Wait 3 seconds before sending the next batch of data
  delay(3000); 
}