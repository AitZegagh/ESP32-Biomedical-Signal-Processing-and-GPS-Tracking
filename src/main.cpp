#include <Arduino.h>
#include <Wire.h>
#include "ppg.h"
#include "gps.h"

#define SDA_PIN 4
#define SCL_PIN 5

void setup()
{
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN, 100000);

  // initPPG();
  initGPS();
}

void loop()
{
  // updatePPG();
  updateGPS();
}