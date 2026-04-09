// --- Pin Definitions ---
const int trigPin = 5;  // D1
const int echoPin = 4;  // D2
const int irPin = 14;    // D5

void setup() {
  Serial.begin(115200);
  
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(irPin, INPUT);

  Serial.println("\n--- Sensor Diagnostic Test Started ---");
}

void loop() {
  // --- 1. Test Ultrasonic Sensor ---
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  
  // FIXED: Added a 30,000 microsecond timeout so it doesn't jump to 4000+ cm
  long duration = pulseIn(echoPin, HIGH, 30000); 
  
  int distance;
  if (duration == 0) {
    distance = 0; // If it times out, just report 0 instead of a garbage number
  } else {
    distance = duration * 0.034 / 2; // Convert to cm
  }

  // --- 2. Test IR Sensor ---
  int irState = digitalRead(irPin);

  // --- 3. Print Results to Serial Monitor ---
  Serial.print("Ultrasonic Distance: ");
  if (distance == 0) {
    Serial.print("Out of range! |  ");
  } else {
    Serial.print(distance);
    Serial.print(" cm          |  ");
  }
  
  Serial.print("IR Sensor State: ");
  if (irState == LOW) {
    Serial.println("OBJECT DETECTED (0)");
  } else {
    Serial.println("CLEAR (1)");
  }

  delay(1000); 
}