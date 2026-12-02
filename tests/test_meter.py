"""Run the public simulator CLI through a real Linux pseudo-terminal."""
import os
import pty
import select
import subprocess
import sys
import time
import tty
import unittest
from pathlib import Path

METER = Path(__file__).resolve().parents[1] / "tools" / "meter.py"
QUERY = bytes.fromhex("01 03 00 00 00 01 84 0a")


def receive(fd, length):
    data = bytearray()
    deadline = time.monotonic() + 3
    while len(data) < length:
        if not select.select([fd], [], [], max(0, deadline - time.monotonic()))[0]:
            raise AssertionError(f"serial timeout after {data.hex()}")
        data.extend(os.read(fd, length - len(data)))
    return bytes(data)


class MeterTest(unittest.TestCase):
    def test_noisy_bus_then_two_good_requests(self):
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        tty.setraw(slave)
        with subprocess.Popen([sys.executable, "-u", str(METER), os.ttyname(slave),
                               "--deci-c", "235"], stdout=subprocess.PIPE) as meter:
            try:
                self.assertTrue(select.select([meter.stdout], [], [], 5)[0], "simulator startup timeout")
                self.assertIn(b"Listening", meter.stdout.readline())
                os.write(master, b"noise" + QUERY[:-1] + b"\x00")
                self.assertFalse(select.select([master], [], [], 0.25)[0])
                for split in (1, 7):
                    os.write(master, QUERY[:split])
                    time.sleep(0.01)
                    os.write(master, QUERY[split:])
                    self.assertEqual(receive(master, 7), bytes.fromhex("01 03 02 00 eb f8 0b"))
            finally:
                meter.terminate()


if __name__ == "__main__":
    unittest.main()
