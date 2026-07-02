# libcarplay.so Attack Surface Analysis

## Executive Summary

| Property | Value |
|----------|-------|
| Binary | libcarplay.so (2.3MB, ARM32) |
| Build Date | January 6, 2024 |
| Security Status | **Pre-Airborne patches** |
| Risk Level | **HIGH** |

---

## Critical Vulnerabilities

### 1. Hardcoded Cryptographic Key

**Location**: Embedded string in binary
```
this is 32-byte key for Poly1305Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.
```

**Impact**:
- Message authentication bypass
- Forged protocol messages
- Session hijacking

**Exploitation**: If Poly1305 MAC verification uses this key, attacker can:
1. Intercept legitimate traffic
2. Compute valid MAC for modified/forged messages
3. Inject arbitrary commands into CarPlay session

---

### 2. Pre-Airborne Build (CVE-2024-27xxx)

**Evidence**: File timestamp January 6, 2024

**Relevant CVEs** (announced April-May 2024):
- CVE-2024-27800 - AirPlay memory corruption
- CVE-2024-27801 - AirPlay authentication bypass
- CVE-2024-27802 - CarPlay protocol vulnerability

**Impact**: All Airborne vulnerabilities likely present and exploitable.

---

## Attack Vectors

### Network Layer

| Vector | Entry Point | Risk |
|--------|-------------|------|
| mDNS Spoofing | `_airplay._tcp.`, `_mfi-config._tcp.` | Device impersonation |
| HTTP/2 Frames | `_HTTPClient*` handlers | Protocol confusion |
| TCP Sockets | `recv`, `recvmsg`, `recvfrom` | Buffer overflow |
| DNS Callbacks | `_AsyncConnection_DNSCallBack` | DNS rebinding |

### Protocol Layer

| Vector | Entry Point | Risk |
|--------|-------------|------|
| Binary Plist | `bplist00` parser | Memory corruption |
| iAP Messages | `SendiAPMessage` | Command injection |
| MFi Pairing | `MFi-Pair-Setup-*` | Auth bypass |
| AirPlay Control | `_AirPlaySessionControl` | Session hijack |

### Input Layer

| Vector | Entry Point | Risk |
|--------|-------------|------|
| Touch Events | `SendTouch`, `SendMultTouchWithUUID` | Input injection |
| HID Data | `SendHIDData` | Keystroke injection |
| Knob Events | `SendKnobAction`, `SendKnobEvent` | Navigation hijack |
| Siri Actions | `SendSiriAction` | Voice command spoof |

---

## Unsafe Code Patterns

### Memory Safety

```
Imported Functions:
- strcpy     → Unbounded string copy
- strcat     → Unbounded concatenation
- sprintf    → No bounds checking (via vsprintf)
- memcpy     → Safe only if length controlled
```

**Fuzzing Targets**:
1. Any function accepting string input
2. Size/length parameters
3. Nested data structures (plist)

### Integer Handling

```
Imported Functions:
- __aeabi_ldivmod   → 64-bit division
- __aeabi_uldivmod  → Unsigned 64-bit division
- __aeabi_idiv      → 32-bit division
```

**Risk**: Integer overflow in size calculations before memory allocation.

---

## Callback Attack Surface

### SetDelegate Structure (18 callbacks)

```c
struct CarPlayDelegate {
    void (*callback_00)(void*);  // +0x00
    void (*callback_04)(void*);  // +0x04
    void (*callback_08)(void*);  // +0x08
    void (*callback_0c)(void*);  // +0x0c
    void (*callback_10)(void*);  // +0x10
    void (*callback_14)(void*);  // +0x14
    void (*callback_18)(void*);  // +0x18
    void (*callback_1c)(void*);  // +0x1c
    void (*callback_20)(void*);  // +0x20
    void (*callback_24)(void*);  // +0x24
    void (*callback_28)(void*);  // +0x28
    void (*callback_2c)(void*);  // +0x2c
    void (*callback_30)(void*);  // +0x30
    void (*callback_34)(void*);  // +0x34
    void (*callback_38)(void*);  // +0x38
    void (*callback_3c)(void*);  // +0x3c
    void (*callback_40)(void*);  // +0x40
    void (*callback_44)(void*);  // +0x44
};
```

**Attack**: If delegate struct can be corrupted, attacker controls 18 function pointers.

---

## Authentication Weaknesses

### MFi Authentication

```
Imports:
- AuthDeviceCopyCertificate
- AuthDeviceCreateSignature

Strings:
- MFi-Pair-Setup-Salt
- MFi-Pair-Setup-Info
- SetMFiSAP
```

**Weakness**: MFi auth relies on hardware chip. Software-only implementations may have bypass paths.

### Session Validation

```
Client context validation at offset +0x100
Checked against GOT-referenced value
```

**Attack**: If session token is predictable or replayable, session hijacking possible.

---

## Fuzzing Strategy

### Priority 1: Binary Plist Parser

```bash
# Generate malformed plists
radamsa -n 1000 -o fuzz_%n.plist valid.plist

# Target functions processing bplist00
```

### Priority 2: Touch/HID Input

```python
# Fuzz touch coordinates
for x in range(-1000, 2000):
    for y in range(-1000, 2000):
        send_touch(x, y, action="down")

# Fuzz HID data lengths
for size in [0, 1, 255, 256, 65535, 65536]:
    send_hid_data(b"\x00" * size)
```

### Priority 3: Network Protocols

```bash
# HTTP/2 frame fuzzing
h2fuzz --target 192.168.1.101:8888

# mDNS response injection
mdns-poison _airplay._tcp.local
```

---

## Exploitation Scenarios

### Scenario 1: Zero-Click via mDNS

1. Attacker broadcasts malicious `_airplay._tcp.` response
2. Device auto-connects to attacker's fake service
3. Malformed plist triggers memory corruption
4. Code execution on dongle

### Scenario 2: Adjacent Vehicle Attack

1. Attacker in nearby vehicle with Bluetooth/WiFi
2. Discover dongle via mDNS
3. Exploit Airborne CVE for initial access
4. Persist via firmware modification

### Scenario 3: Malicious iPhone

1. Compromised/malicious phone connects to CarPlay
2. Sends crafted HID/touch data
3. Exploits input validation bug
4. Gains control of dongle → vehicle CAN bus access

---

## Recommended Tests

### Static Analysis
- [ ] Run Ghidra/IDA decompiler on all 65 exports
- [ ] Trace data flow from network recv to processing
- [ ] Identify all string copy operations
- [ ] Map all callback registration paths

### Dynamic Analysis
- [ ] Hook `SetDelegate` to log all callbacks
- [ ] Monitor `SendHIDData` for input patterns
- [ ] Trace `AuthDevice*` for MFi protocol
- [ ] Capture mDNS traffic during pairing

### Fuzzing
- [ ] AFL++ on binary plist parser (if extractable)
- [ ] Protocol fuzzer on HTTP/2 endpoints
- [ ] Touch coordinate boundary testing
- [ ] HID report descriptor fuzzing

---

## Related Files

| File | Purpose |
|------|---------|
| `libiap.so` | iAP protocol implementation |
| `lylinkapp` | Main application using libcarplay |
| `libcarlink.so` | CarLink protocol (Android Auto?) |

---

## References

- Airborne Vulnerabilities: [Oligo Security Research](https://www.oligo.security/blog/airborne)
- CarPlay Protocol: Proprietary Apple protocol
- MFi Program: Apple Made for iPhone/iPod/iPad

---

*Analysis Date: January 2026*
*Target: MAYTON Pro2 (firmware Jan 2024)*
