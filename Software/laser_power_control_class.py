import serial
import serial.tools.list_ports
import time
import struct
from powermeter_class import PowerMeter
from pid_class import PID

class LaserPowerController: 
    """
    Class to set and control the intensity of a laser using a power meter and a Motor.
    """
    SYNC_BYTE         = 0xAA
    CMD_IDENTIFY      = 0x10
    CMD_SET_VALUE     = 0x20
    CMD_CURRENT_ALARM = 0x30 

    def __init__(self):
        self.pmc = PowerMeter()
        self.ser_controller = None
        self.ser_powermeter = None

    """
    Needed functions for operation. Includes: crc8 Checksum, build_packet, read_packet
    """

    """
    CRC8 Checksum implementation according to the polynomial x^8 + x^5 + x^4 + 1
    """
    def crc8(self, data: bytes) -> int:
        crc = 0x00
        for b in data:
            crc ^= b
            for _ in range(8):
                if crc & 0x80:
                    crc = ((crc << 1) & 0xFF) ^0x07
                else:
                    crc = (crc << 1) & 0xFF
        return crc
    
    """
    Build a packet with a command and optional payload.
    """
    def build_packet(self, cmd: int, payload: bytes = b'') -> bytes:
        hdr = bytes([cmd, len(payload)])
        crc = self.crc8(hdr + payload)
        return bytes([self.SYNC_BYTE]) + hdr + payload + bytes([crc])
    
    """
    Reads a complete packet from the serial port.
    """
    def read_packet(self, ser: serial.Serial, timeout: float):
        """
        Liest ein komplettes Paket und gibt (cmd, payload) zurück
        oder None bei Timeout/CRC-Fehler.
        """
        ser.timeout = timeout
        # Sync-Byte suchen
        while True:
            b = ser.read(1)
            if not b:
                return None
            if b[0] == self.SYNC_BYTE:
                break

        # CMD und LEN
        hdr = ser.read(2)
        if len(hdr) < 2:
            return None
        cmd, length = hdr

        # Payload
        payload = ser.read(length)
        if len(payload) < length:
            return None

        # CRC
        recv_crc = ser.read(1)
        if len(recv_crc) < 1:
            return None

        # Prüfe CRC
        if recv_crc[0] != self.crc8(hdr + payload):
            return None

        return cmd, payload
    
    ########################################################################
    # Functions accessible to the user
    ########################################################################

    """
    Scans all available serial ports, sends an "identify" command,
    and returns an open Serial object when it finds the controller.
    """
    def search_controller(self, baudrate=115200, timeout = 1):
        """
        Scans all available serial ports, sends an "identify" command,
        and returns an open Serial object when it finds the controller.
        """
        # Only look at ports that include the name "usbmodem" - this increases searching speed
        all_ports = list(serial.tools.list_ports.comports())
        time.sleep(2) # Allow MCU to reset
        ports = [
            p for p in all_ports
            if "usbmodem" in p.device.lower()
            or "usbmodem" in p.description.lower()
        ]
        for port in ports:
            try:
                ser = serial.Serial(port.device, baudrate, timeout = timeout)
                time.sleep(1)
                ser.reset_input_buffer()
                ser.reset_output_buffer()
                #ser.write(b"identify\n")
                pkt = self.build_packet(self.CMD_IDENTIFY)
                ser.write(pkt)

                resp = self.read_packet(ser, timeout=1.0)
                
                if resp and resp[0] == self.CMD_IDENTIFY:
                    print(f"Controller found at {port.device}")
                    return ser
                ser.close()
            except Exception:
                print(f"Connection Error with {port.device}")
                continue
                pass
        raise Exception("Device not found error: No Controller found")    





    """
    Scans all available serial ports
    and returns an open Serial object when it finds the powermeter.
    """
    def search_powermeter(self):
        name_of_powermeter = 'PM16-122'
        addr = self.pmc.find_powermeter(name_of_powermeter)
        if addr is None:
            raise Exception("Device not found error: No powermeter was found.")
        else:
            print(f"Power meter found at port {addr}")
            return addr
        




    """
    Readout the power meter
    """
    def readout_powermeter(self, ser_powermeter):
        if (ser_powermeter == None):
            raise Exception("Connection Error: Power meter is not connected.")
        self.pmc.connect(ser_powermeter)
        power = self.pmc.get_power(wavelength_nm=1550)
        print(f"Gemessene Leistung: {power:.10f} W")
        self.pmc.close()
        




    """
    Send a command to the MCU to rotate the motor to a specific value.
    The value is clamped to the range -1000 to 1000.
    """
    def send_control(self, ser_controller, value, pulse_duration_ms: int):
        value = max(min(int(value), 1000), -1000)
        low  = value & 0xFF
        high = (value >> 8) & 0xFF
        #payload = bytes([low, high])
        pulse_duration_ms = int(pulse_duration_ms)
        payload = value.to_bytes(2, byteorder="little", signed = True) + pulse_duration_ms.to_bytes(2, byteorder="little", signed = True)
        packet = self.build_packet(self.CMD_SET_VALUE, payload)
        #print(f"[Python] Sende:", [hex(b) for b in packet])
        ser_controller.write(packet)






    """
    In case the sensed current going through the motor is too high, 
    the algorithm should back off and retry. This should prevent the screw
    from getting stuck and the motor from overheating.
    """
    def backoff_and_retry(self, ser, last_control, backoff_time = 0.1):
        # briefely reverse the motor to relieve overcurrent
        backoff_val = -int(last_control * 0.2) # 20% reversal
        self.send_control(ser, backoff_val)
        time.sleep(backoff_time)
        print(f"Retry: resending {last_control}")
        self.send_control(ser, last_control)






    def reach_power_setpoint(
        self, ser, ser_power, setpoint_watt, tolerance_percentage, wavelength_nm=1550,
        max_steps=1000, pulse_duty=500, min_pulse_time=0.01, max_pulse_time=0.25, max_error=None
    ):
        """
        Dreht den Motor in Pulsen mit festem Duty Cycle, wobei die Pulsdauer dynamisch an den Fehler angepasst wird.
        Zuerst wird automatisch die Richtung bestimmt, danach wird bei jedem Schritt geprüft, ob ggf. zurückgedreht werden muss.
        Wenn der Abstand zum Setpoint größer wird, wird die Richtung gewechselt.
        """
        # Tolerance: 
        tolerance = setpoint_watt * tolerance_percentage

        if (setpoint_watt < 10**(-8) or setpoint_watt > 0.003):
            raise Exception("Invalid Setpoint error: Setpoint needs to be in range (10nW, 3mW).")
        if (ser is None or ser_power is None):
            raise Exception("Connection error: Control Unit or Power meter are not connected.")

        if max_error is None:
            max_error = max(abs(setpoint_watt), 10 * tolerance)

        self.pmc.connect(ser_power)
        richtung = 1

        # 1. Automatische Richtungsfindung
        current_power = self.pmc.get_power(wavelength_nm=wavelength_nm)
        print(f"[AutoDir] Startleistung: {current_power:.10e} W, Soll: {setpoint_watt:.10e} W")
        direction_identified = False
        # Teste Richtung
        while direction_identified == False:
            self.send_control(ser, pulse_duty, 100)
            time.sleep(0.1)
            power = self.pmc.get_power()
            if (abs(power - current_power) > 0.0000001):
                direction_identified = True
                print("Direction identified")
                error_original = abs(setpoint_watt - current_power)
                error_rotated = abs(setpoint_watt - power)
                if (error_original < error_rotated):
                    richtung = -1
                else:
                    richtung = 1

        last_error = None

        for i in range(max_steps):
            current_power = self.pmc.get_power(wavelength_nm=wavelength_nm)
            # In case the laser power is below the limit:
            if current_power < 0.0:
                self.pmc.close()
                raise Exception("Laser Power is below zero. Please check by hand.")
            
            error = setpoint_watt - current_power
            abs_error = abs(error)

            if abs_error <= tolerance:
                print("Setpoint erreicht.")
                self.pmc.close()
                self.send_control(ser, 0, 0)
                return True

            error_ratio = min(abs_error / max_error, 1.0)

            # Exponential Pulse Time:
            match error_ratio:
                case x if 0.9 < x <= 1.0:
                    gamma = 0.9
                case x if 0.6 < x <= 0.9:
                    gamma = 1.0
                case x if 0.4 < x <= 0.6:
                    gamma = 1.1
                case x if x <= 0.4:
                    gamma = 1.2

            print(f"[{i}] Gemessene Leistung: {current_power:.10e} W, Soll: {setpoint_watt:.10e} W, Fehler: {abs_error:.10e}, Gamma: {gamma}")
            
            pulse_time = min_pulse_time + (max_pulse_time - min_pulse_time) * (error_ratio ** gamma)


            # Richtungswechsel, falls Fehler größer wird und der Fehlerunterschied um mehr als 0.00000001 zunimmt
            if last_error is not None and (last_error < abs_error) and abs(last_error - abs_error) > 0.0000005:                
                richtung *= -1
                print(f"[{i}] Fehler wurde größer, Richtung gewechselt! Neue Richtung: {richtung}")

            control = richtung * pulse_duty
            self.send_control(ser, control, int(pulse_time * 1000))
            time.sleep(0.25)

            """
            pkt = self.build_packet(self.CMD_CURRENT_ALARM)
            ser.write(pkt)

            resp = self.read_packet(ser, timeout=1.0)
            if resp is None:
                print("Kein gültiges Paket (Timeout oder CRC-Fehler)")
                continue
            else:
                cmd, payload = resp
                if cmd == self.CMD_CURRENT_ALARM:
                    # Variante A: rohes Byte-Array anzeigen
                    print("RAW Payload:", payload)

                    # Variante B: falls das Payload zwei IEEE-754-Floats Little-Endian enthält:
                    if len(payload) == 8:
                        i_fwd, i_rev = struct.unpack('<ff', payload)
                        print(f"Forward current: {i_fwd:.2f} mA")
                        print(f"Reverse current: {i_rev:.2f} mA")
                    else:
                        print(f"Unerwartete Payload-Länge: {len(payload)}")
                else:
                    print(f"Unbekannter CMD {cmd:#02x}, Payload:", payload)
            """
            last_error = abs_error

        print("Setpoint nicht erreicht.")
        self.send_control(ser, 0, 0)
        self.pmc.close()
        return
    




    """
    Close all connections to power meter and control unit
    """
    def close(self):
        try:
            self.ser_controller.close()
            self.pmc.close()
        except Exception:
            print("Connection error: Connections are already closed.")