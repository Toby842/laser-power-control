// Pin-Defines
const int pinA0 = A0;
const int pinA1 = A1;

void setup() {
  // Pins als Ausgang definieren
  pinMode(pinA0, OUTPUT);
  pinMode(pinA1, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
  // A0 HIGH für 1 Sekunde
  digitalWrite(pinA0, HIGH);
  digitalWrite(LED_BUILTIN, HIGH);
  delay(1500);
  // A0 wieder LOW und 0,5 s Pause
  digitalWrite(pinA0, LOW);
  digitalWrite(LED_BUILTIN, LOW);
  delay(2000);

  // A1 HIGH für 1 Sekunde
  digitalWrite(pinA1, HIGH);
  digitalWrite(LED_BUILTIN, HIGH);
  delay(1500);
  // A1 wieder LOW und 0,5 s Pause
  digitalWrite(pinA1, LOW);
  digitalWrite(LED_BUILTIN, LOW);
  delay(2000);
}
