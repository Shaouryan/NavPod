#include <Arduino.h>

void setup() {
    Serial.begin(115200);
    Serial.println("QUNav Booted!");
}

void loop() {
    Serial.println("Running...");
    delay(1000);
}