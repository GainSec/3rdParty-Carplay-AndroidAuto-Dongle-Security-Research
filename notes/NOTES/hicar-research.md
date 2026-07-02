# Huawei HiCar Security Research

**Target:** MAYTON_Pro2-3C48 CarPlay Adapter
**Binary:** `/mnt/customer/app/btapp`
**Date:** 2026-01-11
**Status:** Initial reconnaissance complete

---

## 1. Protocol Overview

Huawei HiCar is a smartphone-to-car connectivity system similar to CarPlay/Android Auto, designed for Huawei phones (EMUI/HarmonyOS).

**Key characteristics:**
- Uses Bluetooth Low Energy (BLE) for initial connection
- WiFi for data transfer (like Wireless CarPlay)
- Proprietary Huawei protocol
- Primarily China market (10M+ vehicles, 34 car makers, 112 models)

---

## 2. Implementation in btapp

### 2.1 Source Files (from strings)

```
src/client/hicar.c    - Main HiCar client implementation
```

### 2.2 BLE GATT Services

| UUID | Name | Purpose |
|------|------|---------|
| `0000fe35-0000-1000-8000-00805f9b34fb` | HiCar FE35 | Huawei-assigned service UUID |
| `0000fe36-0000-1000-8000-00805f9b34fb` | HiCar FE36 | Huawei-assigned service UUID |

**Note:** FE35 and FE36 are officially assigned to Huawei by Bluetooth SIG.

### 2.3 D-Bus Paths

```
/org/bluez/h35    - FE35 service
/org/bluez/h36    - FE36 service
```

### 2.4 Handler Functions

```c
hicar_handler()           // Main message handler
new_connection()          // Connection establishment
write_data()              // Data write handler
cancel_request()          // Request cancellation
request_disconnection()   // Disconnect handler
release_profile()         // Profile cleanup
```

### 2.5 String References (rodata addresses)

| Address | String |
|---------|--------|
| 0x000aa616 | `0000fe35-0000-1000-8000-00805f9b34fb` |
| 0x000aa63b | `HiCar FE35` |
| 0x000aa646 | `0000fe36-0000-1000-8000-00805f9b34fb` |
| 0x000aa66b | `HiCar FE36` |
| 0x000c99c5 | `hicar_handler` |
| 0x000c9a13 | `src/client/hicar.c` |

---

## 3. Attack Surface

### 3.1 BLE GATT Attack Surface

**Entry point:** BLE GATT writes to FE35/FE36 characteristics

**Attack vectors:**
1. Malformed GATT writes
2. Oversized characteristic values
3. Invalid attribute handles
4. Rapid connect/disconnect cycling
5. Out-of-order protocol messages

### 3.2 Comparison to Other Handlers

| Handler | Source | Protocol | Attack Surface |
|---------|--------|----------|----------------|
| `hicar_handler` | hicar.c | BLE GATT (FE35/FE36) | **Under-researched** |
| `aa_handler` | aad.c | BLE GATT (Android Auto) | Moderate research |
| `iap_handler` | iapd.c | RFCOMM/iAP2 | Well-researched |
| `hfp_handler` | hfpd.c | RFCOMM/HFP | Well-researched |
| `goc_handler` | goc.c | Unknown | Unknown |

---

## 4. Security Observations

### 4.1 No Public Security Research

- Zero CVEs specific to HiCar
- No English-language security research found
- Protocol documentation is proprietary (shared only with OEM partners)
- Chinese-language research may exist but not indexed

### 4.2 Attack Complexity

| Factor | Assessment |
|--------|------------|
| Protocol complexity | Medium (BLE GATT + WiFi) |
| Authentication | Unknown (likely phone-side) |
| Encryption | Likely BLE encryption + app-layer |
| Fuzzing difficulty | Medium (need Huawei phone or emulator) |

### 4.3 Code Quality Indicators

From btapp strings:
- Uses BlueZ 5.63 as base (known quality)
- Has size checking (`Wrong size of...`)
- Has error paths (`Failed to...`, `Unable to...`)
- Uses g_malloc (GLib memory management)

**Potential issues:**
- Custom Lylink code on top of BlueZ
- No ASLR/PIE (confirmed earlier)
- No stack canaries (confirmed earlier)

---

## 5. Fuzzing Approach

### 5.1 Prerequisites

**Option A: Real Huawei Phone**
- Huawei phone with EMUI 10+ or HarmonyOS
- HiCar app installed
- Enable developer options

**Option B: BLE GATT Fuzzer (No Phone)**
- Use `gatttool` or custom BLE stack
- Connect to device BLE
- Fuzz FE35/FE36 characteristics directly

### 5.2 Phase 1: Service Discovery

```bash
# Scan for device BLE
sudo hcitool lescan

# Connect and enumerate services
gatttool -b <MAC> --primary

# List characteristics for FE35/FE36
gatttool -b <MAC> --characteristics --uuid=0000fe35-0000-1000-8000-00805f9b34fb
```

### 5.3 Phase 2: Characteristic Fuzzing

```python
#!/usr/bin/env python3
"""
hicar_fuzz.py - HiCar BLE GATT Fuzzer
"""
from bluepy.btle import Peripheral, UUID
import struct
import os

TARGET_MAC = "14:85:54:03:1F:B7"  # Device BLE MAC (may differ from BR/EDR)
HICAR_FE35 = UUID("0000fe35-0000-1000-8000-00805f9b34fb")
HICAR_FE36 = UUID("0000fe36-0000-1000-8000-00805f9b34fb")

def gen_payloads():
    """Generate fuzz payloads for GATT writes"""
    payloads = [
        # Size variations
        b"",
        b"\x00",
        b"\x00" * 20,      # BLE MTU typical
        b"\x00" * 512,     # Extended MTU
        b"A" * 20,
        b"A" * 512,

        # Binary patterns
        b"\xff" * 20,
        bytes(range(256)),
        os.urandom(20),
        os.urandom(100),
        os.urandom(512),

        # Format strings (if parsed as string)
        b"%s%s%s%s%n%n%n%n",
        b"%x" * 50,

        # Integer overflows
        struct.pack("<I", 0xFFFFFFFF),
        struct.pack("<I", 0x00000000),
        struct.pack("<I", 0x80000000),
        struct.pack("<H", 0xFFFF) * 10,

        # Protocol guesses (based on typical BLE protocols)
        struct.pack("<BH", 0x01, 0x0000),  # Type + length
        struct.pack("<BHB", 0x01, 0xFFFF, 0x00),  # Overflow length
        b"\x00\x00\x00\x00\xff\xff\xff\xff",
    ]
    return payloads

def fuzz_service(mac, service_uuid, char_uuid):
    """Fuzz a specific GATT characteristic"""
    try:
        dev = Peripheral(mac, "random")  # or "public"

        # Get service
        svc = dev.getServiceByUUID(service_uuid)
        chars = svc.getCharacteristics()

        for char in chars:
            if char.supportsWrite():
                print(f"[*] Fuzzing {char.uuid}")
                for i, payload in enumerate(gen_payloads()):
                    try:
                        char.write(payload, withResponse=True)
                        print(f"  [{i}] Sent {len(payload)} bytes")
                    except Exception as e:
                        print(f"  [{i}] Error: {e}")

        dev.disconnect()
    except Exception as e:
        print(f"Connection failed: {e}")

if __name__ == "__main__":
    print("[*] HiCar BLE GATT Fuzzer")
    print(f"[*] Target: {TARGET_MAC}")
    fuzz_service(TARGET_MAC, HICAR_FE35, None)
    fuzz_service(TARGET_MAC, HICAR_FE36, None)
```

### 5.4 Phase 3: Protocol Reverse Engineering

1. **Capture legitimate traffic:**
   - Use Huawei phone + btmon/Wireshark
   - Record BLE GATT read/write sequences
   - Identify message structure

2. **Analyze message format:**
   - Length fields
   - Type/command bytes
   - Checksums/CRCs
   - Encryption indicators

3. **Build protocol model:**
   - State machine
   - Valid message sequences
   - Error handling paths

### 5.5 Phase 4: Targeted Fuzzing

Based on protocol understanding:
- Fuzz specific message types
- Invalid state transitions
- Boundary values for length fields
- Malformed but syntactically valid messages

---

## 6. Monitoring for Crashes

### 6.1 From Device Shell

```bash
# Watch btapp process
watch -n1 'ps w | grep btapp'

# Monitor dmesg for crashes
dmesg -w | grep -iE "(segfault|oops|panic|btapp)"

# Check if btapp restarts
while true; do
    pgrep btapp > /dev/null || echo "btapp died at $(date)"
    sleep 1
done
```

### 6.2 From Kali (BLE Side)

```bash
# Monitor BLE connection drops
gatttool -b <MAC> --listen

# Check if device stops advertising
watch -n1 'hcitool lescan --duplicates 2>&1 | grep <MAC>'
```

---

## 7. Expected Outcomes

### 7.1 Potential Vulnerability Classes

| Class | Likelihood | Impact |
|-------|------------|--------|
| Buffer overflow in GATT write handler | Medium | RCE |
| DoS via malformed messages | High | Service disruption |
| State machine confusion | Medium | Auth bypass |
| Integer overflow in length parsing | Medium | Memory corruption |
| Use-after-free on disconnect | Low | RCE |

### 7.2 Success Criteria

1. **DoS confirmed:** btapp crashes or BLE stack becomes unresponsive
2. **Memory corruption:** Controlled crash with register control
3. **RCE achieved:** Code execution via overflow + no ASLR/PIE

---

## 8. Next Steps

1. [ ] Get device BLE MAC (may differ from BR/EDR MAC)
2. [ ] Enumerate FE35/FE36 characteristics
3. [ ] Capture legitimate HiCar session (need Huawei phone)
4. [ ] Build protocol model
5. [ ] Develop targeted fuzzer
6. [ ] Monitor for crashes
7. [ ] Develop PoC if vulnerability found

---

## 9. References

- [Huawei HiCar - Wikipedia](https://en.wikipedia.org/wiki/Huawei_HiCar)
- [Bluetooth SIG Assigned Numbers](https://www.bluetooth.com/specifications/assigned-numbers/)
- [Nordic Semiconductor BT Numbers DB](https://github.com/NordicSemiconductor/bluetooth-numbers-database)
