import serial
import numpy as np

import matplotlib
matplotlib.use('QtAgg')
import matplotlib.pyplot as plt
from scipy import signal

serial_ = serial.Serial('COM3', 115200, timeout=1)
samples = []

while len(samples) < 2000:

    data = serial_.readline().strip()

    if data.isdigit():
        samples.append(int(data))

#remove the dc component from the signal
samples=np.array(samples)
DC=np.mean(samples)
AC=samples-DC

fs=100
t=np.arange(len(samples))/fs
N=len(AC)

x=np.fft.rfft(AC)
f=np.fft.rfftfreq(N,1/fs)
magnitude=np.abs(x)/N
magnitude[1:-1]=magnitude[1:-1]*2 #to take into account the negative side


plt.figure(figsize=(12, 8))



#plt.subplot(2,1,1)
#plt.plot(t,AC)
#plt.title("signal after removing DC")

#plt.subplot(2,1,2)
#plt.plot(f,magnitude)
#plt.xlim(0,10)
#plt.title("FFT of the AC signal")

#designing the butterworth filter to filer the undesired frequencies
f1=0.5
f2=4
order=2
b,a=signal.butter(order,[f1,f2],btype='bandpass',fs=fs,output='ba')
print("Numerator:", b)
print("Denominator:", a)
f, H = signal.freqz(b, a, worN=4096, fs=fs) 
#plt.plot(f,20*np.log10(np.maximum(np.abs(H), 1e-12)))
#plt.xlim(0,10)
#plt.ylim(-40, 5)
#plt.title('Butterworth filer gain')
#plt.show()
filtered_signal = signal.lfilter(b, a, AC)
filtered_signal = filtered_signal[300:] #to remove the large transient at the beginning




N = len(filtered_signal)
t = np.arange(N) / fs
f = np.fft.rfftfreq(N, 1/fs)

window=np.hanning(N)
windowed_signal=filtered_signal*window


plt.subplot(2,1,1)
plt.plot(t,filtered_signal)
plt.title('filtered ppg signal')
plt.xlabel('time(s)')



x_filtered=np.fft.rfft(windowed_signal)

magnitude = np.abs(x_filtered) / np.sum(window)
magnitude[1:-1]*=2



plt.subplot(2,1,2)
plt.plot(f,magnitude)
plt.title('FFT of filtered signal')
plt.xlabel('frequency(Hz)')
plt.show()


## find the frequency with the highest amplitude and calculate the corresponding bpm

mask=(f>=0.5) & (f<=4)
f_band=f[mask]
magnitude_band=magnitude[mask]
index=np.argmax(magnitude_band)
f_bpm=f_band[index]

BPM=f_bpm*60

print("Dominant frequency ",f_bpm," Hz")
print("BPM : ", BPM)













