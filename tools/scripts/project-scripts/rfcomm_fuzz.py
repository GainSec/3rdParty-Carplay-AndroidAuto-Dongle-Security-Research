#!/usr/bin/env python3
"""
RFCOMM Fuzzer for CarPlay adapter services
Target: MAYTON_Pro2-3C48 (14:85:54:03:1F:B7)

Services:
  - Channel 1: Wireless iAP (CarPlay) - ec884348-cd41-40a2-9727-575d50bf1fd3
  - Channel 2: Wireless Android Auto - 4de17a00-52cb-11e6-bdf4-0800200c9a66
  - Channel 3: HiCar FE35 - 0000fe35-0000-1000-8000-00805f9b34fb
  - Channel 4: HiCar FE36 - 0000fe36-0000-1000-8000-00805f9b34fb

Usage: python3 rfcomm_fuzz.py [--channel N] [--target ADDR]
"""

import bluetooth
import argparse
import time
import struct
import random
import sys
from datetime import datetime

TARGET_ADDR = "14:85:54:03:1F:B7"

SERVICES = {
    1: {"name": "Wireless iAP (CarPlay)", "uuid": "ec884348-cd41-40a2-9727-575d50bf1fd3"},
    2: {"name": "Android Auto", "uuid": "4de17a00-52cb-11e6-bdf4-0800200c9a66"},
    3: {"name": "HiCar FE35", "uuid": "0000fe35-0000-1000-8000-00805f9b34fb"},
    4: {"name": "HiCar FE36", "uuid": "0000fe36-0000-1000-8000-00805f9b34fb"},
}

# iAP2 (iPod Accessory Protocol 2) constants
IAP2_SYNC = b'\xff\x5a'
IAP2_LINK_SYNC = 0x00
IAP2_ACK = 0x01
IAP2_EAK = 0x02
IAP2_DATA = 0x03
IAP2_LINK_RESET = 0x04

def make_iap2_packet(packet_type, seq=0, ack=0, session=0, payload=b''):
    """Construct iAP2 link layer packet"""
    # Simplified iAP2 header - clamp values to valid ranges
    header = struct.pack('>BBBBH',
        packet_type & 0xFF,   # Control byte
        seq & 0xFF,           # Sequence number
        ack & 0xFF,           # Acknowledgment
        session & 0xFF,       # Session ID
        len(payload)          # Payload length
    )
    return IAP2_SYNC + header + payload

# Fuzz payloads organized by category
FUZZ_PAYLOADS = {
    "iap2_malformed": [
        # Invalid sync bytes
        b'\xff\x00' + b'\x00' * 10,
        b'\x00\x5a' + b'\x00' * 10,
        b'\xff\xff' + b'\x00' * 10,

        # Truncated packets
        IAP2_SYNC + b'\x00',
        IAP2_SYNC + b'\x00\x00',
        IAP2_SYNC + b'\x03',

        # Invalid control bytes
        IAP2_SYNC + struct.pack('>B', 0xFF) + b'\x00' * 10,
        IAP2_SYNC + struct.pack('>B', 0x80) + b'\x00' * 10,

        # Bad length fields
        IAP2_SYNC + b'\x03\x00\x00\x00' + struct.pack('>H', 0xFFFF) + b'A' * 100,
        IAP2_SYNC + b'\x03\x00\x00\x00' + struct.pack('>H', 0x0000),

        # Link reset flood
        make_iap2_packet(IAP2_LINK_RESET),
        make_iap2_packet(IAP2_LINK_RESET) * 10,

        # ACK without prior handshake
        make_iap2_packet(IAP2_ACK, seq=0, ack=255),
        make_iap2_packet(IAP2_ACK, seq=255, ack=0),

        # Data with invalid session
        make_iap2_packet(IAP2_DATA, session=255, payload=b'AAAA'),
        make_iap2_packet(IAP2_DATA, session=127, payload=b'AAAA' * 100),
    ],

    "buffer_overflow": [
        b'A' * 64,
        b'A' * 256,
        b'A' * 1024,
        b'A' * 4096,
        b'A' * 16384,
        b'\x00' * 256,
        b'\xff' * 256,
        b'%s' * 50,
        b'%n' * 50,
        b'%x' * 50,
        b'../' * 50,
        b'A' * 127 + b'\x00' + b'B' * 127,
    ],

    "format_string": [
        b'%s%s%s%s%s%s%s%s%s%s',
        b'%n%n%n%n%n%n%n%n%n%n',
        b'%x%x%x%x%x%x%x%x%x%x',
        b'%.16705x%n',
        b'%p' * 20,
        b'AAAA%08x.%08x.%08x.%08x.%n',
    ],

    "integer_overflow": [
        struct.pack('<I', 0xFFFFFFFF),
        struct.pack('<I', 0x80000000),
        struct.pack('<I', 0x7FFFFFFF),
        struct.pack('>I', 0xFFFFFFFF),
        struct.pack('<H', 0xFFFF) * 4,
        struct.pack('<Q', 0xFFFFFFFFFFFFFFFF),
        b'\xff' * 8,
        b'\x00\x00\x00\x00\xff\xff\xff\xff',
    ],

    "null_injection": [
        b'\x00',
        b'\x00' * 10,
        b'\x00' * 100,
        b'A' + b'\x00' + b'B',
        b'command\x00argument',
        b'\x00\x00\x00\x00AAAA',
    ],

    "control_chars": [
        bytes(range(0, 32)),
        bytes(range(128, 256)),
        b'\x1b[2J',  # ANSI clear screen
        b'\x1b[31m', # ANSI red
        b'\r\n' * 100,
        b'\x08' * 100,  # Backspace
        b'\x7f' * 100,  # DEL
    ],

    "random_binary": [
        bytes([random.randint(0, 255) for _ in range(64)]),
        bytes([random.randint(0, 255) for _ in range(256)]),
        bytes([random.randint(0, 255) for _ in range(1024)]),
    ],
}

def log(msg, level="INFO"):
    timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]
    prefix = {"INFO": "[*]", "WARN": "[!]", "ERROR": "[-]", "SUCCESS": "[+]"}.get(level, "[*]")
    print(f"{timestamp} {prefix} {msg}")

def connect_rfcomm(addr, channel, timeout=10):
    """Connect to RFCOMM channel"""
    sock = bluetooth.BluetoothSocket(bluetooth.RFCOMM)
    sock.settimeout(timeout)
    try:
        sock.connect((addr, channel))
        return sock
    except Exception as e:
        raise Exception(f"RFCOMM connect failed: {e}")

def fuzz_channel(addr, channel, categories=None, delay=0.3, iterations=1):
    """Fuzz a single RFCOMM channel"""

    svc = SERVICES.get(channel, {"name": f"Unknown Channel {channel}"})
    log(f"Fuzzing {svc['name']} on channel {channel}")

    if categories is None:
        categories = FUZZ_PAYLOADS.keys()

    results = {
        "total": 0,
        "sent": 0,
        "errors": 0,
        "crashes": 0,
    }

    for iteration in range(iterations):
        if iterations > 1:
            log(f"Iteration {iteration + 1}/{iterations}")

        for category in categories:
            if category not in FUZZ_PAYLOADS:
                log(f"Unknown category: {category}", "WARN")
                continue

            log(f"Category: {category}")
            payloads = FUZZ_PAYLOADS[category]

            for i, payload in enumerate(payloads):
                results["total"] += 1

                try:
                    sock = connect_rfcomm(addr, channel, timeout=5)
                    log(f"  [{i+1}/{len(payloads)}] Sending {len(payload)} bytes")

                    sock.send(payload)
                    results["sent"] += 1

                    # Try to receive response
                    try:
                        sock.settimeout(1)
                        response = sock.recv(1024)
                        if response:
                            log(f"    Response: {len(response)} bytes - {response[:32].hex()}")
                    except:
                        pass

                    sock.close()

                except bluetooth.btcommon.BluetoothError as e:
                    error_str = str(e)
                    if "Connection refused" in error_str:
                        log(f"    Connection refused - service may have crashed!", "WARN")
                        results["crashes"] += 1
                        time.sleep(2)  # Give service time to restart
                    else:
                        log(f"    BT Error: {e}", "ERROR")
                        results["errors"] += 1

                except Exception as e:
                    log(f"    Error: {e}", "ERROR")
                    results["errors"] += 1

                time.sleep(delay)

    return results

def main():
    parser = argparse.ArgumentParser(description="RFCOMM Fuzzer for CarPlay Adapter")
    parser.add_argument("--target", "-t", default=TARGET_ADDR, help="Target Bluetooth address")
    parser.add_argument("--channel", "-c", type=int, default=1, help="RFCOMM channel (1-4)")
    parser.add_argument("--all-channels", "-a", action="store_true", help="Fuzz all channels")
    parser.add_argument("--category", "-C", help="Fuzz specific category only")
    parser.add_argument("--delay", "-d", type=float, default=0.3, help="Delay between payloads")
    parser.add_argument("--iterations", "-i", type=int, default=1, help="Number of iterations")
    parser.add_argument("--list-categories", "-l", action="store_true", help="List payload categories")

    args = parser.parse_args()

    if args.list_categories:
        print("Available categories:")
        for cat, payloads in FUZZ_PAYLOADS.items():
            print(f"  {cat}: {len(payloads)} payloads")
        return

    log(f"RFCOMM Fuzzer targeting {args.target}")
    print("-" * 50)

    categories = [args.category] if args.category else None

    if args.all_channels:
        channels = [1, 2, 3, 4]
    else:
        channels = [args.channel]

    total_results = {"total": 0, "sent": 0, "errors": 0, "crashes": 0}

    for channel in channels:
        results = fuzz_channel(
            args.target,
            channel,
            categories=categories,
            delay=args.delay,
            iterations=args.iterations
        )

        for k in total_results:
            total_results[k] += results[k]

        print("-" * 50)

    log("Fuzzing complete")
    log(f"Total payloads: {total_results['total']}")
    log(f"Successfully sent: {total_results['sent']}")
    log(f"Errors: {total_results['errors']}")
    log(f"Potential crashes: {total_results['crashes']}", "SUCCESS" if total_results['crashes'] else "INFO")

if __name__ == "__main__":
    main()
