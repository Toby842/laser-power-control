// Pin-Defines
const int pinA0 = A0;
const int pinA1 = A1;

void setup() {
  // Pins als Ausgang definieren
  pinMode(pinA0, OUTPUT);
  pinMode(pinA1, OUTPUT);
}

void loop() {
  // A0 HIGH für 1 Sekunde
  digitalWrite(pinA0, HIGH);
  delay(1000);
  // A0 wieder LOW und 0,5 s Pause
  digitalWrite(pinA0, LOW);
  delay(500);

  // A1 HIGH für 1 Sekunde
  digitalWrite(pinA1, HIGH);
  delay(1000);
  // A1 wieder LOW und 0,5 s Pause
  digitalWrite(pinA1, LOW);
  delay(500);
}
