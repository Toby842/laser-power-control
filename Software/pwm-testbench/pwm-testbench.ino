// PWM Testbench
// Pin-Defines
const int pinA0 = A0;
const int pinA1 = A1;

// PWM-Einstellungen
const int pwmMax = 1000;   // Wertebereich: 0-1000
const int pwmValue = 90;   // 9% Duty-Cycle ist Minimum
const int pwmOff   = 0;    // 0% Duty

void setup() {
  // PWM-Pins als Ausgang definieren
  pinMode(pinA0, OUTPUT);
  pinMode(pinA1, OUTPUT);

  analogWriteRange(1000);

  // (Optional) PWM-Frequenz und Auflösung anpassen
  // analogWriteFreq(1000);     // 1 kHz PWM-Frequenz (RP2040 Core)
  // analogWriteRange(255);     // 8-Bit Auflösung
}

void loop() {
  // A0: 50% PWM für 1 Sekunde
  analogWrite(pinA0, pwmValue);
  delay(1000);

  // A0: aus – 0% Duty für 0,5 s
  analogWrite(pinA0, pwmOff);
  delay(500);

  // A1: 50% PWM für 1 Sekunde
  analogWrite(pinA1, pwmValue);
  delay(1000);

  // A1: aus – 0% Duty für 0,5 s
  analogWrite(pinA1, pwmOff);
  delay(500);
}
