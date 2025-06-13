#include <Wire.h>
#include <Arduino.h>
#include <INA219_WE.h>
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/irq.h"

#define I2C_ADDRESS 0x40
#define CALIBRATION_REGISTER 0x05
#define CONFIGURATION_REGISTER 0x00

// INA Setup
INA219_WE ina219 = INA219_WE();
const uint16_t config_value = 0x17FB;
const uint16_t cal_value = 0x68EC;

// Pin Definition
const int pinA0 = A0;
const int pinA1 = A1;

// Current Measurement
volatile bool new_measurement_ready = false;
float current_shunt_voltage = 0.0;
float current_current = 0.0;

volatile uint32_t sampleCount = 0;
volatile double sumVoltage_mV = 0.0;
volatile bool neuerMittelwertFertig = false;
volatile float letzterMittelwert = 0.0;

static uint16_t wrapCount = 0;
void IntHandler() {
  uint slice = pwm_gpio_to_slice_num(pinA0);
  pwm_clear_irq(slice);
  if (++wrapCount >= 125) {
    wrapCount = 0;
    new_measurement_ready = true;
  }
}

// Configuration of INA219
/// schreibt ein 16-Bit-Wort in ein Register
void writeRegister(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(I2C_ADDRESS);
  Wire.write(reg);                     // Pointer auf das gewünschte Register
  Wire.write(value >> 8);              // High-Byte
  Wire.write(value & 0xFF);            // Low-Byte
  Wire.endTransmission();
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
    writeRegister(CONFIGURATION_REGISTER, config_value);
    writeRegister(CALIBRATION_REGISTER, cal_value);
  }


  // PWM-Pin auf PWM-Funktion umschalten
  gpio_set_function(pinA0, GPIO_FUNC_PWM);
  // Slice-Nummer für den Pin ermitteln
  uint slice = pwm_gpio_to_slice_num(pinA0);
  // Taktteiler setzen (1 bedeutet Systemtakt /1 = 125 MHz)
  // Standard-Config laden und anpassen
  pwm_config cfg = pwm_get_default_config();      // hol dir die Default-Einstellungen
  pwm_config_set_clkdiv(&cfg, 1.0f);              // Divider = 1 → 125 MHz
  pwm_config_set_wrap(&cfg, 25000);                 // 12-Bit → ca. 5 kHz PWM

  // Slice initialisieren und starten
  pwm_init(slice, &cfg, true);                    // Primer: Slice starten
  pwm_set_chan_level(slice, PWM_CHAN_A, 10000);     // DutyCycle

  // Wrap-Interrupt einschalten
  pwm_set_irq_enabled(slice, true);
  irq_set_exclusive_handler(PWM_IRQ_WRAP, IntHandler);
  irq_set_enabled(PWM_IRQ_WRAP, true);




 
  //pinMode(pinA0, OUTPUT);
  //pinMode(pinA1, OUTPUT);

  //analogWriteRange(1000);

  //analogWrite(pinA0, 500);
  //digitalWrite(pinA1, HIGH);
}

void loop() {

  if (new_measurement_ready) {

    new_measurement_ready = false;
    ina219.startSingleMeasurement();
    delay(3);  // ≈3 ms bei 128 Samples      

    float shunt_mV = ina219.getShuntVoltage_mV();
    if (fabs(shunt_mV) >= 319.0f) {
      return;
    }

    sumVoltage_mV += shunt_mV;     
    sampleCount++;

    // 3. Prüfen, ob 100 Einzelmessungen erreicht sind:
    if (sampleCount >= 10) {
      float averageVoltage = sumVoltage_mV / 10.0f;
      // Strom aus Mittelwert berechnen (R_shunt = 0,5 Ω)
      letzterMittelwert = averageVoltage / 0.5f; 
      neuerMittelwertFertig = true;

      // Zähler und Summe zurücksetzen für die nächste Sekunde
      sumVoltage_mV = 0.0;
      sampleCount = 0;
    }
  }

  if (neuerMittelwertFertig) {
    Serial.print("Calculated [mA]: ");
    Serial.println(letzterMittelwert);
    Serial.println("=============================");

    neuerMittelwertFertig = false;
  }
}