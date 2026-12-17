import serial
import numpy as np

import matplotlib
matplotlib.use('QtAgg')
import matplotlib.pyplot as plt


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
t=np.arange(len(samples/fs))
N=len(AC)
x=np.fft.rfft(AC)
f=np.fft.rfftfreq(N,1/fs)
magnitude=np.abs(x)/2
magnitude[-1:1]=magnitude[-1:1]*2 #to take into account the negative side


plt.figure(figsize=(12, 8))



plt.subplot(2,1,1)
plt.plot(t,AC)
plt.title("signal after removing DC")

plt.subplot(2,1,2)
plt.plot(f,magnitude)
plt.xlim(0,10)
plt.title("FFT of the AC signal")


plt.show()