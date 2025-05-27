#include <Wire.h>
#include <Adafruit_INA219.h>

Adafruit_INA219 ina219(0x40);  // 7-Bit-I2C-Adresse: 0x40 (A1/A0 = 00)

// Register-Adressen:
#define INA219_REG_CONFIG      0x00
#define INA219_REG_CALIBRATION 0x05

// Eigene Write-Funktion für 16-Bit-Register
void writeRegister(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(0x40);
  Wire.write(reg);
  Wire.write(value >> 8);
  Wire.write(value & 0xFF);
  Wire.endTransmission();
}

const int pinA0 = A0;
const int pinA1 = A1;

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(1);
  Serial.println("INA219 Test");

  if (!ina219.begin()) {
    Serial.println("Kein INA219 gefunden … bitte Verdrahtung prüfen!");
    while (1);
  }
  
  // 1) CONFIG schreiben
  //   - BRNG = 32 V  (01)
  //   - PGA  = ±160 mV (Gain ×4) (10)
  //   - BADC = 12-Bit, 16× Average (1001)
  //   - SADC = 12-Bit, 16× Average (1001)
  //   - MODE = Shunt+Bus continuous (111)
  // Binär: 0 | 01 | 10 | 1001 | 1001 | 111  → 0x34CF
  writeRegister(INA219_REG_CONFIG, 0x34CF);

  // 2) CALIBRATION schreiben
  //   - Shunt: 0,5 Ω
  //   - Max Strom: 0,2 A → LSB = 10 µA ⇒ CAL = 0.04096/(LSB * Rshunt) = 8192
  writeRegister(INA219_REG_CALIBRATION, 8192);

  Serial.println("Config & Calibration gesetzt."); 

  pinMode(pinA0, OUTPUT);
  pinMode(pinA1, OUTPUT);

  digitalWrite(pinA0, HIGH);
}

void loop() {
  float shuntV = ina219.getShuntVoltage_mV();    // Shunt-Spannung in mV
  float busV   = ina219.getBusVoltage_V();       // Bus-Spannung in V
  float current= ina219.getCurrent_mA();         // Strom in mA
  float power  = ina219.getPower_mW();           // Leistung in mW

  Serial.print("Shunt Voltage: "); Serial.print(shuntV); Serial.println(" mV");
  Serial.print("Bus Voltage:   "); Serial.print(busV);   Serial.println(" V");
  Serial.print("Current:       "); Serial.print(current);Serial.println(" mA");
  Serial.print("Power:         "); Serial.print(power);  Serial.println(" mW");
  Serial.println("-----------------------------");

  delay(1000);
}