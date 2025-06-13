#include <Wire.h>
#include <Arduino.h>


// Pin Definition
const int pinA0 = A0;
const int pinA1 = A1;
const int ledPin =  25;


// SETUP
void setup() {
  Serial.begin(115200);
  while (!Serial) delay(1);
  Serial.println("INA219 Test");
  Wire.begin();



 
  pinMode(pinA0, OUTPUT);
  pinMode(pinA1, OUTPUT);
  pinMode(ledPin, OUTPUT);

  analogWriteRange(1000);

  analogWrite(pinA0, 999);
  //digitalWrite(pinA1, HIGH);
}

void loop() {
  Serial.println("Active ReadOut");
  digitalWrite(ledPin, HIGH);
  delay(3000);
  digitalWrite(ledPin, LOW);
  delay(3000);
}
