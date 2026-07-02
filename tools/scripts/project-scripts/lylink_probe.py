#!/usr/bin/env python3
"""
lylink Protocol Probe - Port 8299
Based on RE of liblylinkserver.so, liblylinkclient.so, liblylinkmw.so

Channels discovered:
  c_cmd (0?) - Command channel
  c_vid (1?) - Video
  c_auo (2?) - Audio
  c_rec (3?) - Recording
  c_key (4?) - Input (touch/key/mouse)
  c_hid (5?) - HID

Commands (cmdcli_send_*):
  connecting, connected, disconnecting, disconnected
  foreground, background
  phonecall, phonehang, callstate
  hicarpin, wifimsg, version
"""

import socket
import struct
import sys
import time
import argparse
from binascii import hexlify

TARGET_IP = "192.168.1.101"
TARGET_PORT = 8299

# Guessed channel IDs based on order in strings
CHANNELS = {
    'cmd': 0,
    'vid': 1,
    'auo': 2,
    'rec': 3,
    'key': 4,
    'hid': 5,
}

# Guessed command IDs - need to discover
CMDS = {
    'connecting': 1,
    'connected': 2,
    'disconnecting': 3,
    'disconnected': 4,
    'foreground': 5,
    'background': 6,
    'phonecall': 7,
    'phonehang': 8,
    'callstate': 9,
    'hicarpin': 10,
    'wifimsg': 11,
    'version': 12,
}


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


def try_recv(sock, timeout=2):
    """Try to receive data with timeout"""
    sock.settimeout(timeout)
    try:
        data = sock.recv(4096)
        return data
    except socket.timeout:
        return None
    except Exception as e:
        print(f"[!] Recv error: {e}")
        return None


def probe_raw(sock, payload, desc=""):
    """Send raw payload and show response"""
    print(f"\n[>] Sending: {desc}")
    hexdump(payload, "    ")

    try:
        sock.send(payload)
        time.sleep(0.3)
        resp = try_recv(sock, timeout=2)
        if resp:
            print(f"[<] Response ({len(resp)} bytes):")
            hexdump(resp, "    ")
            return resp
        else:
            print("[<] No response (timeout)")
            return None
    except Exception as e:
        print(f"[!] Error: {e}")
        return None


def build_packet_v1(channel, cmd, payload=b""):
    """Packet format guess v1: [chan:1][cmd:1][len:2][payload]"""
    pkt = struct.pack("<BBH", channel, cmd, len(payload)) + payload
    return pkt


def build_packet_v2(channel, cmd, payload=b""):
    """Packet format guess v2: [len:4][chan:1][cmd:1][payload]"""
    total_len = 2 + len(payload)
    pkt = struct.pack("<IBB", total_len, channel, cmd) + payload
    return pkt


def build_packet_v3(channel, cmd, payload=b""):
    """Packet format guess v3: [magic:4][chan:1][cmd:1][len:2][payload]"""
    magic = 0x4C594C4B  # "LYLK"
    pkt = struct.pack("<IBBH", magic, channel, cmd, len(payload)) + payload
    return pkt


def build_packet_v4(channel, cmd, payload=b""):
    """Packet format guess v4: [chan:4][cmd:4][len:4][payload]"""
    pkt = struct.pack("<III", channel, cmd, len(payload)) + payload
    return pkt


def discover_protocol(ip, port):
    """Try to discover the packet format"""
    print(f"[*] Connecting to {ip}:{port}")

    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(10)

    try:
        sock.connect((ip, port))
        print("[+] Connected!")
    except Exception as e:
        print(f"[!] Connection failed: {e}")
        return

    # First, see if server sends anything on connect
    print("\n[*] Checking for server banner...")
    banner = try_recv(sock, timeout=3)
    if banner:
        print(f"[+] Server banner ({len(banner)} bytes):")
        hexdump(banner, "    ")
    else:
        print("[-] No banner")

    # Try various raw probes
    probes = [
        # Simple bytes
        (b"\x00", "null byte"),
        (b"\x00\x00\x00\x00", "4 null bytes"),
        (b"\x01", "0x01"),
        (b"\x01\x00\x00\x00", "cmd 1 (LE)"),

        # Text-based?
        (b"version\r\n", "version text"),
        (b"VERSION\r\n", "VERSION text"),
        (b"CONNECT\r\n", "CONNECT text"),
        (b"{\"cmd\":\"version\"}\n", "JSON version"),

        # Packet format v1: [chan][cmd][len]
        (build_packet_v1(0, 1, b""), "v1: chan=0 cmd=1 (connecting?)"),
        (build_packet_v1(0, 12, b""), "v1: chan=0 cmd=12 (version?)"),

        # Packet format v2: [len][chan][cmd]
        (build_packet_v2(0, 1, b""), "v2: chan=0 cmd=1"),
        (build_packet_v2(0, 12, b""), "v2: chan=0 cmd=12"),

        # Packet format v3: [magic][chan][cmd][len]
        (build_packet_v3(0, 1, b""), "v3: magic+chan=0 cmd=1"),
        (build_packet_v3(0, 12, b""), "v3: magic+chan=0 cmd=12"),

        # Packet format v4: [chan:4][cmd:4][len:4]
        (build_packet_v4(0, 1, b""), "v4: chan=0 cmd=1"),
        (build_packet_v4(0, 12, b""), "v4: chan=0 cmd=12"),

        # Maybe channel is in the connection itself?
        (struct.pack("<I", 0) + b"cmd", "channel select 0"),
    ]

    for payload, desc in probes:
        resp = probe_raw(sock, payload, desc)
        if resp:
            print("[+] GOT RESPONSE! Protocol may be discovered.")
        time.sleep(0.5)

    sock.close()
    print("\n[*] Discovery complete")


def brute_commands(ip, port, channel=0):
    """Brute force command IDs on a channel"""
    print(f"[*] Brute forcing commands on channel {channel}")

    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(10)

    try:
        sock.connect((ip, port))
        print("[+] Connected!")
    except Exception as e:
        print(f"[!] Connection failed: {e}")
        return

    # Drain any banner
    try_recv(sock, timeout=1)

    # Try command IDs 0-255
    for cmd in range(256):
        # Try different packet formats
        for fmt_name, builder in [("v1", build_packet_v1), ("v4", build_packet_v4)]:
            pkt = builder(channel, cmd, b"")
            try:
                sock.send(pkt)
                time.sleep(0.1)
                resp = try_recv(sock, timeout=0.5)
                if resp:
                    print(f"[+] {fmt_name} chan={channel} cmd={cmd}: Response!")
                    hexdump(resp, "    ")
            except:
                # Reconnect
                sock.close()
                sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                sock.settimeout(5)
                try:
                    sock.connect((ip, port))
                except:
                    print(f"[!] Lost connection at cmd={cmd}")
                    return

    sock.close()


def interactive(ip, port):
    """Interactive mode for manual probing"""
    print(f"[*] Interactive mode - connecting to {ip}:{port}")

    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(10)

    try:
        sock.connect((ip, port))
        print("[+] Connected!")
    except Exception as e:
        print(f"[!] Connection failed: {e}")
        return

    # Drain banner
    banner = try_recv(sock, timeout=2)
    if banner:
        print(f"[+] Banner: {len(banner)} bytes")
        hexdump(banner)

    print("\nCommands:")
    print("  hex <bytes>  - Send hex bytes (e.g., 'hex 00 01 02')")
    print("  v1 <ch> <cmd> [payload] - Send v1 packet")
    print("  v4 <ch> <cmd> [payload] - Send v4 packet")
    print("  recv         - Try to receive")
    print("  quit         - Exit")
    print()

    while True:
        try:
            cmd = input("lylink> ").strip()
            if not cmd:
                continue

            parts = cmd.split()

            if parts[0] == "quit":
                break

            elif parts[0] == "recv":
                data = try_recv(sock, timeout=2)
                if data:
                    hexdump(data)
                else:
                    print("No data")

            elif parts[0] == "hex":
                try:
                    payload = bytes.fromhex(''.join(parts[1:]))
                    probe_raw(sock, payload, "hex input")
                except Exception as e:
                    print(f"Error: {e}")

            elif parts[0] == "v1":
                if len(parts) >= 3:
                    ch = int(parts[1])
                    c = int(parts[2])
                    pl = bytes.fromhex(''.join(parts[3:])) if len(parts) > 3 else b""
                    pkt = build_packet_v1(ch, c, pl)
                    probe_raw(sock, pkt, f"v1 ch={ch} cmd={c}")
                else:
                    print("Usage: v1 <channel> <cmd> [payload_hex]")

            elif parts[0] == "v4":
                if len(parts) >= 3:
                    ch = int(parts[1])
                    c = int(parts[2])
                    pl = bytes.fromhex(''.join(parts[3:])) if len(parts) > 3 else b""
                    pkt = build_packet_v4(ch, c, pl)
                    probe_raw(sock, pkt, f"v4 ch={ch} cmd={c}")
                else:
                    print("Usage: v4 <channel> <cmd> [payload_hex]")

            else:
                print("Unknown command")

        except KeyboardInterrupt:
            break
        except Exception as e:
            print(f"Error: {e}")

    sock.close()


def main():
    parser = argparse.ArgumentParser(description="lylink Protocol Probe")
    parser.add_argument("-t", "--target", default=TARGET_IP, help="Target IP")
    parser.add_argument("-p", "--port", type=int, default=TARGET_PORT, help="Target port")
    parser.add_argument("-m", "--mode", choices=["discover", "brute", "interactive"],
                        default="discover", help="Probe mode")
    parser.add_argument("-c", "--channel", type=int, default=0, help="Channel for brute mode")

    args = parser.parse_args()

    if args.mode == "discover":
        discover_protocol(args.target, args.port)
    elif args.mode == "brute":
        brute_commands(args.target, args.port, args.channel)
    elif args.mode == "interactive":
        interactive(args.target, args.port)


if __name__ == "__main__":
    main()
