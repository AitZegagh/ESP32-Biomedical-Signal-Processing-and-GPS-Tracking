import serial
import numpy as np
import matplotlib
matplotlib.use('QtAgg')
import matplotlib.pyplot as plt

serial_=serial.Serial('COM3', 115200, timeout=1)

samples = []
fs = 100

while len(samples)<2000:
    data=serial_.readline().strip()
    samples.append(float(data))
serial_.close();

samples=np.array(samples[300:]) #remove the first 300 samples


t=np.arange(len(samples))/fs  
plt.figure(figsize=(12, 6))
plt.plot(t, samples)
plt.title("Real time Butterworth filtering on ESP32")
plt.xlabel("Time (s)")
plt.ylabel("Amplitude")
plt.grid()



N = len(samples)

window = np.hanning(N)
windowed_signal = samples * window

X = np.fft.rfft(windowed_signal)
f = np.fft.rfftfreq(N, 1/fs)

magnitude = np.abs(X) / np.sum(window)
magnitude[1:-1] *= 2

plt.figure(figsize=(12, 6))

plt.plot(f, magnitude)
plt.xlim(0, 5)
plt.xlabel("Frequency (Hz)")
plt.ylabel("Amplitude")
plt.title("FFT of wrist PPG signal with Green LED")
plt.grid()


plt.show()