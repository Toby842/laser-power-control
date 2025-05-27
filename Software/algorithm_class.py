from powermeter_class import PowerMeter

def set_pwmsignal(setpoint: float, tolerance: float, power_meter: PowerMeter) -> float:
    """
    Set the power of the laser to the setpoint with a given tolerance.
    """

    readout = power_meter.get_power()
    diff = setpoint - readout 
    if abs(diff) > tolerance:
        return max(min(int(diff), 1000), -1000)
    else:
        return 0
