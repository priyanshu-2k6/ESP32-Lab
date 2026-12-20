#include <WiFi.h>
#include <HTTPClient.h>
#include "secrets.h"

// --- Pin Definitions ---
const int TRIG_PIN = 5;
const int ECHO_PIN = 18;
const int BUZZER_PIN = 19;

// --- Small-Scale Distance Thresholds (cm) ---
const float MAX_DISTANCE_CM = 50.0;    // Maximum cap for clear/out-of-range state
const float BEEP_START_CM = 40.0;      // Beeping starts at 40cm and below
const float CLOSE_ZONE_CM = 10.0;      // At or below 10cm: switch to 1cm serial prints
const float STOP_ZONE_CM = 5.0;        // At or below 5cm: continuous monotonous tone

// --- Timing Variables (Non-Blocking) ---
unsigned long prevSensorMillis = 0;
const unsigned long sensorInterval = 50;      // Continuous sensing every 50ms

unsigned long prevBuzzerMillis = 0;
bool buzzerState = false;

unsigned long prevUploadMillis = 0;
// Set to 16000 (16s) for ThingSpeak free tier, or 16 for 16ms local testing
const unsigned long uploadInterval = 16000;   

// --- Global Data Variables ---
float distanceCm = MAX_DISTANCE_CM;
float lastValidDistance = MAX_DISTANCE_CM;
long beepInterval = 0;

// --- Serial Print Threshold Tracking ---
float lastPrintedDistance = -999.0;

void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  // --- Wi-Fi Connection ---
  delay(5000);

  WiFi.mode(WIFI_STA);
  Serial.printf("Connecting to %s", ssid);
  WiFi.begin(ssid, pass);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nConnected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  unsigned long currentMillis = millis();

  // 1. CONTINUOUS SENSOR READING & CONDITIONAL SERIAL LOGGING
  if (currentMillis - prevSensorMillis >= sensorInterval) {
    prevSensorMillis = currentMillis;
    distanceCm = readUltrasonicDistance();
    beepInterval = calculateBeepInterval(distanceCm);

    // Print every 1cm inside the 10cm close zone, otherwise every 5cm
    float printThreshold = (distanceCm <= CLOSE_ZONE_CM) ? 1.0 : 5.0;

    if (abs(distanceCm - lastPrintedDistance) >= printThreshold) {
      lastPrintedDistance = distanceCm;
      Serial.printf("[Live] Dist: %.2f cm | Beep Interval: %ld ms\n", distanceCm, beepInterval);
    }
  }

  // 2. INSTANTANEOUS BUZZER CONTROL
  handleBuzzer(currentMillis, distanceCm, beepInterval);

  // 3. PERIODIC THINGSPEAK UPLOAD (Field 1: Distance, Field 2: Beep Interval)
  if (millis() - prevUploadMillis >= uploadInterval) {
    prevUploadMillis = millis();

    if (WiFi.status() == WL_CONNECTED) {
      HTTPClient http;
      http.setTimeout(2000);

      String url = String(server)
                 + "&field1=" + String(distanceCm, 2)
                 + "&field2=" + String(beepInterval);

      http.begin(url);
      int httpCode = http.GET();

      if (httpCode > 0) {
        Serial.printf("Sent! Entry ID: %s | Dist: %.2f cm | Beep: %ld ms\n",
                      http.getString().c_str(), distanceCm, beepInterval);
      } else {
        Serial.printf("Error sending data: %s\n", http.errorToString(httpCode).c_str());
      }
      http.end();
    }
  }
}

// Reads HC-SR04 distance in cm with anti-garbage filtering and 50cm cap
float readUltrasonicDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 15000);

  if (duration == 0) {
    lastValidDistance = MAX_DISTANCE_CM;
    return lastValidDistance;
  }

  float rawCm = (duration * 0.0343) / 2.0;

  // Ignore invalid HC-SR04 blind-spot (< 2cm) or extreme echo glitches (> 250cm)
  if (rawCm < 2.0 || rawCm > 250.0) {
    return lastValidDistance;
  }

  // Clamp any valid reading above 50cm to 50.0 cm
  if (rawCm > MAX_DISTANCE_CM) {
    rawCm = MAX_DISTANCE_CM;
  }

  lastValidDistance = rawCm;
  return lastValidDistance;
}

// Calculates stepped parking guidance beep interval (ms) every 5cm
long calculateBeepInterval(float distance) {
  if (distance > BEEP_START_CM) {
    return 0;    // > 40cm: Object detected (up to 50cm), buzzer silent
  } else if (distance > 35.0) {
    return 800;  // 35cm - 40cm: Very slow beeps
  } else if (distance > 30.0) {
    return 650;  // 30cm - 35cm: Slow beeps
  } else if (distance > 25.0) {
    return 500;  // 25cm - 30cm: Moderate beeps
  } else if (distance > 20.0) {
    return 350;  // 20cm - 25cm: Medium-fast beeps
  } else if (distance > 15.0) {
    return 220;  // 15cm - 20cm: Fast beeps
  } else if (distance > CLOSE_ZONE_CM) {
    return 100;  // 10cm - 15cm: Very fast beeps
  } else if (distance > STOP_ZONE_CM) {
    return 60;   // 5cm - 10cm: Urgent rapid beeps (10cm rule)
  } else {
    return 1;    // <= 5cm: Continuous monotonous tone
  }
}

// Non-blocking buzzer toggle
void handleBuzzer(unsigned long currentMillis, float distance, long interval) {
  if (distance > BEEP_START_CM || interval == 0) {
    digitalWrite(BUZZER_PIN, LOW);
    buzzerState = false;
  } else if (distance <= STOP_ZONE_CM) {
    digitalWrite(BUZZER_PIN, HIGH); // Continuous monotonous tone
    buzzerState = true;
  } else {
    if (currentMillis - prevBuzzerMillis >= (unsigned long)interval) {
      prevBuzzerMillis = currentMillis;
      buzzerState = !buzzerState;
      digitalWrite(BUZZER_PIN, buzzerState ? HIGH : LOW);
    }
  }
}
