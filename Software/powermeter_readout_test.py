import ctypes
import time

# Lade die Thorlabs Power Meter DLL
# Unter Windows könnte das z.B. heißen: Thorlabs.PowerMeter.dll
pm = ctypes.WinDLL('Thorlabs.PowerMeter.dll')

# Initialisierung (je nach API anders benannt)
handle = ctypes.c_int()
pm.OpenUnit(ctypes.byref(handle), ctypes.c_char_p(b'PM16-122'))

def get_feedback():
    """Ruft einen Einzelwert vom PM16-122 ab."""
    power = ctypes.c_double()
    pm.GetPowerMeasurement(handle, ctypes.byref(power))
    return power.value

# Beispielaufruf
while True:
    p = get_feedback()
    print(f'Leistung: {p:.3f} W')
    time.sleep(0.1)
