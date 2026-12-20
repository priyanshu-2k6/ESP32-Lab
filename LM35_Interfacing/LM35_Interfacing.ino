#include <HTTPClient.h>
#include <WiFi.h>
#include "secrets.h"

const int ledpin = 25;
const int lm35_pin = 34;

const float threshold = 33.0;

int ledstatus = 0;

void setup() {
  pinMode(ledpin,OUTPUT);
  Serial.begin(115200);
  digitalWrite(ledpin,HIGH);
  delay(5000);

  WiFi.mode(WIFI_STA);
  Serial.printf("Connecting to %s", ssid);
  WiFi.begin(ssid, pass);

  while (WiFi.status() != WL_CONNECTED) {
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
  long sum = 0;

  for(int i=0;i<10;i++){
    sum+=analogReadMilliVolts(lm35_pin);
    delay(10);
  }

  float mv = sum/10.0;
  float tempc = mv/10.0;
  float tempf = tempc * (9.0/5.0) + 32;

  Serial.printf("Temp: %.3f °C | %.3f °F\n", tempc, tempf);

  if(tempc > threshold && ledstatus == 0){
    digitalWrite(ledpin,LOW);
    ledstatus = 1;
  }
  else if(tempc < threshold && ledstatus == 1){
    digitalWrite(ledpin,HIGH);
    ledstatus = 0;
  }

  if(ledstatus == 1)
    Serial.println("LED On...");
  else
    Serial.println("LED Off...");


  // Send data to thingspeak:

  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    String url = String(server) + "&field1=" + String(tempc, 3) + "&field2=" + String(tempf,3) + "&field3=" + String(ledstatus);

    http.begin(url);
    int httpCode = http.GET();

    if (httpCode > 0) {
      Serial.printf("Sent! Entry ID: %s\n", http.getString().c_str());
    } else {
      Serial.printf("Error sending data: %s\n", http.errorToString(httpCode).c_str());
    }
    http.end();
  }

  delay(16000);
}
