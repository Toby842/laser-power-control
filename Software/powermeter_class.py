import pyvisa
import time

class PowerMeter:
    """
    Class to control a power meter using the PyVISA library.
    """

    def __init__(self, backend: str = '@ni', timeout: int = 2000, 
                 read_termination: str = '\n', write_termination: str = '\n',):
        """
        Initialize ResourceManager
        :param backend: VISA backend string, e.g. '@py' for pyvisa-py
        :param timeout: timeout in milliseconds
        :param read_term: read termination character
        :param write_term: write termination character
        """
        self.rm = pyvisa.ResourceManager()
        self.timeout = timeout
        self.read_termination = read_termination
        self.write_termination = write_termination
        self.inst = None

    def list_interfaces(self):
        """
        List all available VISA resources.
        """
        return list(self.rm.list_resources())
    

    def find_powermeter(self, id_keyword: str) -> str:
        """
        Scan resources and return address of the power meter matching id_keyword
        :param id_keyword: substring to match in *IDN? response
        :return: VISA address or None
        Filter VISA addresses for USB0 devices. With this approach, the operating time
        of the function should be drastically reduced, since not all ports need to be opened.
        """
        unfiltered_list = self.list_interfaces()
        filtered_list = []

        for obj in unfiltered_list:
            if "USB0" in obj:
                filtered_list.append(obj)

        print(self.list_interfaces())

        for addr in unfiltered_list:
            try:
                inst = self.rm.open_resource(
                    addr,
                    read_termination=self.read_termination,
                    write_termination=self.write_termination,
                    timeout=self.timeout
                )
                # Ask for IDN
                inst.write('*IDN?')
                resp = inst.read().strip()
                print(resp)
                if id_keyword in resp:
                    inst.close()
                    return addr
                inst.close()
            except Exception:
                pass
        return None
    

    def connect(self, address: str):
        """
        Open connection to the instrument
        """
        self.inst = self.rm.open_resource(
            address,
            read_termination=self.read_termination,
            write_termination=self.write_termination,
            timeout=self.timeout
        )
        # clear and reset
        self.inst.write('*CLS')
        self.inst.write('*RST')
        time.sleep(0.1)


    def get_power(self, wavelength_nm: float = 1550.0) -> float:
        """
        Set wavelength and read power measurement
        :param wavelength_nm: wavelength in nanometers
        :return: power in Watts
        """
        if not self.inst:
            raise RuntimeError("Instrument not connected")
        self.inst.write(f'SENS:WAV {wavelength_nm}')
        time.sleep(0.05)
        #self.inst.write('MEAS:POW?')
        self.inst.write('READ?')
        readout = float(self.inst.read())
        return readout


    def close(self):
        """
        Close the instrument session
        """
        if self.inst:
            self.inst.close()
            self.inst = None