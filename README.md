# ESP32 Biomedical Signal Processing and GPS Tracking

The goal of this project was to develop a wearable device capable of estimating heart rate in real time using a photoplethysmography (PPG) sensor while also acquiring
GPS coordinates through a GPS module. I initially designed this project for my grandmother, who loves going on walks. As she gets older, I wanted to find a way for her 
to enjoy her independence while giving our family some peace of mind.

The idea is to develop a wearable device that allows family members to remotely monitor her heart rate and location, enabling them to call for help if needed.

The project focuses on low level embedded programming, digital signal
processing and sensor integration using an ESP32-C3.

## Hardware

- ESP32-C3-DevKitM-1
- MAX30101 optical heart rate sensor
- Adafruit PA1010D GPS module

Both sensors communicate with the ESP32 through a shared I2C bus.

- MAX30101 I2C address : 0x57 

- PA1010D I2C address : 0x10 

## 1. PPG Signal Acquisition

I configured the MAX30101 by writing to its registers directly, which meant handling the FIFO myself and rebuilding the 18-bit ADC samples from the raw bytes.

### Sensor configuration

| Parameter | Value |
|-----------|-------|
| Sampling frequency | 100 Hz |
| ADC resolution | 18 bits |
| ADC range | 4096 nA |
| LED current | 10 mA |
| Pulse width | 411 µs |
| Active LED | Red |

The samples are sent over serial and I analyzed them in Python with NumPy, SciPy and Matplotlib.

<table>
  <tr>
    <th>Raw PPG signal</th>
    <th>PPG signal after DC removal</th>
  </tr>
  <tr>
    <td><img src="docs/unfiltered_raw_signal_2ksamples.png" width="400" alt="Raw PPG signal"></td>
    <td><img src="docs/ppg_without_DC.png" width="400" alt="PPG without DC"></td>
  </tr>
</table>

### Frequency domain

<p align="center">
  <img src="docs/FFT_PPG.png" width="550" alt="FFT of PPG signal">
</p>


## 2. Digital filtering

The raw signal has a lot of high frequency noise. To fix this and to remove the DC component, I implemented a 2nd order Butterworth bandpass filter (band-pass multiplies the order by 2, so 4th order filter) in Python using SciPy.
After finding the right coefficients, I implemented the filter directly in the ESP32 using the difference equation.

$$
y[n] = \sum_{k=0}^{4} b_k x[n-k] - \sum_{k=1}^{4} a_k y[n-k]
$$

Where:

- x[n] is the raw PPG sample.
- y[n] is the filtered PPG sample.
- b<sub>k</sub> are the feedforward coefficients.
- a<sub>k</sub> are the feedback coefficients.

Everything runs in real time on the ESP32, one sample at a time. Each sample read from the FIFO first goes through finger detection,
which uses hysteresis thresholds: one threshold to detect the finger and a different one to release it, 
so the detection doesn't flicker when the signal sits near a single value. While a finger is detected, 
each sample is filtered with the Butterworth IIR and stored in 
a circular buffer holding the last 1024 samples (10.24 s at 100 Hz). Once per second, the buffer is windowed and sent to the FFT.

<table>
  <tr>
    <th>Butterworth filter</th>
    <th>BW Filtered PPG signal</th>
  </tr>
  <tr>
    <td><img src="docs/butterworth_filter.png" width="400" alt="Butterworth filter"></td>
    <td><img src="docs/filtered_ppg_signal.png" width="400" alt="Filtered signal"></td>
  </tr>
</table>


### then I added Hann window to avoid spectral leakage

The Hann window coefficients are calculated using:

$$
w[n] = 0.5 \times \left(1 - \cos\left(\frac{2\pi n}{N - 1}\right)\right)
$$

The windowed signal is obtained through multiplication:

$$
x_w[n] = y[n] \times w[n]
$$


<p align="center">
  <img src="docs/filtered_signal_butterworth+hanning.png" width="600" alt="Windowed signal">
</p>


And now we have a good PPG reading and we could get started with BPM estimation

## 3. Heart Rate Estimation

The heart rate is taken from the strongest peak of the FFT between 0.5 Hz and 4 Hz, which corresponds to 30 to 240 BPM.

### Quadratic Interpolation

While researching ways to improve dominant frequency estimation, 
I came across a discussion on a programming forum suggesting quadratic interpolation which is apparently commonly used in musical pitch detection.
I decided to apply it around the dominant spectral peak to estimate its position between consecutive FFT bins and improve the accuracy of heart rate estimation.

Let:
- α = |X[k−1]|
- β = |X[k]|
- γ = |X[k+1]|

The estimated peak offset is given by:

$$
\delta = \frac{1}{2} \times \frac{\alpha - \gamma}{\alpha - 2\beta + \gamma}
$$

The estimated dominant frequency becomes:

$$
f_{peak} = (k + \delta) \times \frac{F_s}{N}
$$

Finally, the heart rate is calculated as:

$$
BPM = 60 \times f_{peak}
$$


### Signal Quality Index (SQI)

Even after all this, I was still experiencing inconsistencies with BPM readings, to try to locate the issue,
I implemented an SQI that would calculate the concentration of energy around the dominant frequency.

$$
SQI = \frac{E_{peak}}{E_{total}}
$$

Measurements with an SQI below 0.35 are rejected. This limit was selected experimentally.


This proved to be a bit futile because I was still having abrupt changes in BPM going from 70 to 35.

### Exponential Moving Average (EMA)

After doing some research, I decided to implement an EMA which I had already worked with in VHDL.

$$
BPM_{smoothed}[n] = \alpha \times BPM[n] + (1 - \alpha) \times BPM_{smoothed}[n-1]
$$


This was very useful to reduce fluctuations.


### Processing parameters

| Parameter | Value |
|-----------|-------|
| FFT size | 1024 samples |
| Measurement window | 10.24 s |
| Update interval | 1 s |
| Stabilization time | 3 s |
| SQI threshold | 0.35 |
| EMA smoothing factor | 0.3 |
| Max accepted BPM variation | 15 BPM |


## 4. Verifying the results

I then downloaded the SparkFun library which is the sensor's library to verify my own processing and estimation.

And the results are promising. I still need to conduct a test using an independent reference.


<p align="center">
  <img src="docs/bpm_validation.png" width="350" alt="BPM comparison">
</p>


## 5. GPS integration

The PA1010D runs on the Adafruit GPS library. The firmware keeps reading and parsing NMEA sentences
while the PPG acquisition and BPM estimation carry on at the same time.
I couldn't get accurate readings from the GPS due to a stormy day and not being able to go outdoors during the testing.
Further testing is required.

<p align="center">
  <img src="docs/BPM_verif+GPS.png" width="350" alt="GPS and BPM">
</p>


Both modules run at the same time.



## 6. Up next

I am still working on this project and now writing the firmware using the green led to use my wrist for measurement instead of my fingers.

Verify GPS reading outdoors.

Send the heart rate and GPS position to a phone over BLE, then have a phone app forward alerts to family members through ntfy (a push notification service), so they get notified remotely.

Implement a battery power system and finally a custom PCB


## 7. References and Resources

### Hardware documentation and datasheets

- [ESP32-C3-DevKitM-1 User Guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c3/esp32-c3-devkitm-1/user_guide.html)
- [MAX30101 Datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX30101.pdf)
- [PA1010D GPS Datasheet](https://cdn-learn.adafruit.com/assets/assets/000/084/295/original/CD_PA1010D_Datasheet_v.03.pdf)
- [Adafruit Mini GPS PA1010D Documentation](https://learn.adafruit.com/adafruit-mini-gps-pa1010d-module)

### Embedded libraries

| Library | Usage |
|---------|-------|
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) | ESP32 framework, I2C and serial communication |
| [ArduinoFFT](https://github.com/kosme/arduinoFFT) | Fast Fourier Transform |
| [SparkFun MAX3010x](https://github.com/sparkfun/SparkFun_MAX3010x_Sensor_Library) | Heartbeat detection for comparison with my own algorithm |
| [Adafruit GPS](https://github.com/adafruit/Adafruit_GPS) | GPS communication and NMEA parsing |







