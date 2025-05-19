import serial
import serial.tools.list_ports
import struct
import time

class PID:
    """
    Simple PID controller.
    """
    def __init__(self, kp, ki, kd, setpoint):
        self.kp = kp
        self.ki = ki
        self.kd = kd
        self.setpoint = setpoint
        self.prev_error = 0
        self.integral = 0
        self._last_time = None

    def update(self, measurement):
        """
        Calculate PID output for given measurement. 
        Returns an integer in range [-1000, 1000].
        """
        now = time.time()
        if self._last_time is None:
            dt = 0.0
        else:
            dt = now - self._last_time
        error = self.setpoint - measurement
        # Integral term
        self._integral += error * dt
        # Derivative term
        derivative = (error - self._prev_error) / dt if dt > 0 else 0.0

        # PID Output
        output = (self.kp * error) + (self.ki * self._integral) + (self.kd * derivative)
        output_int = max(min(int(output), 1000), -1000)

        # Save for next iteration
        self._prev_error = error
        self._last_time = now

        return output_int
    

# Find Laser Power Controler
def find_controller(baudrate=115200, timeout = 1):
    """
    Scans all available serial ports, sends an "identify" command,
    and returns an open Serial object when it finds the controller.
    """
    ports = list(serial.tools.list_ports.comports())
    for port in ports:
        try:
            ser = serial.Serial(port.device, baudrate, timeout = timeout)
            time.sleep(2) # Allow MCU to reset
            ser.write(b"identify\n")
            resp = ser.readline().decode()('utf-8', errors = 'ignore').strip()
            if resp == "laser-power-control-module":
                print(f"Found controller or {port.device}")
                return ser
            ser.close()
        except Exception:
            continue
    return None


# Find Power Meter. TODO: needs to be implemented
def find_feedback():
    return None


# Get feedback from Power Meter. TODO: needs to be implemented
def get_feedback():
    """
    Placeholder for feedback measurement (e.g., powermeter reading)
    """
    return 0.0


# send rotational information to MCU
def send_control(ser, value):
    # pack as two bytes little-endian
    low = value & 0xFF
    high = (value >> 8) & 0xFF
    ser.write(bytes([low, high]))


# Motor Stopped - MCU responded
def backoff_and_retry(ser, last_control, backoff_time = 0.1):
    # briefely reverse the motor to relieve overcurrent
    backoff_val = -int(last_control * 0.2) # 20% reversal
    print(f"Backoff: sending {backoff_val}")
    send_control(ser, backoff_val)
    time.sleep(backoff_time)
    print(f"Retry: resending {last_control}")
    send_control(ser, last_control)


def main():
    ser = find_controller()
    if ser is None:
        print("Error: Laser-Power-Controller not found on any serial port.")
        return
    
    # PID parameters (TODO: tune as needed)
    pid = PID(kp = 0.5, ki = 0.1, setpoint = 500.0)
    last_control = 0

    try: 
        while True:
            measurement = get_feedback()
            control = pid.update(measurement)

            send_control(ser, control)
            last_control = control

            # Check for MCU messages
            while ser.in_waiting:
                line = ser.readline().decode('utf-8', errors='ignore').strip()
                if line == "Motor stopped":
                    print("S´Controller reports motor stopped.")
                    # if target reached, do nothing
                    if abs(measurement - pid.setpoint < 1e-3):
                        print("Setpoint achieved; no action needed.")
                    else:
                        backoff_and_retry(ser, last_control)

            time.sleep(0.05) # 20 Hz update rate
    except KeyboardInterrupt:
        print("Stopping and sending 'stop' command to controller.")
        ser.write(b"stop\n")
        ser.close()


if __name__ == "__main__":
    main()
             