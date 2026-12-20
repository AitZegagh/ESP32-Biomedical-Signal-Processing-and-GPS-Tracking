#include "finger.h"
#include <Arduino.h>
#include <Wire.h>
#include <arduinoFFT.h>
#include <cmath>
#define SDA_PIN 4
#define SCL_PIN 5
#define MAX_ADDR 0x57 // l'adresse I2C du MAX30101 définie par le fabricant.

namespace finger
{
    /********************************************************************
     *FUNCTIONS
     ********************************************************************/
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

    /********************************************************************
     *GLOBAL VARIABLES AND COEFFICIENTS
     ********************************************************************/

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
    // to improve peak selection
    const float fMin = 0.5;
    const float fMax = 4.0;
    const uint16_t kMin = ceil(fMin * N / fs);
    const uint16_t kMax = floor(fMax * N / fs);

    // to avoid abrupt changes in bpm, reject any change over 15 bpm
    float previousBPM = 0.0;
    const float MaxChange = 15.0;

    // lets also smooth it with EMA
    const float smoothingFactor = 0.3; // alpha
    float smoothedBPM = 0.0;

    uint16_t counter = 0; // counter for stablization time

    bool debug = false;

    /********************************************************************
     *SETUP FUNCTIONS
     ********************************************************************/
    void begin()
    {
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

    /********************************************************************
     *READ A SAMPLE
     return true if a valid sample was read
     return false if no valid sample was read or a read error occured
     ********************************************************************/
    bool ReadSample(uint32_t &sample)
    {
        uint8_t WritePtr = ReadRegister(0x04);
        uint8_t OverflowPtr = ReadRegister(0x05);
        uint8_t ReadPtr = ReadRegister(0x06);

        if (OverflowPtr > 31 || WritePtr > 31 || ReadPtr > 31)
        {
            Serial.println("Invalid FIFO register read");
            delay(100);
            return false;
        }

        if (WritePtr != ReadPtr || OverflowPtr > 0)
        {
            sample = ReadFifo(); // read and retrieve a sample
            if (sample != UINT32_MAX)
            {
                return true;
            }
        }

        return false;
    }

    /********************************************************************
     Print measurements in Serial Monitor for python analysis
     ********************************************************************/
    template <typename T>
    void PrintSample(T sample)
    {
        Serial.println(sample);
    }

    bool HasContact()
    {
        return fingerDetected;
    }

    /********************************************************************
     *PROCESS THE SAMPLE
      Processes a raw PPG sample and estimates heart rate using
    * Butterworth filtering, Hann windowing and FFT analysis.
      param : raw adc sample 18 bits

     ********************************************************************/

    void ProcessSample(uint32_t sample)
    {
        //******************* TO PRINT RAW SAMPLE FOR PYTHON ANALYSIS ************************************//
        // PrintSample(sample);
        // return;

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
            previousBPM = 0.0;
            smoothedBPM = 0.0;
            counter = 0;
            Serial.println("Finger removed");
        }

        if (!fingerDetected) // when finger off, exit
        {
            return;
        }

        for (int k = 4; k > 0; k--) // implementing circular buffer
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

        // removing the first 300 measurements
        if (counter < 300)
        {
            counter++;
            return;
        }
        //******************* TO PRINT FILTERED SAMPLE FOR PYTHON ANALYSIS ************************************//
        // PrintSample(ymem[0]);
        // return;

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
            float MaxMagnitude = 0.0;
            uint16_t IndexOfPeak = 0;
            double TotalSignalEnergy = 0.0;
            for (uint16_t i = kMin; i <= kMax; i++)
            {
                TotalSignalEnergy += pow(windowedSignal[i], 2);
                if (windowedSignal[i] > MaxMagnitude)
                {
                    MaxMagnitude = windowedSignal[i];
                    IndexOfPeak = i;
                }
            }

            if (IndexOfPeak == 0 || TotalSignalEnergy <= 0.0)
            {
                return;
            }
            // now we calculature the energy around the peak
            double peakEnergy = 0.0;

            for (uint16_t i = IndexOfPeak - 1; i <= IndexOfPeak + 1; i++)
            {
                if (i >= kMin && i <= kMax)
                {
                    peakEnergy += windowedSignal[i] * windowedSignal[i];
                }
            }
            // calculate signal quality index
            float SQI = peakEnergy / TotalSignalEnergy;
            if (SQI < 0.35)
            {
                Serial.println("Poor signal quality");
                return;
            }

            // implement quadratic interpolation to improve frequency resolution and have a more accurate bpm estimation
            // take the next and previous magnitude of the peak

            float alpha = windowedSignal[IndexOfPeak - 1];
            float beta = windowedSignal[IndexOfPeak];
            float gamma = windowedSignal[IndexOfPeak + 1];

            // calculate the interpolation offset
            float delta = 0.5 * (alpha - gamma) / (alpha - 2.0 * beta + gamma);
            // our estimated peak index becomes indexofPeak+delta

            float freq = (IndexOfPeak + delta) * fs / N;
            if (freq < fMin || freq > fMax)
            {
                Serial.println("Invalid frequency");
                return;
            }
            float bpm = freq * 60.0;

            if (previousBPM > 0.0 && fabs(bpm - previousBPM) > MaxChange)
            {
                return;
            }
            previousBPM = bpm;

            if (smoothedBPM == 0.0)
            {
                smoothedBPM = bpm;
            }
            else
            {
                smoothedBPM = smoothingFactor * bpm + (1.0 - smoothingFactor) * smoothedBPM; // equations aux differences
            }

            Serial.print("Dominant frequency: ");
            Serial.print(freq);
            Serial.println("Hz");

            // Serial.print("BPM: ");
            // Serial.println(bpm);

            Serial.print(" Smoothed BPM: ");
            Serial.println(smoothedBPM);

            Serial.print("SQI: ");
            Serial.println(SQI);
        }
    }
}
