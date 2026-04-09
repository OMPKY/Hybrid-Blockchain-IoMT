#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>

// my Wi-Fi
const char* ssid = "iQOO 7";         
const char* password = "statusbariqoo"; 

// --- Raspberry Pi Server Settings ---
// i will update this IP later.
const char* serverName = "http://10.85.236.82:5000/api/healthdata";

// --- Pin Definitions ---
const int trigPin = 5;  // D1 (Ultrasonic Trig)
const int echoPin = 4;  // D2 (Ultrasonic Echo)
const int irPin = 14;   // D5 (IR Sensor OUT) 

void setup() {
  Serial.begin(115200);
  
  // Initialize Pins
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(irPin, INPUT);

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

    // --- 1. Read Ultrasonic Sensor (Simulated Heart Rate) ---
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

    // --- 2. Read IR Sensor (Simulated SpO2) ---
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

// --- 3. Package Data as JSON ---
    String jsonPayload = "{";
    jsonPayload += "\"auth_token\":\"Secure_IoMT_Pass_2026\",";
    jsonPayload += "\"device_id\":\"ESP8266_Node_1\",";
    jsonPayload += "\"heart_rate\":" + String(simulatedHeartRate) + ",";
    jsonPayload += "\"spo2\":" + String(simulatedSpO2) + ",";
    jsonPayload += "\"status\":\"active\"";
    jsonPayload += "}";

    // --- 4. Send Data to Raspberry Pi ---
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