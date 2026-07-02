#!/usr/bin/env python3
"""
RFCOMM fuzz harness for CarPlay/Android Auto adapter.
Targets RFCOMM channels 1 (iAP), 2 (Android Auto), 7 (HFP) by default.
Logs to /home/nigel/autopro/rfcomm-fuzz.log by default.
"""

import os
import random
import subprocess
import string
import time
from datetime import datetime, timezone

try:
    import bluetooth  # pybluez
except ImportError as e:
    raise SystemExit("pybluez is required (python3-bluez)") from e

MAC = os.environ.get("TARGET_MAC", "14:85:54:03:1F:B7")
CHANNELS = [int(c) for c in os.environ.get("CHANNELS", "1,2,7").split(",")]
OUTDIR = os.environ.get("OUTDIR", "/home/nigel/autopro")
RECONNECT = int(os.environ.get("RECONNECT", "1"))
LOG_PATH = os.path.join(OUTDIR, "rfcomm-fuzz.log")

os.makedirs(OUTDIR, exist_ok=True)


def log(msg: str):
    stamp = datetime.now(timezone.utc).isoformat()
    line = f"[{stamp}] {msg}"
    print(line)
    with open(LOG_PATH, "a", encoding="utf-8") as f:
        f.write(line + "\n")


def gen_payloads():
    """Generate a mix of payloads."""
    patterns = [
        b"",
        b"\x00" * 1,
        b"\xff" * 1,
        b"\x00" * 256,
        b"\xff" * 256,
        bytes(range(0, 256)),
        bytes(range(255, -1, -1)),
        b"A" * 1024,
        b"B" * 2048,
    ]
    # Random blobs
    for size in (16, 64, 256, 1024, 4096, 8192):
        patterns.append(os.urandom(size))
    # Text-ish garbage
    for size in (32, 128, 512):
        patterns.append(("".join(random.choice(string.printable) for _ in range(size))).encode("ascii", "ignore"))
    return patterns


def fuzz_channel(mac: str, ch: int, payloads):
    log(f"[CH {ch}] connect")
    s = bluetooth.BluetoothSocket(bluetooth.RFCOMM)
    s.settimeout(5)
    try:
        s.connect((mac, ch))
        log(f"[CH {ch}] connected")
    except Exception as e:
        log(f"[CH {ch}] connect failed: {e}")
        try:
            s.close()
        except Exception:
            pass
        return

    for idx in range(RECONNECT):
        try:
            s.send(b"\x00")
        except Exception:
            pass
        try:
            s.close()
        except Exception:
            pass
        time.sleep(0.1)
        try:
            s = bluetooth.BluetoothSocket(bluetooth.RFCOMM)
            s.settimeout(2)
            s.connect((mac, ch))
            log(f"[CH {ch}] reconnect {idx+1} ok")
        except Exception as e:
            log(f"[CH {ch}] reconnect {idx+1} failed: {e}")
            try:
                s.close()
            except Exception:
                pass
            return

    for idx, p in enumerate(payloads):
        try:
            s.send(p)
            log(f"[CH {ch}] sent payload {idx} len={len(p)}")
            time.sleep(0.05)
        except Exception as e:
            log(f"[CH {ch}] send error on payload {idx} len={len(p)}: {e}")
            break
    try:
        s.close()
    except Exception:
        pass
    log(f"[CH {ch}] done")


def main():
    log(f"Starting RFCOMM fuzz: mac={MAC}, channels={CHANNELS}, log={LOG_PATH}")
    # Ensure ACL link up
    try:
        subprocess.run(
            ["bluetoothctl", "connect", MAC],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            timeout=10,
        )
    except Exception as e:
        log(f"[CTL] bluetoothctl connect failed/timeout: {e}")

    payloads = gen_payloads()
    random.shuffle(payloads)
    for ch in CHANNELS:
        fuzz_channel(MAC, ch, payloads)
    log("Done.")


if __name__ == "__main__":
    main()
