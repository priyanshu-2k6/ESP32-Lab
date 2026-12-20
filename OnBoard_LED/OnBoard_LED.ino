#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "secrets.h"

constexpr unsigned long WIFI_TIMEOUT_MS = 20000;

void setup() {
  pinMode(2, OUTPUT);
  Serial.begin(115200);
  delay(1000);

  WiFi.mode(WIFI_STA);
  Serial.printf("Connecting to %s", ssid);
  WiFi.begin(ssid, pass);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_TIMEOUT_MS) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nFailed to connect.");
  }
}

void loop() {
  int randomNum = random(1, 100);
  int ledstatus = 0;
  Serial.print("The number is: ");
  Serial.println(randomNum);
  if (randomNum <= 50) {
    digitalWrite(2, HIGH);
    ledstatus = 1;
    Serial.println("LED On...");
  } else {
    digitalWrite(2, LOW);
    ledstatus = 0;
    Serial.println("LED Off...");
  }

  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;

    String url = String(server) + "&field1=" + String(ledstatus);

    http.begin(client, url);
    int httpRC = http.GET();

    if (httpRC > 0) {
      Serial.print("HTTP Response Code: ");
      Serial.println(httpRC);
    } else {
      Serial.print("Error Code: ");
      Serial.println(httpRC);
    }

    http.end();
  } else {
    Serial.println("Wi-Fi disconnected; skipping ThingSpeak update.");
  }

  delay(16000);
}
