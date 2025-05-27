// Code for Laser-Power-Controller -- Microcontroller Side
// Communication protocoll with PC: USB-Interface / Serial Print

#include <Wire.h>

// Pin-Defines
const int pinA0 = A0;
const int pinA1 = A1;

// Befehls­codes
constexpr uint8_t CMD_IDENTIFY  = 0x10;
constexpr uint8_t CMD_SET_VALUE = 0x20;
constexpr uint8_t CMD_READ_CURRENT = 0x30;
constexpr uint8_t SYNC_BYTE     = 0xAA;


uint8_t crc8(const uint8_t *data, size_t len) {
  uint8_t crc = 0x00;
  while (len--) {
    crc ^= *data++;
    for (uint8_t i = 0; i < 8; i++) {
      if (crc & 0x80) {
        crc = (crc << 1) ^ 0x07;
      } else {
        crc <<= 1;
      }
    }
  }
  return crc;
}


// Setup
void setup() {

  Serial.begin(115200);
  while (!Serial) delay(1);

  // Eingangs-Puffer leeren (alles weglesen)
  while (Serial.available()) {
    Serial.read();
  }

  pinMode(pinA0, OUTPUT);
  pinMode(pinA1, OUTPUT);

  analogWriteRange(1000);

}

// Main Loop
void loop() {


  // Mindestens Start+CMD+LEN+CRC = 4 Bytes
  if (Serial.available() < 4) return;

  // 1) Sync-Byte suchen
  if (Serial.peek() != 0xAA) {
    Serial.read();  // wegwerfen
    return;
  }
  Serial.read();  // 0xAA einlesen

  // 2) CMD, LEN, Payload, CRC holen
  uint8_t cmd = Serial.read();
  uint8_t len = Serial.read();
  if (Serial.available() < len + 1) {
    // noch nicht komplett angekommen -> zurückspulen?
    return;
  }

  // 3) Payload einlesen
  uint8_t payload[255];
  for (uint8_t i = 0; i < len; i++) {
    payload[i] = Serial.read();
  }

  // 4) CRC prüfen
  // Baue temporäres Array: CMD, LEN, PAYLOAD...
  uint8_t buf[2 + 255];
  buf[0] = cmd;
  buf[1] = len;
  memcpy(buf + 2, payload, len);
  uint8_t computed_crc = crc8(buf, 2 + len);

  uint8_t recv_crc = Serial.read();
  if (recv_crc != computed_crc) {
    // CRC-Fehler, Paket verwerfen
    return;
  }

  // 5) Befehl ausführen
  if (cmd == CMD_SET_VALUE && len == 2) {
    int16_t val = (int16_t)(payload[0] | (payload[1] << 8));
    val = constrain(val, -1000, 1000);
    uint16_t duty = abs(val);
    if (val >= 0) {
      analogWrite(pinA0, duty);
      analogWrite(pinA1, 0);
    } else {
      analogWrite(pinA0, 0);
      analogWrite(pinA1, duty);
    }
  }
  else if (cmd == CMD_IDENTIFY && len == 0) {
    // Antwort-Paket: SYNC, CMD_IDENTIFY, LEN=0, CRC
    uint8_t resp[2] = { CMD_IDENTIFY, 0 };
    uint8_t resp_crc = crc8(resp, 2);

    Serial.write(SYNC_BYTE);
    Serial.write(resp, 2);
    Serial.write(resp_crc);
  }
  // sonst: unbekannter Befehl → ignorieren



  // We expect 3Bytes
/*
  if (Serial.available() >= 1) {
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
    if (header == 0xFF) {
      Serial.println("laser-power-control-module");
    }
    // If the header is wrong, just continue to read
  }


  // Identify command:
  if (Serial.peek() == '\n' || Serial.peek() == 'n') {
    String msg = Serial.readStringUntil('\n');
    msg.trim();
    if (msg.equalsIgnoreCase("identify")) {
      Serial.println("laser-power-control-module");
    }
  }
*/
}
