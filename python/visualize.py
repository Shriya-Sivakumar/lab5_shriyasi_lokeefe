#!/usr/bin/env python3

# import time
# import serial
# import threading

# import matplotlib.pyplot as plt
# from matplotlib.animation import FuncAnimation

# MAX_LIST_LEN = 500

# SERIAL_PORT = "/dev/cu.usbmodem1103"
# BAUD = 115200


# def main():

#     # TODO: Open your serial port

#     # TODO: Read from serial

#     # TODO: Generate plots via matplotlib

#     return


# if __name__ == "__main__":
#     main()

import threading
from collections import deque
import serial
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation

ser = serial.Serial("/dev/ttyACM0", 115200)
target = deque([0] * 500, maxlen=500)
measured = deque([0] * 500, maxlen=500)
K_D = deque([0] * 500, maxlen=500)

def read_uart():
    while True:
        try:
            t, m, k_d = ser.readline().decode().strip().split(",")
            target.append(float(t))
            measured.append(float(m))
            K_D.append(float(k_d))
        except ValueError:
            pass

threading.Thread(target=read_uart, daemon=True).start()

fig, ax = plt.subplots()
target_line, = ax.plot(list(target), label="target")
measured_line, = ax.plot(list(measured), label="measured")
k_d_line, = ax.plot(list(K_D), label="K_D");

ax.legend()

def update(frame):
    target_line.set_ydata(list(target))
    measured_line.set_ydata(list(measured))
    k_d_line.set_ydata(list(K_D))
    ax.relim()
    ax.autoscale_view()
    return target_line, measured_line

ani = FuncAnimation(fig, update, interval=50)
plt.show()