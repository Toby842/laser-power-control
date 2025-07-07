#include <Adafruit_NeoPixel.h>

// Anzahl der LEDs, Pin für Daten
#define NUMPIXELS 1

int Power = 11;
int Pin = 12;

// NeoPixel-Objekt anlegen: 1 LED, 800 kHz, GRB
Adafruit_NeoPixel pixel(NUMPIXELS, Pin, NEO_GRB + NEO_KHZ800);

void setup() {
  // Serieller Monitor zum Debuggen (optional)
  Serial.begin(115200);
  delay(100);

  // NeoPixel initialisieren
  pixel.begin();
  pinMode(Power, OUTPUT);
  digitalWrite(Power, HIGH);
}

void loop() {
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