#include <Arduino.h>
#include <wire.h>
#define SDA_PIN 4
#define SCL_PIN 5
#define MAX_ADDR 0x57 // l'adresse I2C du MAX30101 définie par le fabricant.

uint8_t ReadRegister(uint8_t reg)
{
  Wire.beginTransmission(MAX_ADDR);
  Wire.write(0xFF); // part id defined by the manufacturer
  Wire.endTransmission(false);
  Wire.requestFrom(MAX_ADDR, 1); // request 1 byte

  return Wire.read();
}

void writeRegister(uint8_t reg, uint8_t value)
{
  Wire.beginTransmission(MAX_ADDR);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

void setup()
{
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN, 100000); // freq
}

void loop()
{

  Wire.begin(4, 5, 100000);
  writeRegister(0x09, 0x02); // Configuring mode 1 which is heart rate mode
  writeRegister(0x0C, 0x32); // configure the red led current (around 10 ma)
  delay(1000);
}
