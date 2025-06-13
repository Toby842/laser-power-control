from powermeter_class import PowerMeter

def main():
    # Instanz anlegen
    pmc = PowerMeter()

    # Interfaces listen
    interfaces = pmc.list_interfaces()
    print("Verfügbare Schnittstellen:", interfaces)

    # Powermeter finden
    addr = pmc.find_powermeter('PM16-122')
    if addr is None:
        print("Kein PM16-122 gefunden.")
        return

    # Verbinden, Leistung messen, wieder schließen
    pmc.connect(addr)
    power = pmc.get_power(wavelength_nm=1550)
    print(f"Gemessene Leistung: {power:.10f} W")
    pmc.close()

if __name__ == "__main__":
    main()