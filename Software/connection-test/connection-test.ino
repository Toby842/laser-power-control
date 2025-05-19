// Code for Laser-Power-Controller -- Microcontroller Side
// Communication protocoll with PC: USB-Interface / Serial Print

#include <Wire.h>


// Setup
void setup() {
  Serial.begin(115200);
  while (!Serial) delay(1);
}

// Main Loop
void loop() {
  if (Serial.available()) {
    // Read Message from PC
    String msg = Serial.readStringUntil('\n');
    msg.trim();

    // Message 1) Identify Laser Power Control
    if (msg.equalsIgnoreCase("identify")) {
      Serial.println("laser-power-control-module");
    }
  }
}
