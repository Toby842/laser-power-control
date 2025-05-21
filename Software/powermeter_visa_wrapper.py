import pyvisa
import time

# Find VISA-address of the power meter
# 1) Force the pure-Python (pyvisa-py) backend so we actually use USBTMC
rm = pyvisa.ResourceManager('@py')           # use the pyvisa-py backend
print(rm.list_resources())                   # last time I checker: 'USB0::4883::32891::250403315::0::INSTR'


# 2) Open with proper terminations & a generous timeout
addr = 'USB0::4883::32891::250403315::0::INSTR'  
inst = rm.open_resource(addr,                  # VISA address
                        read_termination='\n',      # ensure newline termination
                        write_termination='\n',     # ensure newline termination
                        timeout=5000)         # 5 s timeout


# 3) Clear/reset the instrument so it’s in a known state
inst.write('*CLS')     # clear status
inst.write('*RST')     # reset
time.sleep(0.1)        # give it 100 ms to reboot



# 4) Ask for IDN
inst.write('*IDN?')
idn = inst.read()      # use read(), not query()
print('IDN:', idn.strip())



# 5) Now try a power measurement
inst.write('SENS:WAV 1550')          # set wavelength
time.sleep(0.05)                     # short pause
inst.write('MEAS:POW?')
power_w = float(inst.read())
print(f'Power = {power_w:.6f} W')
