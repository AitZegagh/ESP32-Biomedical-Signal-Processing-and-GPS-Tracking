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

uint32_t ReadFifo() // need minimum 18 bits
{
  Wire.beginTransmission(MAX_ADDR);
  Wire.write(0x07); // RED_ADDR de FIFO Data Register
  Wire.endTransmission(false);
  Wire.requestFrom(MAX_ADDR, 3); // Each sample is 3 bytes of data per channel
  if (Wire.available() < 3)
  {
    Serial.println("I2C read error");
    return UINT32_MAX; // adc cant handle more
  }
  uint8_t byte1 = Wire.read();
  uint8_t byte2 = Wire.read();
  uint8_t byte3 = Wire.read();

  // now we recontruct the 18 bits data

  uint32_t Sample = 0;
  Sample |= uint32_t(byte1 << 16);
  Sample |= uint32_t(byte2 << 8);
  Sample |= uint32_t(byte3);
  Sample &= 0x3FFFF; // mask the rest of the unused bits

  return Sample;
}

void setup()
{
  Serial.begin(115200);
  // datasheet page 19
  uint8_t ADCRange = 0b01;
  uint8_t Srate = 0b001;
  uint8_t PulseWidth = 0b11;
  Wire.begin(SDA_PIN, SCL_PIN, 100000); // freq
  // configuring the adc range, sample rate and pw
  uint8_t config = 0;
  config |= ADCRange << 5;
  config |= Srate << 2;
  config |= PulseWidth;
  writeRegister(0x0A, config);
  writeRegister(0x09, 0x02); // Configuring mode 1 which is heart rate mode
  writeRegister(0x0C, 0x32); // configure the red led current (around 10 ma)
                             // clearing fifo pointers
  writeRegister(0x04, 0x00); // w/r ptr
  writeRegister(0x05, 0x00); // overflow ptr
  writeRegister(0x06, 0x00); // read ptr
}

void loop()
{

  uint8_t WritePtr = ReadRegister(0x04);
  uint8_t OverflowPtr = ReadRegister(0x05);
  uint8_t ReadPtr = ReadRegister(0x06);

  if (OverflowPtr > 31 || WritePtr > 31 || ReadPtr > 31)
  {
    Serial.println("Invalid FIFO register read");
    delay(100);
    return;
  }

  if (WritePtr != ReadPtr || OverflowPtr > 0)
  {
    uint32_t sample = ReadFifo();
    if (sample != UINT32_MAX)
    {
      Serial.println(sample, HEX);
    }
  }
  delay(10);

  // uint8_t available = (WritePtr - ReadPtr + 32) % 32;
}
