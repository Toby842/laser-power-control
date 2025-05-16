// Code for Laser-Power-Controller -- Microcontroller Side
// Communication protocoll with PC: USB-Interface / Serial Print

#include <Wire.h>
#include <Adafruit_INA219.h>
#include <Ticker.h>

// Current Sensor implementation
Adafruit_INA219 ina219(0x40)
Ticker currentPollTimer;
volatile bool overCurrent = false;
const float CURRENT_LIMIT_mA = 200.0;

// Pin-Defines
// Pins for H-Bridge Inputs
const uint8_t pwmPin0 = A0;
const uint8_t pwmPin1 = A1;

// Interrupt-Function for current > 200mA
void IRAM_ATTR pollCurrent() {
  float current_mA = ina219.getCurrent_mA();
  if (current_mA > CURRENT_LIMIT_mA) {
    overCurrent = true;
  }
}

// Reached desired laser intensity 
void stopMotor() {
  analogWrite(pwmPin0, 0);
  analogWrite(pwmPin1, 0);
  Serial.println("Motor stopped");
}

// Setup
void setup() {
  Serial.begin(115200);
  while (!Serial) delay(1)

  if (!ina219.begin()) {
    Serial.print("No Current Sensor found ... please check connection.");
    while(1);

  // Set sensitivity of current sensor
  ina219.setCalibration_32V_2A()
  }
  // Pins als Ausgang definieren
  pinMode(pwmPin0, OUTPUT);
  pinMode(pwmPin1, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);

  // Timer: check current every 10ms
  currentPollTimer.attach_ms(10, pollCurrent);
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

    // Message 2) Stop Motor
    if (msg.equalsIgnoreCase("stop")) {
      stopMotor();
      return;
    }

    // Message 3) Directional Informations for Motor
    if (msg.length() == 2) {
      uint8_t low = Serial.read();
      uint8_t high = Serial.read();
      uint16_t val = (int16_t)(low | (high << 8));
      // limit to -1000...+1000
      if (val > 1000) val = 1000;
      if (val < -1000) val = -1000;

      // scale to 0...255
      uint8_t duty = (uint8_t)(abs(val) * 255 / 1000);

      if (val >= 0) {
        // forward: A0 = duty, A1 = 0
        analogWrite(pwmPin0, duty);
        analogWrite(pwmPin1, 0);
      } else {
        // backward: A0 = 0, A1 = duty
        analogWrite(pwmPin0, 0);
        analogWrite(pwmPin1, duty);
      }
    }
  }


  // Over current detected:
  if (overCurrent) {
    // Stop motor immediately
    stopMotor();
    overCurrent = false;
  }
}
