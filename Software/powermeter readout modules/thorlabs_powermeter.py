from datetime import datetime
from ctypes import cdll,c_long, c_ulong, c_uint32,byref,create_string_buffer,c_bool,c_char_p,c_int,c_int16,c_double, sizeof, c_voidp
from .external_drivers.TLPM import TLPM
import time
import functools
import os

def listThorlabsPowerMeters():
  # make sure dll path is added
  os.add_dll_directory(r'C:\Program Files\IVI Foundation\VISA\Win64\Bin')
  try:
    tlPM = TLPM()
  except FileNotFoundError:
    return []
  try:
    deviceCount = c_uint32()
    tlPM.findRsrc(byref(deviceCount))
    resourceName = create_string_buffer(2**16)
    names = []
    for i in range(0, deviceCount.value):
      tlPM.getRsrcName(c_int(i), resourceName)
      names.append(c_char_p(resourceName.raw).value.decode().lower())
    return names
  finally:
    tlPM.close()

@functools.cache
def PowerMeter(*args, **kwargs):
  # make sure dll path is added
  os.add_dll_directory(r'C:\Program Files\IVI Foundation\VISA\Win64\Bin')
  return _PowerMeter(*args, **kwargs)

class _PowerMeter():
  def __init__(self, devName=None):
    try:
      self._tlPM = TLPM()
    except FileNotFoundError as e:
      raise RuntimeError(f'exception raised when trying to connect to TLPM driver: {str(e)}')
    deviceCount = c_uint32()
    self._tlPM.findRsrc(byref(deviceCount))
    resourceName = create_string_buffer(2**16)

    self._resourceName = None
    matches = []
    for i in range(0, deviceCount.value):
      self._tlPM.getRsrcName(c_int(i), resourceName)
      _name = c_char_p(resourceName.raw).value.decode().lower()
      if devName is None or devName.lower() in _name:
        matches.append(_name)
        if self._resourceName is None:
          self._resourceName = resourceName
        else:
          raise RuntimeError(f'found multiple power meters matching the '
                              f'dev name {devName}: {", ".join(matches)}, '
                              f'please be more specific')
    if self._resourceName is None:
      raise RuntimeError(f'no power meter matched the dev name {devName}, '
                         f'is the power meter connected and powered on?')
    try:
      self._tlPM.open(self._resourceName, c_bool(True), c_bool(True))
    except NameError:
      raise RuntimeError(f'failed to open thorlabs power meter {_name}, '
                         f'make sure it is not opened anywhere else')

  def __del__(self):
    self.close()

  def close(self):
    if hasattr(self, '_tlPM'):
      self._tlPM.close()
    
  def getCalibrationDate(self):
    message = create_string_buffer(1024)
    self._tlPM.getCalibrationMsg(message)
    return c_char_p(message.raw).value.decode().strip()

  def getPower(self):
    power =  c_double()
    self._tlPM.measPower(byref(power))
    return float(power.value)
