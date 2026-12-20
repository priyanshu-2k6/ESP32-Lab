# ESP32 Smart Parking Guidance System (HC-SR04 + Buzzer + ThingSpeak)

A small-scale ultrasonic parking guidance prototype built with an **ESP32**, **HC-SR04 ultrasonic sensor**, and an **active/passive buzzer**, paired with real-time **ThingSpeak** IoT telemetry.

The firmware uses non-blocking `millis()` timers so ultrasonic sensing, stepped acoustic warnings, and Serial Monitor diagnostics run continuously in real time without freezing during periodic Wi-Fi HTTP uploads.

---

## Features

* **Continuous Non-Blocking Sensing:** Polls the HC-SR04 every `50 ms` (`20 Hz`) using `millis()` instead of blocking `delay()` calls.
* **Stepped Parking Radar Zones:** Decreases the buzzer beep interval in crisp **5 cm** steps starting from `40 cm` down to `10 cm`, accelerates to urgent rapid pulses between `5 cm` and `10 cm`, and locks into a continuous monotonous tone at `<= 5 cm`.
* **Anti-Garbage Data Filtering:** Clamps out-of-range/clear states cleanly to `50.00 cm` and filters out `< 2 cm` blind-spot noise or echo spikes so ThingSpeak charts remain clean.
* **Adaptive Serial Monitor Logging:** Prints distance and beep interval updates every **5 cm** during normal approach (`> 10 cm`) and switches automatically to **1 cm** precision inside the close zone (`<= 10 cm`), independent of network upload timing.
* **ThingSpeak Cloud Telemetry:** Uploads snapshot telemetry (`Field 1: Distance (cm)`, `Field 2: Buzzer Interval (ms)`) via HTTP GET requests.

---

## Hardware Requirements

| Component | Quantity | Notes |
| :--- | :---: | :--- |
| **ESP32 Development Board** | 1 | Any standard 30-pin or 38-pin ESP32 (e.g., ESP32-WROOM-32) |
| **HC-SR04 Ultrasonic Sensor** | 1 | Operates at 5V DC |
| **Buzzer (Active or Passive)** | 1 | 3.3V compatible |
| **Resistors (1 kΩ & 2 kΩ)** | 1 each | Voltage divider to step down 5V `ECHO` signal to 3.3V for ESP32 |
| **Breadboard & Jumper Wires** | — | For prototyping |

---

## Circuit Wiring

> **Important:** The HC-SR04 `ECHO` pin outputs a **5V** signal, while ESP32 GPIOs are **3.3V logic only**. Always use a voltage divider (`1 kΩ` series resistor from `ECHO` to `GPIO 18`, and `2 kΩ` pull-down resistor from `GPIO 18` to `GND`) to protect the microcontroller.

| Component Pin | ESP32 Pin | Connection Details |
| :--- | :--- | :--- |
| **HC-SR04 `VCC`** | `VIN` (5V) | Power supply for ultrasonic transceiver |
| **HC-SR04 `GND`** | `GND` | Common ground |
| **HC-SR04 `TRIG`** | `GPIO 5` | Trigger pulse output from ESP32 |
| **HC-SR04 `ECHO`** | `GPIO 18` | Connect via 5V-to-3.3V voltage divider |
| **Buzzer `+` (Positive)** | `GPIO 19` | Digital/PWM signal output |
| **Buzzer `-` (Negative)** | `GND` | Common ground |

---

## Parking Guidance Zone Logic

| Distance Range | Zone Status | Buzzer Interval | Serial Monitor Print Step |
| :--- | :--- | :--- | :--- |
| **`40.0 cm – 50.0 cm`** | Object Detected (Safe) | `0 ms` (Silent) | Every **5 cm** |
| **`35.0 cm – 40.0 cm`** | Step 1: Very Slow Warning | `800 ms` | Every **5 cm** |
| **`30.0 cm – 35.0 cm`** | Step 2: Slow Warning | `650 ms` | Every **5 cm** |
| **`25.0 cm – 30.0 cm`** | Step 3: Moderate Warning | `500 ms` | Every **5 cm** |
| **`20.0 cm – 25.0 cm`** | Step 4: Medium-Fast Warning | `350 ms` | Every **5 cm** |
| **`15.0 cm – 20.0 cm`** | Step 5: Fast Warning | `220 ms` | Every **5 cm** |
| **`10.0 cm – 15.0 cm`** | Step 6: Very Fast Warning | `100 ms` | Every **5 cm** |
| **`5.0 cm – 10.0 cm`** | Close Zone (High Alert) | `60 ms` (Urgent rapid) | Every **1 cm** |
| **`<= 5.0 cm`** | **Stop Zone** | `1 ms` (Continuous solid tone) | Every **1 cm** |

---

## ThingSpeak Channel Configuration

1. Create a free account and a new channel on ThingSpeak.
2. Enable two fields under **Channel Settings**:
   * **Field 1:** `Distance (cm)`
   * **Field 2:** `Buzzer Interval (ms)`
3. Copy your **Write API Key** from the **API Keys** tab.
4. Update the credentials in the firmware:
   ```cpp
   const char* ssid = "YOUR_WIFI_SSID";
   const char* pass = "YOUR_WIFI_PASSWORD";
   const char* server = "http://api.thingspeak.com/update?api_key=YOUR_WRITE_API_KEY";
   ```

> **Note on Upload Interval:** ThingSpeak's free tier enforces a **15-second** minimum update rate (`uploadInterval = 16000`). If testing against a local server or high-frequency endpoint, you can lower `uploadInterval` (e.g., to `16` ms), while local sensing and buzzer alerts remain instantaneous at all times.

---

## Complete Firmware (`parking_guidance_esp32.ino`)

```cpp
#include <WiFi.h>
#include <HTTPClient.h>

// --- Wi-Fi & ThingSpeak Credentials ---
const char* ssid = "YOUR_WIFI_SSID";
const char* pass = "YOUR_WIFI_PASSWORD";
const char* server = "http://api.thingspeak.com/update?api_key=YOUR_WRITE_API_KEY";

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
```

---

## Setup & Flashing Instructions

1. Open **Arduino IDE** and install the **ESP32** board package via **Boards Manager**.
2. Select your ESP32 board (e.g., *DOIT ESP32 DEVKIT V1*) and the corresponding COM port.
3. Paste the firmware above into a new sketch and replace `YOUR_WIFI_SSID`, `YOUR_WIFI_PASSWORD`, and `YOUR_WRITE_API_KEY`.
4. Click **Upload** and open the **Serial Monitor** at **115200 baud** to view live distance steps and ThingSpeak entry confirmations.
