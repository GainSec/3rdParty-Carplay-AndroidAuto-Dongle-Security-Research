#!/usr/bin/env python3
"""
RFCOMM fuzz harness v2 - uses /dev/rfcomm0 instead of pybluez.
Targets RFCOMM channels 1 (iAP), 2 (Android Auto), 7 (HFP).
"""

import os
import random
import string
import subprocess
import sys
import time
from datetime import datetime, timezone

MAC = os.environ.get("TARGET_MAC", "14:85:54:03:1F:B7")
CHANNELS = [int(c) for c in os.environ.get("CHANNELS", "1,2,7").split(",")]
OUTDIR = os.environ.get("OUTDIR", "/home/nigel/autopro")
DEV = "/dev/rfcomm0"
HCI = "hci0"
LOG_PATH = os.path.join(OUTDIR, "rfcomm-fuzz-v2.log")

os.makedirs(OUTDIR, exist_ok=True)


def log(msg):
    stamp = datetime.now(timezone.utc).isoformat()
    line = "[{}] {}".format(stamp, msg)
    print(line, flush=True)
    with open(LOG_PATH, "a", encoding="utf-8") as f:
        f.write(line + "\n")


def gen_payloads():
    """Generate fuzz payloads."""
    patterns = [
        b"",                          # empty
        b"\x00",                       # single null
        b"\xff",                       # single 0xff
        b"\x00" * 256,                 # null sled
        b"\xff" * 256,                 # 0xff sled
        bytes(range(256)),             # ascending bytes
        bytes(range(255, -1, -1)),     # descending bytes
        b"A" * 1024,                   # 1K A's
        b"A" * 4096,                   # 4K A's
        b"A" * 8192,                   # 8K A's
        b"\x00" * 4096,                # 4K nulls
        b"\xff" * 4096,                # 4K 0xff
        b"%n" * 100,                   # format string
        b"%s" * 100,                   # format string
        b"../" * 50,                   # path traversal
        b"\r\n" * 500,                 # CRLF spam
        b"AT\r\n",                     # HFP AT command
        b"AT+BRSF=0\r\n",              # HFP features query
        b"AT+CIND?\r\n",               # HFP indicator query
        b"\x00\x00\x00\x00AAAA",       # null prefix
        b"GET / HTTP/1.0\r\n\r\n",     # HTTP probe
    ]
    # Random blobs
    for size in (16, 64, 256, 512, 1024, 2048, 4096, 8192):
        patterns.append(os.urandom(size))
    # Printable garbage
    for size in (32, 128, 512, 1024):
        patterns.append("".join(random.choice(string.printable) for _ in range(size)).encode("ascii", "ignore"))
    return patterns


def release_rfcomm():
    """Release any existing rfcomm binding."""
    subprocess.run(["rfcomm", "release", HCI], capture_output=True)
    time.sleep(0.2)


def connect_channel(ch):
    """Connect to RFCOMM channel, return process handle."""
    release_rfcomm()
    try:
        proc = subprocess.Popen(
            ["rfcomm", "connect", HCI, MAC, str(ch)],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        # Wait for device to appear
        for _ in range(20):
            if os.path.exists(DEV):
                return proc
            time.sleep(0.1)
        log("[CH {}] device {} did not appear".format(ch, DEV))
        proc.terminate()
        return None
    except Exception as e:
        log("[CH {}] connect error: {}".format(ch, e))
        return None


def disconnect(proc):
    """Disconnect RFCOMM."""
    if proc:
        proc.terminate()
        try:
            proc.wait(timeout=2)
        except:
            proc.kill()
    release_rfcomm()


def fuzz_channel(ch, payloads):
    """Fuzz a single RFCOMM channel."""
    log("[CH {}] connecting...".format(ch))
    proc = connect_channel(ch)
    if not proc:
        log("[CH {}] SKIP - connection failed".format(ch))
        return

    log("[CH {}] connected, fuzzing {} payloads".format(ch, len(payloads)))
    crashes = 0

    try:
        fd = os.open(DEV, os.O_RDWR | os.O_NONBLOCK)
    except OSError as e:
        log("[CH {}] failed to open {}: {}".format(ch, DEV, e))
        disconnect(proc)
        return

    for idx, payload in enumerate(payloads):
        try:
            written = os.write(fd, payload)
            log("[CH {}] payload {}: sent {}/{} bytes".format(ch, idx, written, len(payload)))
            time.sleep(0.05)

            # Try to read response
            try:
                resp = os.read(fd, 1024)
                if resp:
                    log("[CH {}] payload {}: recv {} bytes: {!r}".format(ch, idx, len(resp), resp[:64]))
            except BlockingIOError:
                pass  # no data available
            except OSError as e:
                if e.errno == 11:  # EAGAIN
                    pass
                else:
                    raise

        except BrokenPipeError:
            log("[CH {}] payload {}: BROKEN PIPE - connection dropped!".format(ch, idx))
            crashes += 1
            # Reconnect and continue
            try:
                os.close(fd)
            except:
                pass
            disconnect(proc)
            time.sleep(1)
            proc = connect_channel(ch)
            if not proc:
                log("[CH {}] reconnect failed, aborting channel".format(ch))
                return
            try:
                fd = os.open(DEV, os.O_RDWR | os.O_NONBLOCK)
            except OSError:
                log("[CH {}] reopen failed, aborting channel".format(ch))
                disconnect(proc)
                return

        except OSError as e:
            log("[CH {}] payload {}: OS error: {}".format(ch, idx, e))
            if e.errno in (5, 6, 9, 19, 32):  # I/O, device, bad fd, no device, broken pipe
                crashes += 1
                try:
                    os.close(fd)
                except:
                    pass
                disconnect(proc)
                time.sleep(1)
                proc = connect_channel(ch)
                if not proc:
                    log("[CH {}] reconnect failed after error, aborting".format(ch))
                    return
                try:
                    fd = os.open(DEV, os.O_RDWR | os.O_NONBLOCK)
                except OSError:
                    disconnect(proc)
                    return

    try:
        os.close(fd)
    except:
        pass
    disconnect(proc)
    log("[CH {}] done - {} disconnects/crashes detected".format(ch, crashes))


def main():
    log("RFCOMM Fuzz v2: mac={}, channels={}".format(MAC, CHANNELS))

    # Ensure ACL link
    log("Establishing ACL link...")
    subprocess.run(["hcitool", "cc", MAC], capture_output=True, timeout=10)
    time.sleep(0.5)

    payloads = gen_payloads()
    random.shuffle(payloads)
    log("Generated {} payloads".format(len(payloads)))

    for ch in CHANNELS:
        fuzz_channel(ch, payloads)
        time.sleep(1)

    log("Fuzz complete.")


if __name__ == "__main__":
    main()
