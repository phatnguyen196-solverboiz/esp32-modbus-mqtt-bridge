# ESP32 Modbus RTU → MQTT bridge

Poll a single temperature register over half-duplex RS-485 and publish its value and quality to a LAN MQTT broker. Disconnect the meter to see a stale reading. Reconnect it and the next successful poll restores good quality.

## Bench setup

Use a classic ESP32-WROOM DevKit, a **3.3 V MAX3485** transceiver, a USB–RS-485 adapter with automatic direction control, and a computer running an MQTT broker. GPIO16/17 must be free (some PSRAM boards reserve them).

| ESP32 | MAX3485 |
| --- | --- |
| GPIO17 / TX | DI |
| GPIO16 / RX | RO |
| GPIO25 / RTS | DE and /RE tied together |
| 3V3, GND | VCC, GND |

Connect the two bus ends A-to-A, B-to-B and signal ground. Use suitable end termination for the cable. The example requests unit 1, function 03, address 0, one signed 16-bit register in tenths of °C, at 9600 baud, 8E1. An actual meter must implement this map.

## Run the demonstration

1. Start a broker reachable on the same trusted LAN. This demo uses MQTT over TCP. With Mosquitto you can run a dedicated lab broker with a config containing `listener 1883 <host-LAN-IP>` and `allow_anonymous true` on separate lines. Run `mosquitto -c lab.conf`.
2. Plug the USB–RS-485 adapter into the computer. Run `python -m pip install pyserial`, then `python tools/meter.py COM7 --deci-c 235` (use the adapter's port).
3. In an ESP-IDF 5.4.2 terminal run `idf.py menuconfig`. Under **Gateway settings** enter the Wi-Fi SSID, password and broker URI. Save, then `idf.py -p COM5 flash monitor` using the ESP32's port. Credentials belong to your local build. Keep the generated sdkconfig and firmware containing them private.
4. Run `mosquitto_sub -h <broker-IP> -t 'lab/modbus/#' -v`. Topics are grouped by the board's Wi-Fi MAC address.

A valid response produces `{"quality":"good","temperature_deci_c":235,"age_ms":0}`. Disconnect the bus and the next failed poll plus retry publishes `stale` with a null value and milliseconds since the last successful poll (-1 before the first success). Restore the cable to resume. Read the retained `availability` topic alongside `reading`: a disconnected gateway's last reading may still be retained. The broker publishes the offline last will after it detects an ungraceful disconnect.

## Verification

```sh
gcc -std=c11 -Wall -Wextra -Werror -Imain tests/test_core.c main/rtu.c -o test_rtu
./test_rtu
gcc -std=c11 -Wall -Wextra -Werror -Imain tests/test_reading.c main/reading.c -o test_reading
./test_reading
# Linux, with pyserial installed
python tests/test_meter.py
```

Host tests check every 16-bit register value, every single-bit error in a sample response, checksummed invalid headers, retry timing, stale JSON and recovery after a long outage. The Linux integration test runs the simulator CLI on a pseudo-terminal and checks silence after noise and the exact replies to two fragmented requests. CI builds with empty credentials. On the bench also power-cycle the gateway, interrupt Wi-Fi and unplug the meter separately to distinguish network availability from meter quality.

[ESP-IDF half-duplex UART](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32/api-reference/peripherals/uart.html) · [ESP-MQTT](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32/api-reference/protocols/mqtt.html)
