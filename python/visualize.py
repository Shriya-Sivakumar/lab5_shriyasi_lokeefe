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
measured_left = deque([0] * 500, maxlen=500)
measured_right = deque([0] * 500, maxlen=500)
K_D = deque([0] * 500, maxlen=500)

def read_uart():
    while True:
        try:
            t, ml, mr, k_d = ser.readline().decode().strip().split(",")
            target.append(float(t))
            measured_left.append(float(ml))
            measured_right.append(float(mr))
            K_D.append(float(k_d)/100)
        except ValueError:
            pass

threading.Thread(target=read_uart, daemon=True).start()

fig, ax = plt.subplots()
target_line, = ax.plot(list(target), label="target")
measured_line_left, = ax.plot(list(measured_left), label="measured left")
measured_line_right, = ax.plot(list(measured_right), label="measured right")
k_d_text = ax.text(0.02, 0.95, "", transform=ax.transAxes,
                   fontsize=12, va="top",
                   bbox=dict(boxstyle="round", facecolor="white", alpha=0.8))

ax.legend(loc="upper right")

def update(frame):
    target_line.set_ydata(list(target))
    measured_line_left.set_ydata(list(measured_left))
    measured_line_right.set_ydata(list(measured_right))

    k_d_text.set_text(f"K = {K_D[-1]:.2f}")
    ax.relim()
    ax.autoscale_view()
    return target_line, measured_line_left, measured_line_right, k_d_text

ani = FuncAnimation(fig, update, interval=50)
plt.show()