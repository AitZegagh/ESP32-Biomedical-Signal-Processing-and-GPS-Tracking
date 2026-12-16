#include <Arduino.h>
#include <Wire.h>
#define SDA_PIN 4
#define SCL_PIN 5
#define MAX_ADDR 0x57 // l'adresse I2C du MAX30101 définie par le fabricant.

uint8_t ReadRegister(uint8_t reg)
{
  Wire.beginTransmission(MAX_ADDR);
  Wire.write(reg); // part id defined by the manufacturer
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
  // datasheet page 19
  uint8_t ADCRange = 0b01;
  uint8_t Srate = 0b001;
  uint8_t PulseWidth = 0b11;
  Wire.begin(SDA_PIN, SCL_PIN, 100000); // freq

  writeRegister(0x0A, ADCRange << 5);
  writeRegister(0x0A, Srate << 2);
  writeRegister(0x0A, PulseWidth);
  writeRegister(0x09, 0x02); // Configuring mode 1 which is heart rate mode
  writeRegister(0x0C, 0x32); // configure the red led current (around 10 ma)
}

void loop()
{
  Serial.print("Mode: 0x");
  Serial.println(ReadRegister(0x09), HEX);

  Serial.print("LED current: 0x");
  Serial.println(ReadRegister(0x0C), HEX);

  Serial.print("ADC configuration: 0x");
  Serial.println(ReadRegister(0x0A), HEX);

  delay(1000);
}
