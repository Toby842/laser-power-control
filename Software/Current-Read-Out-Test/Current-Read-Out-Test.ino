#include <Wire.h>
#include <Adafruit_INA219.h>

Adafruit_INA219 ina219(0x40);  // 7-Bit-I2C-Adresse: 0x40 (A1/A0 = 00)

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(1);
  Serial.println("INA219 Test");

  if (!ina219.begin()) {
    Serial.println("Kein INA219 gefunden … bitte Verdrahtung prüfen!");
    while (1);
  }
  // Optional: Messbereich/Empfindlichkeit anpassen
  ina219.setCalibration_32V_2A(); 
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