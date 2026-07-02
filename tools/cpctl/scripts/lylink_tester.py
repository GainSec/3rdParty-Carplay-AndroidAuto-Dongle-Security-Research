#!/usr/bin/env python3
"""
lylink Protocol Tester - High-level testing for cpctl development
Run from Kali box to validate protocol against live lylinkapp:8299

Usage:
    python3 lylink_tester.py --host 192.168.1.101 --mode test-touch
    python3 lylink_tester.py --host 192.168.1.101 --mode test-media
    python3 lylink_tester.py --host 192.168.1.101 --mode test-all
    python3 lylink_tester.py --host 192.168.1.101 --mode interactive
"""

import socket
import struct
import sys
import time
import argparse
from binascii import hexlify

# Protocol constants (from lylink_protocol.h)
LYLINK_PORT = 8299

# Channels
CHAN_CMD = 0
CHAN_VID = 1
CHAN_AUO = 2
CHAN_REC = 3
CHAN_KEY = 4
CHAN_HID = 5

# Commands (channel 0)
CMD_CONNECTING = 1
CMD_CONNECTED = 2
CMD_DISCONNECTING = 3
CMD_DISCONNECTED = 4
CMD_FOREGROUND = 5
CMD_BACKGROUND = 6
CMD_PHONECALL = 7
CMD_PHONEHANG = 8
CMD_CALLSTATE = 9

# Touch actions
TOUCH_DOWN = 0
TOUCH_UP = 1
TOUCH_MOVE = 2

# HID actions
HID_SIRI_START = 1
HID_SIRI_STOP = 2
HID_PHONE_ANSWER = 3
HID_PHONE_HANGUP = 4
HID_MEDIA_PLAY = 5
HID_MEDIA_PAUSE = 6
HID_MEDIA_NEXT = 7
HID_MEDIA_PREV = 8
HID_KNOB_LEFT = 9
HID_KNOB_RIGHT = 10
HID_KNOB_PRESS = 11
HID_HOME = 12
HID_BACK = 13

# Display dimensions (default)
DISPLAY_WIDTH = 800
DISPLAY_HEIGHT = 480


def hexdump(data, prefix=""):
    """Pretty print hex dump"""
    if not data:
        print(f"{prefix}<empty>")
        return
    for i in range(0, len(data), 16):
        chunk = data[i:i+16]
        hex_part = ' '.join(f'{b:02x}' for b in chunk)
        ascii_part = ''.join(chr(b) if 32 <= b < 127 else '.' for b in chunk)
        print(f"{prefix}{i:04x}: {hex_part:<48} {ascii_part}")


class LylinkClient:
    """High-level lylink protocol client"""

    def __init__(self, host, port=LYLINK_PORT):
        self.host = host
        self.port = port
        self.sock = None

    def connect(self):
        """Connect to lylinkapp"""
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.settimeout(10)
        try:
            self.sock.connect((self.host, self.port))
            print(f"[+] Connected to {self.host}:{self.port}")
            return True
        except Exception as e:
            print(f"[-] Connection failed: {e}")
            return False

    def disconnect(self):
        """Disconnect"""
        if self.sock:
            self.sock.close()
            self.sock = None
            print("[*] Disconnected")

    def send_packet(self, channel, command, payload=b""):
        """Send packet in v4 format: [chan:4][cmd:4][len:4][payload]"""
        header = struct.pack("<III", channel, command, len(payload))
        pkt = header + payload
        print(f"[>] Send ch={channel} cmd={command} len={len(payload)}")
        hexdump(pkt, "    ")
        self.sock.send(pkt)
        return self._try_recv()

    def _try_recv(self, timeout=1):
        """Try to receive response"""
        self.sock.settimeout(timeout)
        try:
            data = self.sock.recv(4096)
            if data:
                print(f"[<] Recv ({len(data)} bytes):")
                hexdump(data, "    ")
            return data
        except socket.timeout:
            print("[<] No response (timeout)")
            return None
        except Exception as e:
            print(f"[!] Recv error: {e}")
            return None

    # High-level commands

    def send_touch(self, x, y, action):
        """Send touch event"""
        # Touch payload: x:2, y:2, action:1, finger:1
        payload = struct.pack("<HHBB", x, y, action, 0)
        return self.send_packet(CHAN_KEY, action, payload)

    def tap(self, x, y):
        """Tap at coordinates (down + up)"""
        print(f"[*] Tap at ({x}, {y})")
        self.send_touch(x, y, TOUCH_DOWN)
        time.sleep(0.05)
        self.send_touch(x, y, TOUCH_UP)

    def swipe(self, x1, y1, x2, y2, steps=10):
        """Swipe from (x1,y1) to (x2,y2)"""
        print(f"[*] Swipe from ({x1}, {y1}) to ({x2}, {y2})")
        self.send_touch(x1, y1, TOUCH_DOWN)
        for i in range(1, steps + 1):
            x = x1 + (x2 - x1) * i // steps
            y = y1 + (y2 - y1) * i // steps
            self.send_touch(x, y, TOUCH_MOVE)
            time.sleep(0.02)
        self.send_touch(x2, y2, TOUCH_UP)

    def send_hid(self, action):
        """Send HID action"""
        return self.send_packet(CHAN_HID, action)

    def siri_start(self):
        print("[*] Siri start")
        return self.send_hid(HID_SIRI_START)

    def siri_stop(self):
        print("[*] Siri stop")
        return self.send_hid(HID_SIRI_STOP)

    def media_play(self):
        print("[*] Media play")
        return self.send_hid(HID_MEDIA_PLAY)

    def media_pause(self):
        print("[*] Media pause")
        return self.send_hid(HID_MEDIA_PAUSE)

    def media_next(self):
        print("[*] Media next")
        return self.send_hid(HID_MEDIA_NEXT)

    def media_prev(self):
        print("[*] Media prev")
        return self.send_hid(HID_MEDIA_PREV)

    def phone_answer(self):
        print("[*] Phone answer")
        return self.send_hid(HID_PHONE_ANSWER)

    def phone_hangup(self):
        print("[*] Phone hangup")
        return self.send_hid(HID_PHONE_HANGUP)

    def home(self):
        print("[*] Home button")
        return self.send_hid(HID_HOME)

    def back(self):
        print("[*] Back button")
        return self.send_hid(HID_BACK)

    def knob_left(self, clicks=1):
        print(f"[*] Knob left ({clicks})")
        for _ in range(clicks):
            self.send_hid(HID_KNOB_LEFT)
            time.sleep(0.1)

    def knob_right(self, clicks=1):
        print(f"[*] Knob right ({clicks})")
        for _ in range(clicks):
            self.send_hid(HID_KNOB_RIGHT)
            time.sleep(0.1)

    def foreground(self):
        print("[*] Foreground")
        return self.send_packet(CHAN_CMD, CMD_FOREGROUND)

    def background(self):
        print("[*] Background")
        return self.send_packet(CHAN_CMD, CMD_BACKGROUND)


def test_touch(client):
    """Test touch functionality"""
    print("\n=== Touch Test ===")
    print("Testing tap at center...")
    client.tap(DISPLAY_WIDTH // 2, DISPLAY_HEIGHT // 2)
    time.sleep(0.5)

    print("\nTesting swipe right...")
    client.swipe(100, DISPLAY_HEIGHT // 2, DISPLAY_WIDTH - 100, DISPLAY_HEIGHT // 2)
    time.sleep(0.5)

    print("\nTesting swipe up (scroll)...")
    client.swipe(DISPLAY_WIDTH // 2, DISPLAY_HEIGHT - 100, DISPLAY_WIDTH // 2, 100)


def test_media(client):
    """Test media controls"""
    print("\n=== Media Test ===")
    print("Testing play...")
    client.media_play()
    time.sleep(1)

    print("\nTesting pause...")
    client.media_pause()
    time.sleep(1)

    print("\nTesting next...")
    client.media_next()
    time.sleep(0.5)

    print("\nTesting prev...")
    client.media_prev()


def test_navigation(client):
    """Test navigation controls"""
    print("\n=== Navigation Test ===")
    print("Testing home...")
    client.home()
    time.sleep(1)

    print("\nTesting back...")
    client.back()
    time.sleep(0.5)

    print("\nTesting knob left...")
    client.knob_left(2)
    time.sleep(0.5)

    print("\nTesting knob right...")
    client.knob_right(2)


def test_siri(client):
    """Test Siri"""
    print("\n=== Siri Test ===")
    print("Starting Siri...")
    client.siri_start()
    time.sleep(3)
    print("Stopping Siri...")
    client.siri_stop()


def test_all(client):
    """Run all tests"""
    test_touch(client)
    time.sleep(1)
    test_media(client)
    time.sleep(1)
    test_navigation(client)
    time.sleep(1)
    test_siri(client)


def interactive(client):
    """Interactive command mode"""
    print("\n=== Interactive Mode ===")
    print("Commands:")
    print("  tap <x> <y>           - Tap at coordinates")
    print("  swipe <x1> <y1> <x2> <y2> - Swipe")
    print("  play, pause, next, prev - Media controls")
    print("  siri, siri-stop       - Siri")
    print("  home, back            - Navigation")
    print("  left, right           - Knob")
    print("  fg, bg                - Foreground/background")
    print("  quit                  - Exit")
    print()

    while True:
        try:
            cmd = input("lylink> ").strip().lower()
            if not cmd:
                continue

            parts = cmd.split()
            action = parts[0]

            if action == "quit":
                break
            elif action == "tap" and len(parts) >= 3:
                client.tap(int(parts[1]), int(parts[2]))
            elif action == "swipe" and len(parts) >= 5:
                client.swipe(int(parts[1]), int(parts[2]), int(parts[3]), int(parts[4]))
            elif action == "play":
                client.media_play()
            elif action == "pause":
                client.media_pause()
            elif action == "next":
                client.media_next()
            elif action == "prev":
                client.media_prev()
            elif action == "siri":
                client.siri_start()
            elif action == "siri-stop":
                client.siri_stop()
            elif action == "home":
                client.home()
            elif action == "back":
                client.back()
            elif action == "left":
                client.knob_left(int(parts[1]) if len(parts) > 1 else 1)
            elif action == "right":
                client.knob_right(int(parts[1]) if len(parts) > 1 else 1)
            elif action == "fg":
                client.foreground()
            elif action == "bg":
                client.background()
            elif action == "answer":
                client.phone_answer()
            elif action == "hangup":
                client.phone_hangup()
            else:
                print("Unknown command")

            time.sleep(0.1)

        except KeyboardInterrupt:
            break
        except Exception as e:
            print(f"Error: {e}")


def main():
    parser = argparse.ArgumentParser(description="lylink Protocol Tester")
    parser.add_argument("--host", default="192.168.1.101", help="Target IP")
    parser.add_argument("--port", type=int, default=LYLINK_PORT, help="Target port")
    parser.add_argument("--mode", choices=["test-touch", "test-media", "test-nav", "test-siri", "test-all", "interactive"],
                        default="interactive", help="Test mode")
    args = parser.parse_args()

    client = LylinkClient(args.host, args.port)
    if not client.connect():
        sys.exit(1)

    try:
        if args.mode == "test-touch":
            test_touch(client)
        elif args.mode == "test-media":
            test_media(client)
        elif args.mode == "test-nav":
            test_navigation(client)
        elif args.mode == "test-siri":
            test_siri(client)
        elif args.mode == "test-all":
            test_all(client)
        else:
            interactive(client)
    finally:
        client.disconnect()


if __name__ == "__main__":
    main()
