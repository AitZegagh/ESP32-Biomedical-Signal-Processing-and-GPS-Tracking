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

    if not data:
        print("waiting for data")
        continue
    try:
        samples.append(float(data))
        if len(samples)%100==0:
            print(f"acquired {len(samples)}/2000 samples")


    except ValueError:
        continue

serial_.close();

samples=np.array(samples) 
N=len(samples);

window=np.hanning(N);
windowed_signal=samples*window;

plt.figure(figsize=(12, 6))
t=np.arange(len(samples))/fs  
plt.plot(t, samples)
plt.title("PPG tracing after butterworth")
plt.xlabel("Time (s)")
plt.ylabel("Amplitude")
plt.grid()

plt.figure(figsize=(12, 6))
plt.plot(t, windowed_signal)
plt.title("PPG tracing of signal after butterworth + hann")
plt.xlabel("Time (s)")
plt.ylabel("Amplitude")
plt.grid()





X = np.fft.rfft(windowed_signal)
f = np.fft.rfftfreq(N, 1/fs)

magnitude = np.abs(X) / np.sum(window)
magnitude[1:-1] *= 2

plt.figure(figsize=(12, 6))

plt.plot(f, magnitude)
plt.xlim(0, 5)
plt.xlabel("Frequence en Hz")
plt.ylabel("Magnitude")
plt.title("FFT of filtered finger PPG signal")
plt.grid()
plt.show()