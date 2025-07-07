// Code for Laser-Power-Controller -- Microcontroller Side
// Communication protocoll with PC: USB-Interface / Serial Print
#include <Arduino.h>
#include <Wire.h>
#include <INA219_WE.h>
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/irq.h"
#include <Adafruit_NeoPixel.h>
#include "pico/multicore.h"

// Pin-Definitions & Addresses
const int pinA0 = A0;
const int pinA1 = A1;
const int Power = 11;
const int Pin = 12;
uint sliceA, sliceB;
pwm_chan chA, chB;
const uint16_t wrap = 25000;  // bleibt dein 12-Bit-Wrap
#define I2C_ADDRESS 0x40

// Current Alarm LED
// Anzahl der LEDs, Pin für Daten
#define NUMPIXELS 1
// NeoPixel-Objekt anlegen: 1 LED, 800 kHz, GRB
Adafruit_NeoPixel pixel(NUMPIXELS, Pin, NEO_GRB + NEO_KHZ800);

// Befehls­codes
constexpr uint8_t CMD_IDENTIFY      = 0x10;
constexpr uint8_t CMD_SET_VALUE     = 0x20;
constexpr uint8_t CMD_CURRENT_ALARM = 0x30;
constexpr uint8_t SYNC_BYTE         = 0xAA;

// Variables for current readout
volatile bool new_measurement_forward = false;
volatile bool new_measurement_reverse = false;
float current_shunt_voltage = 0.0;
float current_current = 0.0;
int T = 200; // PWM Frequency in µs. 
float duty_cycle = 0.5f;

enum AlarmState { NORMAL, ALARM };
AlarmState alarmState = NORMAL;
uint32_t alarmStartMs = 0;
const uint32_t alarmDurationMs = 2000;
const float currentThreshold = 65.0f; // mA
const float currentThreshold_reverse = 45.0f;
volatile bool currentAlarm = false;

volatile uint32_t sampleCount_forward = 0;
volatile uint32_t sampleCount_reverse = 0;
volatile double sumVoltage_mV_forward = 0.0;
volatile double sumVoltage_mV_reverse = 0.0;
volatile bool neuerMittelwertFertig_forward = false;
volatile bool neuerMittelwertFertig_reverse = false;
volatile float letzterMittelwert_forward = 0.0;
volatile float letzterMittelwert_reverse = 0.0;

// INA Setup
INA219_WE ina219 = INA219_WE(I2C_ADDRESS);


// Interrupt handler
static uint16_t wrapCountA = 0;
static uint16_t wrapCountB = 0;
void IntHandler() {
  uint32_t status = pwm_get_irq_status_mask();
  // Slice A?
  if (status & (1u << sliceA)) {
      pwm_clear_irq(sliceA);
      if (++wrapCountA >= 125) {
          wrapCountA = 0;
          new_measurement_forward = true;
      }
  }
  // Slice B?
  if (status & (1u << sliceB)) {
      pwm_clear_irq(sliceB);
      if (++wrapCountB >= 125) {
          wrapCountB = 0;
          new_measurement_reverse = true;
      }
  }
}


// Communication Encryption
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


// PWM Init
void initPWM() {
  // PWM-Mux aktivieren
  gpio_set_function(pinA0, GPIO_FUNC_PWM);
  gpio_set_function(pinA1, GPIO_FUNC_PWM);

  // Slice-Nummern holen
  sliceA = pwm_gpio_to_slice_num(pinA0);
  sliceB = pwm_gpio_to_slice_num(pinA1);

  // Channel holen und in enum konvertieren
  chA = static_cast<pwm_chan>(pwm_gpio_to_channel(pinA0));
  chB = static_cast<pwm_chan>(pwm_gpio_to_channel(pinA1));

  // Grund-Config
  pwm_config cfg = pwm_get_default_config();
  pwm_config_set_clkdiv(&cfg, 1.0f);
  pwm_config_set_wrap(&cfg, wrap);

  // beide starten, Duty zunächst 0
  pwm_init(sliceA, &cfg, true);
  pwm_init(sliceB, &cfg, true);
  pwm_set_chan_level(sliceA, chA, 0);
  pwm_set_chan_level(sliceB, chB, 0);

  irq_set_exclusive_handler(PWM_IRQ_WRAP, IntHandler);
  // IRQ global einschalten
  irq_set_enabled(PWM_IRQ_WRAP, true);

  // Interrupts für die beiden Slices aktivieren
  pwm_set_irq_enabled(sliceA, true);
  pwm_set_irq_enabled(sliceB, true);
}


void initHardware() {
  Serial.begin(115200);
  delay(2000);
  Wire.begin();

  if (!ina219.init()) {
    Serial.println("Kein INA219 gefunden … bitte Verdrahtung prüfen!");
    while (1);
  }

  // Eingangs-Puffer leeren (alles weglesen)
  while (Serial.available()) {
    Serial.read();
  }

  // Initialize PWM
  initPWM();
  // Initialize INA219
  ina219.setMeasureMode(TRIGGERED);
  ina219.setADCMode(BIT_MODE_11);
  ina219.setBusRange(BRNG_32);

  // NeoPixel initialisieren
  pixel.begin();
  pinMode(Power, OUTPUT);
  digitalWrite(Power, HIGH);
}


// Current Alarm loop
void runCore1() {
  while (true) {
    // PWM Interrupts verarbeiten
    if (new_measurement_forward) {
      new_measurement_forward = false;
      // Delay for accurat measurement. 
      int delay_time_us = (int)(T * duty_cycle / 2.0f - 12);
      delayMicroseconds(delay_time_us);

      ina219.startSingleMeasurement();
      //delay(3);  // ≈3 ms bei 128 Samples      

      float shunt_mV = ina219.getShuntVoltage_mV();
      if (fabs(shunt_mV) >= 319.0f) {
        continue;
      }

      sumVoltage_mV_forward += abs(shunt_mV);     
      sampleCount_forward++;

      // 3. Prüfen, ob 150 Einzelmessungen erreicht sind:
      if (sampleCount_forward >= 150) {
        float averageVoltage = sumVoltage_mV_forward / 150.0f;
        // Strom aus Mittelwert berechnen (R_shunt = 0,1 Ω)
        letzterMittelwert_forward = averageVoltage / 0.1f; 
        neuerMittelwertFertig_forward = true;


        // Zähler und Summe zurücksetzen für die nächste Sekunde
        sumVoltage_mV_forward = 0.0;
        sampleCount_forward = 0;
      }
    }

    if (new_measurement_reverse) {
      new_measurement_reverse = false;
      // Delay for accurat measurement. 
      int delay_time_us = (int)(T * duty_cycle / 2.0f - 12);
      delayMicroseconds(delay_time_us);

      ina219.startSingleMeasurement();
      //delay(3);  // ≈3 ms bei 128 Samples      

      float shunt_mV = ina219.getShuntVoltage_mV();
      if (fabs(shunt_mV) >= 319.0f) {
        continue;
      }

      sumVoltage_mV_reverse += abs(shunt_mV);     
      sampleCount_reverse++;

      // 3. Prüfen, ob 150 Einzelmessungen erreicht sind:
      if (sampleCount_reverse >= 150) {
        float averageVoltage = sumVoltage_mV_reverse / 150.0f;
        // Strom aus Mittelwert berechnen (R_shunt = 0,1 Ω)
        letzterMittelwert_reverse = averageVoltage / 0.1f; 
        neuerMittelwertFertig_reverse = true;

        // Zähler und Summe zurücksetzen für die nächste Sekunde
        sumVoltage_mV_reverse = 0.0;
        sampleCount_reverse = 0;
      }
    }

    if (neuerMittelwertFertig_forward || neuerMittelwertFertig_reverse) {
      neuerMittelwertFertig_forward = false;
      neuerMittelwertFertig_reverse = false;
      //Serial.print("I [mA]: "); Serial.println(letzterMittelwert);

      switch (alarmState) {
        case NORMAL:
          //Serial.println("STATUS: normal");
          if (abs(letzterMittelwert_forward) > currentThreshold || abs(letzterMittelwert_reverse) > currentThreshold_reverse) {
            pwm_set_chan_level(sliceA, chA, 0);
            pwm_set_chan_level(sliceB, chB, 0);
            currentAlarm = true;
            // Ein manueller reset ist nötig, um aus dem current Alarm raus zu kommen
            while (true) {
              // Pixel 0 auf rot setzen
              pixel.clear();
              pixel.setPixelColor(0, pixel.Color(255, 0, 0));  
              pixel.show();
              delay(500);

              // Pixel 0 aus
              pixel.clear();
              pixel.setPixelColor(0, pixel.Color(0, 0, 0));  
              pixel.show();
              delay(500);
            }
          }
          break;

        case ALARM:
          if (millis() - alarmStartMs >= alarmDurationMs) {
            alarmState = NORMAL;
          }
          break;
      }
    }
    tight_loop_contents();
  }
}



// Setup
void setup() {
  initHardware();               // init I²C, PWM, NeoPixel …
  // jetzt Core1 starten
  multicore_launch_core1(runCore1);
  // ab hier sind beide Cores aktiv
}



// Main Loop
void loop() {
  if (currentAlarm) {
    return;
  }
  // Mindestens Start+CMD+LEN+CRC = 4 Bytes
  // Ansonsten: Falls Bytes in Serial liegen, alle auslesen. 
  if (Serial.available() < 4) {
    while (Serial.available()) {
      Serial.read();
    }
    return;
  }

  // 1) Sync-Byte suchen
  if (Serial.peek() != SYNC_BYTE) {
    Serial.read();  // wegwerfen
    return;
  }
  Serial.read();  // 0xAA einlesen

  // 2) CMD, LEN, Payload, CRC holen
  uint8_t cmd = Serial.read();
  uint8_t len = Serial.read();
  if (Serial.available() < len + 1) {
    // noch nicht komplett angekommen -> rest auslesen und zurück setzen
    while (Serial.available()) {
      Serial.read();
    }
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

  if (cmd == CMD_SET_VALUE && len == 4) {
    int16_t val = (int16_t)(payload[0] | (payload[1] << 8));
    uint16_t duration = (uint16_t)(payload[2] | (payload[3] << 8));

    val = constrain(val, -1000, 1000);
    uint16_t duty = abs(val);
    // umrechnen in PWM-Counts
    uint32_t duty_count = (uint32_t)duty * wrap / 1000;

    if (val > 0) {
      pwm_set_chan_level(sliceA, chA, duty_count);
      pwm_set_chan_level(sliceB, chB, 0);
    } else if (val < 0) {
      pwm_set_chan_level(sliceA, chA, 0);
      pwm_set_chan_level(sliceB, chB, duty_count);
    } else {
      pwm_set_chan_level(sliceA, chA, 0);
      pwm_set_chan_level(sliceB, chB, 0);
    }

    delay(duration);

    // Motor nach Ablauf stoppen
    pwm_set_chan_level(sliceA, chA, 0);
    pwm_set_chan_level(sliceB, chB, 0);
  }

  else if (cmd == CMD_IDENTIFY && len == 0) {
    // Antwort-Paket: SYNC, CMD_IDENTIFY, LEN=0, CRC
    uint8_t resp[2] = { CMD_IDENTIFY, 0 };
    uint8_t resp_crc = crc8(resp, 2);

    Serial.write(SYNC_BYTE);
    Serial.write(resp, 2);
    Serial.write(resp_crc);
  }

  else if (cmd == CMD_CURRENT_ALARM && len == 0) {
    // Angenommen, du hast zwei float-Messwerte:
    float i_fwd = letzterMittelwert_forward;
    float i_rev = letzterMittelwert_reverse;

    // 1.) Payload als Byte-Array packen (Little-Endian IEEE-754)
    uint8_t payload[8];
    memcpy(payload + 0, &i_fwd, sizeof(float));
    memcpy(payload + 4, &i_rev, sizeof(float));

    // 2.) Header + Length
    uint8_t hdr[2];
    hdr[0] = CMD_CURRENT_ALARM;     // z.B. 0x30
    hdr[1] = sizeof(payload);       // also 8

    // 3.) CRC über hdr und payload berechnen
    //    Wir erstellen einen temporären Buffer, um hdr+payload in einem Rutsch zu crcyen:
    uint8_t tmp[2 + sizeof(payload)];
    memcpy(tmp + 0, hdr,       2);
    memcpy(tmp + 2, payload, sizeof(payload));
    uint8_t crc = crc8(tmp, sizeof(tmp));

    // 4.) Paket senden: SYNC, hdr, payload, crc
    Serial.write(SYNC_BYTE);              // 0xAA
    Serial.write(tmp,     sizeof(tmp));   // CMD, LEN, PAYLOAD
    Serial.write(crc);
  }

  // sonst: unbekannter Befehl - alle bytes auslesen und zurücksetzen
  else {
    while (Serial.available()) {
      Serial.read();
    }
  }
}