// Code for Laser-Power-Controller -- Microcontroller Side
// Communication protocoll with PC: USB-Interface / Serial Print

#include <Wire.h>


// Pin-Defines
const int pinA0 = A0;
const int pinA1 = A1;


// Setup
void setup() {
  Serial.begin(115200);
  while (!Serial) delay(1);

  pinMode(pinA0, OUTPUT);
  pinMode(pinA1, OUTPUT);

  analogWriteRange(1000);
}

// Main Loop
void loop() {
  // We expect 3Bytes
  if (Serial.available() >= 3) {
    uint8_t header = Serial.read();
    if (header == 0xAA) {
      uint8_t low  = Serial.read();
      uint8_t high = Serial.read();
      int16_t  val = (int16_t)(low | (high << 8));
      // limit -1000...+1000
      val = constrain(val, -1000, 1000);

      // PWM-Calculation
      uint16_t duty = abs(val);  // 0…1000
      if (val >= 0) {
        analogWrite(pinA0, duty);
        analogWrite(pinA1, 0);
      } else {
        analogWrite(pinA0, 0);
        analogWrite(pinA1, duty);
      }
    }
    // If the header is wrong, just continue to read
  }

  // Identify command:
  if (Serial.peek() == '\n' || Serial.peek() == 'i') {
    String msg = Serial.readStringUntil('\n');
    msg.trim();
    if (msg.equalsIgnoreCase("identify")) {
      Serial.println("laser-power-control-module");
    }
  }
}
