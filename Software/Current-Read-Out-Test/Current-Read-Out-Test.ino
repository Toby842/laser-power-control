#include <Wire.h>
#include <Arduino.h>
#include <INA219_WE.h>
#include <INA219_WE.h>
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/irq.h"

#define I2C_ADDRESS 0x40
#define CALIBRATION_REGISTER 0x05
#define CONFIGURATION_REGISTER 0x00

// INA Setup
INA219_WE ina219 = INA219_WE(I2C_ADDRESS);

// Pin Definition
const int pinA0 = A0;
const int pinA1 = A1;

// Current Measurement
volatile bool new_measurement_ready = false;
float current_shunt_voltage = 0.0;
float current_current = 0.0;
int T = 200; // PWM Frequency in µs. 
float duty_cycle = 0.5f;

enum AlarmState { NORMAL, ALARM };
AlarmState alarmState = NORMAL;
uint32_t alarmStartMs = 0;
const uint32_t alarmDurationMs = 2000;
const float currentThreshold = 60.0f; // mA

volatile uint32_t sampleCount = 0;
volatile double sumVoltage_mV = 0.0;
volatile bool neuerMittelwertFertig = false;
volatile float letzterMittelwert = 0.0;

static uint16_t wrapCount = 0;
void IntHandler() {
  uint slice = pwm_gpio_to_slice_num(pinA1);
  pwm_clear_irq(slice);
  if (++wrapCount >= 125) {
    wrapCount = 0;
    new_measurement_ready = true;
  }
}

// Stoppe Motor
void stopMotor() {
  Serial.println("Stopping the motor right now.");
  uint slice = pwm_gpio_to_slice_num(pinA1);
  uint ch_u = pwm_gpio_to_channel(pinA1);
  pwm_chan ch  = static_cast<pwm_chan>(ch_u);
  // komplett ausschalten
  pwm_set_chan_level(slice, ch, 0);
  // (optional) Kanal explizit disabled lassen
  //pwm_set_chan_level(slice, PWM_CHAN_A, 0);
}

// Starte Motor mit vorherigem Duty
void startMotor() {
  uint slice = pwm_gpio_to_slice_num(pinA1);
  uint ch_u = pwm_gpio_to_channel(pinA1);
  pwm_chan ch  = static_cast<pwm_chan>(ch_u);
  pwm_set_chan_level(slice, PWM_CHAN_B, (uint16_t)(25000.0f * duty_cycle));
}

// SETUP
void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("INA219 Test");
  Wire.begin();

  if (!ina219.init()) {
    Serial.println("Kein INA219 gefunden … bitte Verdrahtung prüfen!");
    while (1);
  } else {
    Serial.println("Config & Calibration wird gesetzt.");
  }

  ina219.setMeasureMode(TRIGGERED);
  ina219.setADCMode(BIT_MODE_11);
  ina219.setBusRange(BRNG_16);

  // PWM-Pin auf PWM-Funktion umschalten
  gpio_set_function(pinA1, GPIO_FUNC_PWM);
  // Slice-Nummer für den Pin ermitteln
  uint slice = pwm_gpio_to_slice_num(pinA1);
  // Taktteiler setzen (1 bedeutet Systemtakt /1 = 125 MHz)
  // Standard-Config laden und anpassen
  pwm_config cfg = pwm_get_default_config();      // hol dir die Default-Einstellungen
  pwm_config_set_clkdiv(&cfg, 1.0f);              // Divider = 1 → 125 MHz
  pwm_config_set_wrap(&cfg, 25000);                 // 12-Bit → ca. 5 kHz PWM

  float duty_cycle_applied = 25000.0f * duty_cycle;

  // Slice initialisieren und starten
  pwm_init(slice, &cfg, true);                    // Primer: Slice starten
  pwm_set_chan_level(slice, PWM_CHAN_B, (uint16_t)duty_cycle_applied);     // DutyCycle

  // Wrap-Interrupt einschalten
  pwm_set_irq_enabled(slice, true);
  irq_set_exclusive_handler(PWM_IRQ_WRAP, IntHandler);
  irq_set_enabled(PWM_IRQ_WRAP, true);
}

void loop() {

  if (new_measurement_ready) {

    new_measurement_ready = false;
    // Delay for accurat measurement. 
    int delay_time_us = (int)(T * duty_cycle / 2.0f - 12);
    delayMicroseconds(delay_time_us);

    ina219.startSingleMeasurement();
    //delay(3);  // ≈3 ms bei 128 Samples      

    float shunt_mV = ina219.getShuntVoltage_mV();
    if (fabs(shunt_mV) >= 319.0f) {
      return;
    }

    sumVoltage_mV += shunt_mV;     
    sampleCount++;

    // 3. Prüfen, ob 100 Einzelmessungen erreicht sind:
    if (sampleCount >= 150) {
      float averageVoltage = sumVoltage_mV / 150.0f;
      // Strom aus Mittelwert berechnen (R_shunt = 0,1 Ω)
      letzterMittelwert = averageVoltage / 0.1f; 
      neuerMittelwertFertig = true;

      // Zähler und Summe zurücksetzen für die nächste Sekunde
      sumVoltage_mV = 0.0;
      sampleCount = 0;
    }
  }

  if (neuerMittelwertFertig) {
    neuerMittelwertFertig = false;
    Serial.print("I [mA]: "); Serial.println(letzterMittelwert);

    switch (alarmState) {
      case NORMAL:
        Serial.println("STATUS: normal");
        if (abs(letzterMittelwert) > currentThreshold || letzterMittelwert < -10) {
          stopMotor();
          alarmStartMs = millis();
          alarmState = ALARM;
          Serial.println(">>> Überstrom! Motor aus für 2s");
        }
        break;

      case ALARM:
        if (millis() - alarmStartMs >= alarmDurationMs) {
          startMotor();
          alarmState = NORMAL;
          Serial.println(">>> Alarm beendet: Motor wieder an");
        }
        break;
    }
  }
}