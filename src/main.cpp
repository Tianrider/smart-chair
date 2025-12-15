#include <Arduino.h>
#include <Servo.h>
#include <SPI.h>
#include <MFRC522.h>


// Pin Definitions
#define SERVO_PIN 21  // Servo Signal Pin (Normal direction)
#define SERVO2_PIN 2 // Servo 2 Signal Pin (Reverse direction)
#define SS_PIN    5   // MFRC522 SDA pin
#define RST_PIN   22  // MFRC522 RST pin
#define TRIG_PIN 4    // HC-SR04 Trigger Pin
#define ECHO_PIN 14   // HC-SR04 Echo Pin
#define DISTANCE_THRESHOLD 40  // Distance threshold in cm (object detected if < 30cm)

// Servo Positions
#define CLOSED_POS 0   // Posisi tertutup
#define OPEN_POS 80    // Posisi terbuka (80 derajat)
#define SERVO2_CLOSED_POS 80  // Servo 2 closed 
#define SERVO2_OPEN_POS 0     // Servo 2 open position (reverse direction)


// Objects
Servo myServo;      // Normal direction servo
Servo myServo2;     // Reverse direction servo
MFRC522 mfrc522(SS_PIN, RST_PIN);

// Allowed RFID UIDs (add your card UIDs here)
String allowedUIDs[] = {
  "7EFD3206",  // Example UID 1
  "0D888104",  // Example UID 2
  "17958304",
  "640A7F04",
  "82577E04",
  "F50B7F04",
  "7B338004"
};
const int numAllowedUIDs = sizeof(allowedUIDs) / sizeof(allowedUIDs[0]);

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("=================================");
  Serial.println("Test Servo Motor + RFID - ESP32");
  Serial.println("=================================");

  // Initialize Servos
  myServo.attach(SERVO_PIN);
  Serial.print("Servo 1 attached to pin ");
  Serial.println(SERVO_PIN);
  
  myServo2.attach(SERVO2_PIN);
  Serial.print("Servo 2 attached to pin ");
  Serial.println(SERVO2_PIN);

  // Initialize HC-SR04 Ultrasonic Sensor
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  Serial.print("HC-SR04 Ultrasonic Sensor initialized (TRIG=");
  Serial.print(TRIG_PIN);
  Serial.print(", ECHO=");
  Serial.print(ECHO_PIN);
  Serial.println(")");

  // Initialize SPI and MFRC522
  Serial.println("Initializing SPI...");
  SPI.begin();
  Serial.println("SPI initialized.");
  Serial.println("Initializing MFRC522...");
  mfrc522.PCD_Init();
  Serial.print("MFRC522 RFID initialized (SDA=");
  Serial.print(SS_PIN);
  Serial.print(", RST=");
  Serial.print(RST_PIN);
  Serial.println(")");

  Serial.println("Setting servos to closed position...");
  myServo.write(CLOSED_POS);
  myServo2.write(SERVO2_CLOSED_POS);
  delay(1000);

  Serial.println("=================================");
  Serial.println("Commands:");
  Serial.println("  'open' - Open both servos");
  Serial.println("  'close' - Close both servos");
  Serial.println("  'sweep' - Test sweep 0-180");
  Serial.println("  Scan RFID chip to OPEN both servos");
  Serial.println("  Servos auto-close after 3x no object detected");
  Serial.println("=================================");
  Serial.println();
}

// Function to check if RFID UID is allowed
bool isUIDAllowed(String uid) {
  for (int i = 0; i < numAllowedUIDs; i++) {
    if (uid.equalsIgnoreCase(allowedUIDs[i])) {
      return true;
    }
  }
  return false;
}

// Function to measure distance using HC-SR04
float getDistance() {
  // Clear the trigger pin
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  
  // Send 10us pulse to trigger
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  
  // Read the echo pin
  long duration = pulseIn(ECHO_PIN, HIGH, 30000); // 30ms timeout
  
  // Calculate distance in cm (duration/2 because sound travels to object and back)
  float distance = duration * 0.034 / 2;
  
  return distance;
}

// Function to move both servos smoothly
void moveServosSmooth(int targetPos1, int targetPos2) {
  int currentPos1 = myServo.read();
  int currentPos2 = myServo2.read();
  
  // Calculate steps needed for each servo
  int steps1 = abs(targetPos1 - currentPos1);
  int steps2 = abs(targetPos2 - currentPos2);
  int maxSteps = max(steps1, steps2);
  
  // Move both servos simultaneously
  for (int step = 0; step <= maxSteps; step++) {
    // Servo 1 movement
    if (step <= steps1) {
      int pos1 = currentPos1 + (targetPos1 - currentPos1) * step / steps1;
      myServo.write(pos1);
    }
    
    // Servo 2 movement
    if (step <= steps2) {
      int pos2 = currentPos2 + (targetPos2 - currentPos2) * step / steps2;
      myServo2.write(pos2);
    }
    
    delay(20); // Delay between each step
  }
}

bool isOpen = false;
unsigned long lastSensorCheck = 0;
const unsigned long sensorCheckInterval = 2000; // Check every 2 seconds
int noObjectCount = 0; // Counter for consecutive no-object detections
const int noObjectThreshold = 3; // Close servo after 3 no-object detections

void loop() {
  unsigned long currentMillis = millis();
  
  // HC-SR04 Ultrasonic Sensor reading (every 2 seconds) - only when servos are open
  if (isOpen && (currentMillis - lastSensorCheck >= sensorCheckInterval)) {
    lastSensorCheck = currentMillis;
    
    float distance = getDistance();
    
    // Check if measurement is valid (0 means timeout/error)
    if (distance > 0 && distance < 400) {
      Serial.print(">>> HC-SR04: Distance = ");
      Serial.print(distance);
      Serial.println(" cm");
      
      if (distance < DISTANCE_THRESHOLD) {
        Serial.println(">>> Object detected (within threshold)!");
        noObjectCount = 0; // Reset counter when object is detected
      } else {
        noObjectCount++;
        Serial.print(">>> No object detected. Count: ");
        Serial.print(noObjectCount);
        Serial.print("/");
        Serial.println(noObjectThreshold);
        
        // Close servos after 3 consecutive no-object detections
        if (noObjectCount >= noObjectThreshold) {
          Serial.println(">>> Auto-closing both servos (no object detected 3 times)...");
          moveServosSmooth(CLOSED_POS, SERVO2_CLOSED_POS);
          isOpen = false;
          noObjectCount = 0;
        }
      }
    } else {
      // Invalid reading - treat as no object
      Serial.println(">>> HC-SR04: Invalid reading (counted as no object)");
      noObjectCount++;
      Serial.print(">>> No object detected. Count: ");
      Serial.print(noObjectCount);
      Serial.print("/");
      Serial.println(noObjectThreshold);
      
      // Close servos after 3 consecutive no-object detections
      if (noObjectCount >= noObjectThreshold) {
        Serial.println(">>> Auto-closing both servos (no object detected 3 times)...");
        moveServosSmooth(CLOSED_POS, SERVO2_CLOSED_POS);
        isOpen = false;
        noObjectCount = 0;
      }
    }
  }

  // Serial command handling
  if (Serial.available() > 0) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    if (command.equalsIgnoreCase("open")) {
      Serial.println(">>> Opening both servos...");
      moveServosSmooth(OPEN_POS, SERVO2_OPEN_POS);
      isOpen = true;
      noObjectCount = 0;
    } else if (command.equalsIgnoreCase("close")) {
      Serial.println(">>> Closing both servos...");
      moveServosSmooth(CLOSED_POS, SERVO2_CLOSED_POS);
      isOpen = false;
      noObjectCount = 0;
    } else if (command.equalsIgnoreCase("sweep")) {
      Serial.println(">>> Sweep servo 0-180...");
      for (int pos = 0; pos <= 180; pos += 10) {
        myServo.write(pos);
        delay(50);
      }
      for (int pos = 180; pos >= 0; pos -= 10) {
        myServo.write(pos);
        delay(50);
      }
      Serial.println(">>> Sweep selesai.");
    } else {
      Serial.println("Perintah tidak dikenali. Gunakan: open, close, sweep");
    }
  }

  // RFID scan handling - only opens servo (doesn't close)
  if (mfrc522.PICC_IsNewCardPresent() && mfrc522.PICC_ReadCardSerial()) {
    // Read UID and convert to string
    String scannedUID = "";
    Serial.print("RFID chip detected. UID: ");
    for (byte i = 0; i < mfrc522.uid.size; i++) {
      if (mfrc522.uid.uidByte[i] < 0x10) {
        scannedUID += "0";
        Serial.print("0");
      }
      scannedUID += String(mfrc522.uid.uidByte[i], HEX);
      Serial.print(mfrc522.uid.uidByte[i], HEX);
    }
    Serial.println();
    scannedUID.toUpperCase(); // Normalize to uppercase

    // Check if UID is allowed
    if (isUIDAllowed(scannedUID)) {
      Serial.println(">>> Access GRANTED!");
      
      // Only open servos if they're closed
      if (!isOpen) {
        Serial.println(">>> Opening both servos...");
        moveServosSmooth(OPEN_POS, SERVO2_OPEN_POS);
        isOpen = true;
        noObjectCount = 0; // Reset counter when opening
      } else {
        Serial.println(">>> Servos already open, ignoring RFID.");
      }
    } else {
      Serial.println(">>> Access DENIED! Unauthorized card.");
    }
    
    mfrc522.PICC_HaltA();
    mfrc522.PCD_StopCrypto1();

    delay(1000); // debounce delay
  }
}