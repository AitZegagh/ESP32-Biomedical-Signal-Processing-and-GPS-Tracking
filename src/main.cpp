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

const uint16_t N = 1024;
const float fs = 100.0;
float samples[N];
uint16_t sampleIndex = 0;
uint16_t sampleNew = 0;
bool bufferFull = false;

float AC[N]; // to remove the DC component from the signal

// implementing butterworth filter using the coefs we calculated in python
const double b[5] = {
    0.010432413371093414,
    0.0,
    -0.02086482674218683,
    0.0,
    0.010432413371093414};

const double a[5] = {
    1.0,
    -3.6763755292492912,
    5.0876482732333885,
    -3.1439450518317096,
    0.7327260303718163};

double filteredSignal[N];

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
    if (sample != UINT32_MAX) // implementing circular buffer
    {
      samples[sampleIndex] = sample;
      sampleIndex++;
      sampleNew++;

      if (sampleIndex == N)
      {
        sampleIndex = 0;
        bufferFull = true;
      }

      if (bufferFull && sampleNew >= 100)
      {
        sampleNew = 0; // calculate the bpm every second, with a sampling frequency of 100, we receive 100 samples every second*
        // to remove the dc component
        double sum = 0;

        for (uint16_t i = 0; i < N; i++)
        {
          sum += samples[i];
        }

        float DC = sum / N;

        for (uint16_t i = 0; i < N; i++)
        {
          uint16_t index = (sampleIndex + i) % N; // taking into account circular buffer
          AC[i] = samples[index] - DC;
        }
        // computing butterworth equation
        for (uint16_t n = 0; n < N; n++)
        {
          filteredSignal[n] = 0.0;

          for (uint8_t k = 0; k <= 4 && k <= n; k++)
          {
            filteredSignal[n] += b[k] * AC[n - k];
          }

          for (uint8_t k = 1; k <= 4 && k <= n; k++)
          {
            filteredSignal[n] -= a[k] * filteredSignal[n - k];
          }
        }

        Serial.print("DC = ");
        Serial.println(DC);

        Serial.print("Filtered sample = ");
        Serial.println(filteredSignal[N - 1]);
      }
    }
  }

  // uint8_t available = (WritePtr - ReadPtr + 32) % 32;
}
