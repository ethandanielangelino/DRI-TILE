/*
  DRI-TILE Automatic Drainage System
  ----------------------------------
  Hardware assumed:
  - Arduino Uno/Nano
  - HC-SR04 ultrasonic distance sensor
  - Servo motor

  Operation:
  1. The ultrasonic sensor measures the distance to the water surface.
  2. When the measured distance is 3 cm or less, the servo opens the drain flap.
  3. The drain remains open for a few seconds.
  4. The servo closes the flap again.
  5. A short cooldown prevents the flap from repeatedly opening immediately.

  Wiring:
  HC-SR04 VCC  -> Arduino 5V
  HC-SR04 GND  -> Arduino GND
  HC-SR04 TRIG -> Arduino pin 9
  HC-SR04 ECHO -> Arduino pin 10

  Servo signal -> Arduino pin 6
  Servo VCC    -> suitable 5V supply
  Servo GND    -> common GND with Arduino

  Important:
  A servo may draw more current than the Arduino 5V pin can safely provide.
  For a larger servo, use an external regulated 5V supply and connect its
  ground to the Arduino ground.
*/

#include <Servo.h>

// ---------------- Pin configuration ----------------
const byte TRIG_PIN = 9;
const byte ECHO_PIN = 10;
const byte SERVO_PIN = 6;

// ---------------- Distance settings ----------------
// Drain is triggered when the water surface is this close to the sensor.
const float TRIGGER_DISTANCE_CM = 3.0;

// The system must read the trigger distance several times consecutively
// before opening, helping to reduce false triggers.
const byte REQUIRED_CLOSE_READINGS = 3;

// ---------------- Servo settings ----------------
// Change these angles if your flap opens in the opposite direction.
const int CLOSED_ANGLE = 0;
const int OPEN_ANGLE = 90;

// Time for which the drainage flap remains open.
const unsigned long DRAIN_OPEN_TIME_MS = 5000;

// Delay before the system can trigger another drainage cycle.
const unsigned long COOLDOWN_TIME_MS = 3000;

// Time between distance measurements.
const unsigned long MEASUREMENT_INTERVAL_MS = 200;

// Maximum accepted sensor distance.
// This also limits how long pulseIn() waits for an echo.
const float MAX_DISTANCE_CM = 100.0;

Servo drainServo;

unsigned long lastMeasurementTime = 0;
unsigned long lastDrainTime = 0;
byte closeReadingCount = 0;


/*
  Measures distance using the HC-SR04 sensor.

  Returns:
  - Distance in centimetres when a valid echo is received.
  - -1 when no valid reading is received.
*/
float readDistanceCm() {
  // Ensure a clean LOW pulse before triggering.
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  // Send the 10 microsecond trigger pulse.
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // Approximate timeout:
  // sound travels about 58 microseconds per centimetre for a round trip.
  unsigned long timeoutUs = (unsigned long)(MAX_DISTANCE_CM * 58.0);

  unsigned long echoDuration = pulseIn(ECHO_PIN, HIGH, timeoutUs);

  // A duration of 0 means that no echo was received before timeout.
  if (echoDuration == 0) {
    return -1.0;
  }

  // Convert round-trip travel time into one-way distance.
  float distanceCm = echoDuration * 0.0343 / 2.0;

  if (distanceCm <= 0 || distanceCm > MAX_DISTANCE_CM) {
    return -1.0;
  }

  return distanceCm;
}


/*
  Opens the drain flap, waits for water to drain,
  and then closes the flap.
*/
void runDrainCycle() {
  Serial.println("Water level threshold reached.");
  Serial.println("Opening drainage flap...");

  drainServo.write(OPEN_ANGLE);
  delay(DRAIN_OPEN_TIME_MS);

  Serial.println("Closing drainage flap...");
  drainServo.write(CLOSED_ANGLE);

  lastDrainTime = millis();
  closeReadingCount = 0;

  Serial.println("Drainage cycle completed.");
}


void setup() {
  Serial.begin(9600);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  drainServo.attach(SERVO_PIN);
  drainServo.write(CLOSED_ANGLE);

  delay(1000);

  Serial.println("DRI-TILE automatic drainage system started.");
  Serial.println("Trigger distance: 3.0 cm or less.");
}


void loop() {
  unsigned long currentTime = millis();

  // Take measurements only at the chosen interval.
  if (currentTime - lastMeasurementTime < MEASUREMENT_INTERVAL_MS) {
    return;
  }

  lastMeasurementTime = currentTime;

  float distanceCm = readDistanceCm();

  if (distanceCm < 0) {
    Serial.println("Distance reading unavailable.");
    closeReadingCount = 0;
    return;
  }

  Serial.print("Measured distance: ");
  Serial.print(distanceCm, 1);
  Serial.println(" cm");

  // Do not trigger another cycle during the cooldown period.
  if (currentTime - lastDrainTime < COOLDOWN_TIME_MS) {
    closeReadingCount = 0;
    return;
  }

  // Count consecutive readings at or below the 3 cm threshold.
  if (distanceCm <= TRIGGER_DISTANCE_CM) {
    closeReadingCount++;

    Serial.print("Close reading count: ");
    Serial.println(closeReadingCount);

    if (closeReadingCount >= REQUIRED_CLOSE_READINGS) {
      runDrainCycle();
    }
  } else {
    // Reset the count when the water is farther than the threshold.
    closeReadingCount = 0;
  }
}
