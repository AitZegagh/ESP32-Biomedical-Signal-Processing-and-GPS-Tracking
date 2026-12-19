#include <Arduino.h>
#include <Wire.h>
#include <arduinoFFT.h>
#define SDA_PIN 4
#define SCL_PIN 5
#define MAX_ADDR 0x57 // l'adresse I2C du MAX30101 définie par le fabricant.

uint8_t ReadRegister(uint8_t reg)
{
  Wire.beginTransmission(MAX_ADDR);
  Wire.write(reg); // which register to read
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
  Wire.write(0x07); // FIFO Data Register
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
float samples[N]; // declaring the circular buffer
uint16_t sampleIndex = 0;
uint16_t sampleNew = 0;
bool bufferFull = false;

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

double xmem[5] = {0}; // for storing the raw measurement received from MAX30101
double ymem[5] = {0}; // for storing the filtered measurement calculed by the esp32

float hannWindow[N];     // implementing hann window
float windowedSignal[N]; // final filtered ppg signal

// now to implement the FFT

float vImag[N] = {0}; // initialize the img part of the fft
ArduinoFFT<float> FFT(windowedSignal, vImag, N, fs);

const uint32_t fingerOnlimit = 50000;
const uint32_t fingerOfflimit = 30000;
bool fingerDetected = false;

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
  writeRegister(0x0C, 0x32); // configure the red led current (around 10 mA)
                             // clearing fifo pointers
  writeRegister(0x04, 0x00); // w/r ptr
  writeRegister(0x05, 0x00); // overflow ptr
  writeRegister(0x06, 0x00); // read ptr

  // calculate hann window coefficients
  for (uint16_t n = 0; n < N; n++)
  {
    hannWindow[n] = 0.5 * (1.0 - cos(2.0 * PI * n / (N - 1)));
  }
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
    uint32_t sample = ReadFifo(); // read and retrieve a sample
    if (sample != UINT32_MAX)     // implementing circular buffer
    {
      if (!fingerDetected && sample > fingerOnlimit) // finger previously off and sample value  > 50000 -> finger detected
      {
        fingerDetected = true;
        Serial.println("Finger detected");
        for (uint8_t k = 0; k < 5; k++)
        {
          // reinitialize the memory buffers
          // reinitialize with sample to avoid a large peak at the beginning
          xmem[k] = sample;
          ymem[k] = 0.0;
        }
      }

      else if (fingerDetected && sample < fingerOfflimit) // finger previously on and sample <30000 -> finger removed
      {
        fingerDetected = false;
        // to not retain the values when finger is off
        sampleIndex = 0;
        sampleNew = 0;
        bufferFull = false;
        Serial.println("Finger removed");
      }

      if (!fingerDetected) // when finger off, exit
      {
        return;
      }

      for (int k = 4; k > 0; k--)
      {
        xmem[k] = xmem[k - 1]; // discord the first measurement and shift one space to the right clearing up space
        // space for the next measurement at position 0
        ymem[k] = ymem[k - 1]; // same idea
      }

      xmem[0] = sample; // adding the new measurement
      ymem[0] = 0.0;    // intializing it to 0 to calculate a new output

      // the difference equation of an IIR filter
      for (uint8_t k = 0; k <= 4; k++)
      {
        ymem[0] += b[k] * xmem[k];
      }

      for (uint8_t k = 1; k <= 4; k++)
      {
        ymem[0] -= a[k] * ymem[k];
      }

      samples[sampleIndex] = ymem[0]; // latest filtered measurement is stored in the circular buffer
      // Serial.println(ymem[0]);
      sampleIndex++;
      sampleNew++; // increase the number of new measurements received

      if (sampleIndex == N)
      {
        sampleIndex = 0;
        bufferFull = true;
      }

      if (bufferFull && sampleNew >= 100) // if buffer is full and we've acquired at least 100 new measurements
      {
        sampleNew = 0;

        for (uint16_t i = 0; i < N; i++) // loop to apply hann window
        {
          uint16_t index = (sampleIndex + i) % N;             // modulo N to restore chronological sample order
          windowedSignal[i] = samples[index] * hannWindow[i]; // applying hann window
          vImag[i] = 0.0;
        }

        FFT.compute(FFTDirection::Forward); // configure the FFT to go from time domain to frequency domain
        FFT.complexToMagnitude();
        float freq = FFT.majorPeak(); // dominant frequency
        float bpm = freq * 60.0;
        Serial.print("Dominant frequency: ");
        Serial.print(freq);
        Serial.println("Hz");

        Serial.print("BPM: ");
        Serial.println(bpm);
      }
    }
  }

  // uint8_t available = (WritePtr - ReadPtr + 32) % 32;
}
