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