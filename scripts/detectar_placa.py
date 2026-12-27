# -----------------------------------------------------------------------------
# Deteccion automatica del Arduino Nano conectado (script "pre" de PlatformIO)
#
# Al compilar o subir, busca un Nano por USB, habla con su bootloader y
# averigua que chip lleva y a que velocidad responde:
#     ATmega168  (bootloader antiguo)          -> 19200 baudios
#     ATmega328P (bootloader antiguo, clonico)  -> 57600 baudios
#     ATmega328P (bootloader nuevo, Optiboot)   -> 115200 baudios
# y ajusta el chip, la velocidad y el puerto para esa placa.
#
# Si no hay ningun Nano conectado, compila para ATmega168 (la placa del
# proyecto) y la subida avisa de que no encuentra la placa.
# -----------------------------------------------------------------------------

import time

Import("env")  # noqa: F821  (lo inyecta PlatformIO)

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # pyserial viene con PlatformIO; por si acaso
    serial = None

# Chips USB-serie habituales en los Nano (VID)
VIDS_USB_SERIE = {
    0x1A86: "CH340",
    0x0403: "FTDI",
    0x2341: "Arduino",
    0x2A03: "Arduino",
    0x10C4: "CP210x",
}

# Firma del chip -> (mcu, nombre, flash util segun bootloader, RAM)
FIRMAS = {
    bytes([0x1E, 0x94, 0x06]): ("atmega168", "ATmega168", 1024),
    bytes([0x1E, 0x95, 0x0F]): ("atmega328p", "ATmega328P", 2048),
    bytes([0x1E, 0x95, 0x14]): ("atmega328", "ATmega328", 2048),
}

# Velocidades a probar, de la mas probable a la menos para este proyecto
VELOCIDADES = (19200, 57600, 115200)

# Flash disponible segun el tamano del bootloader
FLASH = {
    ("atmega168", 19200): 14336,
    ("atmega328p", 57600): 30720,
    ("atmega328p", 115200): 32256,
    ("atmega328", 57600): 30720,
    ("atmega328", 115200): 32256,
}

STK_OK = 0x10
STK_INSYNC = 0x14
CRC_EOP = 0x20


def puertos_nano():
    """Puertos COM que parecen un Nano (por el chip USB-serie)."""
    if serial is None:
        return []
    return [p for p in list_ports.comports() if p.vid in VIDS_USB_SERIE]


def sondear(puerto, baudios):
    """Reinicia la placa y pide la firma al bootloader (protocolo STK500).
    Devuelve los 3 bytes de firma, o None si no responde a esa velocidad."""
    try:
        s = serial.Serial(puerto, baudios, timeout=0.25)
    except Exception:
        return None
    try:
        # Pulso de reset por DTR/RTS (igual que hace avrdude)
        s.dtr = False
        s.rts = False
        time.sleep(0.25)
        s.dtr = True
        s.rts = True
        time.sleep(0.05)

        sincronizado = False
        for _ in range(6):
            s.reset_input_buffer()
            s.write(bytes([0x30, CRC_EOP]))  # STK_GET_SYNC
            r = s.read(2)
            if r == bytes([STK_INSYNC, STK_OK]):
                sincronizado = True
                break
        if not sincronizado:
            return None

        s.reset_input_buffer()
        s.write(bytes([0x75, CRC_EOP]))  # STK_READ_SIGN
        r = s.read(5)
        s.write(bytes([0x51, CRC_EOP]))  # STK_LEAVE_PROGMODE
        s.read(2)
        if len(r) == 5 and r[0] == STK_INSYNC and r[4] == STK_OK:
            return r[1:4]
        return None
    finally:
        s.close()


def detectar():
    """Devuelve (puerto, baudios, firma) del primer Nano que responda."""
    for p in puertos_nano():
        for b in VELOCIDADES:
            firma = sondear(p.device, b)
            if firma:
                return p.device, b, firma
    return None


def aplicar(puerto, baudios, firma):
    mcu, nombre, ram = FIRMAS[firma]
    flash = FLASH.get((mcu, baudios), 14336 if mcu == "atmega168" else 30720)
    board = env.BoardConfig()  # noqa: F821
    board.update("build.mcu", mcu)
    board.update("upload.maximum_size", flash)
    board.update("upload.maximum_ram_size", ram)
    board.update("upload.speed", baudios)
    env.Replace(  # noqa: F821
        BOARD_MCU=mcu,
        UPLOAD_SPEED=baudios,
        UPLOAD_PORT=puerto,
    )
    print("=" * 70)
    print(" PLACA DETECTADA: Nano con %s en %s (bootloader a %d baudios)"
          % (nombre, puerto, baudios))
    print("=" * 70)


# Solo se busca la placa al SUBIR (boton ->). Al compilar sin subir (boton
# check) o cuando VS Code analiza el proyecto, se compila para ATmega168 sin
# tocar el puerto, para no reiniciar el Nano ni molestar al Monitor Serie.
if "upload" not in COMMAND_LINE_TARGETS:  # noqa: F821
    pass
else:
    resultado = detectar()
    if resultado and resultado[2] in FIRMAS:
        aplicar(*resultado)
    elif resultado:
        print("AVISO: el Nano de %s responde con una firma desconocida (%s). "
              "Se compila para ATmega168." % (resultado[0], resultado[2].hex()))
    else:
        nanos = puertos_nano()
        if nanos:
            print("AVISO: hay un Nano en %s pero su bootloader no responde. "
                  "Cierra el Monitor Serie si esta abierto. Se compila para "
                  "ATmega168." % ", ".join(p.device for p in nanos))
        else:
            print("AVISO: no hay ningun Nano conectado (o Windows no lo "
                  "reconoce). Se compila para ATmega168.")
