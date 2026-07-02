# carplay-sink

`carplay-sink` is a USB CarPlay sink prototype. It runs on a Kali/Linux host and simulates a car head unit to trigger and observe CarPlay initialization from the dongle.

## Contents

| Path | Covers |
|---|---|
| `carplay_sink.c`, `carplay_sink.h` | USB sink implementation. |
| `run-sink.sh` | Test runner with prerequisite checks and capture modes. |
| `Makefile` | Native Linux build rules. |

## Build

Install libusb development headers on the Linux/Kali host:

```bash
sudo apt install libusb-1.0-0-dev
make
```

## Run

```bash
sudo ./run-sink.sh phase1
sudo ./run-sink.sh full
./run-sink.sh check
./run-sink.sh endpoints
```

`DEVICE_IP` defaults to `192.168.1.101` for shim status checks.
