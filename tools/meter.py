"""Simulate unit 1, holding register 0, on a USB-RS485 adapter."""
import argparse
import struct
import time

import serial


def crc(data):
    value = 0xFFFF
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0xA001 if value & 1 else 0)
    return struct.pack("<H", value)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("--deci-c", type=int, default=235, choices=range(-32768, 32768),
                        metavar="SIGNED_16_BIT")
    args = parser.parse_args()
    query = bytes.fromhex("01 03 00 00 00 01 84 0a")
    data = bytes([1, 3, 2]) + struct.pack(">h", args.deci_c)
    with serial.Serial(args.port, 9600, parity=serial.PARITY_EVEN, timeout=0.15) as bus:
        print(f"Listening on {args.port}", flush=True)
        pending = bytearray()
        while True:
            pending.extend(bus.read(1))
            if pending.endswith(query):
                time.sleep(0.006)
                bus.write(data + crc(data))
                bus.flush()
                pending.clear()
            del pending[:-len(query)]


if __name__ == "__main__":
    main()
