## Confirmed Findings

### FINDING-001: HFP RFCOMM Persistent Denial of Service (Unauthenticated)

**Severity:** CRITICAL
**Component:** Bluetooth HFP (Hands-Free Profile) on RFCOMM Channel 7
**Device:** MAYTON_Pro2-3C48 (MAC: 14:85:54:03:1F:B7)
**Date:** 2026-01-11

**Summary:** Sustained fuzzing of the HFP RFCOMM channel causes the device's Bluetooth stack to enter an unrecoverable state where all RFCOMM connections are refused. Recovery requires power cycling the device.

**Reproduction:**
1. Pair with device and establish RFCOMM connection to channel 7 (HFP)
2. Send sequence of malformed payloads (null sleds, binary garbage, large buffers, malformed AT commands)
3. After ~30-50 payloads, device stops accepting RFCOMM connections on ALL channels (1, 2, 7)
4. SDP browse still works, USB device remains enumerated, BT advertising continues
5. Pairing attempts fail with `ConnectionAttemptFailed`
6. Only power cycle restores functionality

**Payloads that trigger connection drops:**
- Null sleds: 64+ bytes of `\x00`
- Byte range patterns: bytes 0x00-0xFF sequential
- Large payloads: 4096+ bytes of any content
- Malformed AT commands after prior garbage data
- Even valid HFP commands (`AT+CIND?\r\n`) fail after state corruption

**State during DoS:**
| Check | Result |
|-------|--------|
| USB enumeration (05ac:12a8) | Present |
| BT advertising/discovery | Working |
| SDP browse | Working |
| L2CAP/ACL connection | Working |
| RFCOMM connect (any channel) | **Refused** |
| Pairing | **Failed** |

**Root Cause (Hypothesis):** Buffer or state corruption in the HFP/RFCOMM handler (`app/btapp`) that accumulates across malformed inputs until the service becomes unresponsive. The corruption does not trigger a full device reboot.

**Impact:**
- **ANY attacker within Bluetooth range** can permanently disable all Bluetooth functionality until physical power cycle
- Affects CarPlay (CH 1), Android Auto (CH 2), and Hands-Free (CH 7) services
- **NO PAIRING REQUIRED:** Device accepts L2CAP and RFCOMM connections without authentication
- Once DoS triggered, even new pairing attempts fail until power cycle
- Attack requires only: (1) knowing/scanning device MAC, (2) sending ~20 malformed payloads over RFCOMM

**Evidence:**
- Logs: `/home/nigel/autopro/rfcomm-fuzz-v2.log`, `/home/nigel/autopro/rfcomm-hfp-fuzz.log`
- Fuzzer: `/home/nigel/autopro/rfcomm-fuzz-v2.py`, `/home/nigel/autopro/rfcomm-hfp-fuzz.py`

**Recommendations:**
- Analyze `app/btapp` binary for buffer overflow or state machine bugs in RFCOMM/HFP handling
- Check if input validation exists for AT command parsing
- Test with ASAN-enabled build if source available

---

### FINDING-002: HFP RFCOMM Temporary Connection Drops

**Severity:** Medium
**Component:** Bluetooth HFP (Hands-Free Profile) on RFCOMM Channel 7
**Device:** MAYTON_Pro2-3C48 (MAC: 14:85:54:03:1F:B7)
**Date:** 2026-01-11

**Summary:** Specific payloads cause individual I/O errors and connection drops on HFP channel, but device recovers after ~10 seconds.

**Triggering Payloads:**
- `\x00` * 64 (null sled)
- `bytes(range(256))` (byte range 0x00-0xFF)
- `A` * 4096+
- `A` * 16384
- Random 64-byte sequences after prior malformed data

**Behavior:** Connection drops with `[Errno 5] Input/output error`, reconnection succeeds after brief delay. CarPlay/AA channels (1, 2) unaffected during these transient failures.

**Notes:** These transient drops appear to be precursors to the persistent DoS (FINDING-001). Cumulative effect leads to full service failure.

---

### FINDING-003: Bluetooth Services Accept Unauthenticated Connections

**Severity:** High
**Component:** Bluetooth L2CAP/RFCOMM stack
**Device:** MAYTON_Pro2-3C48 (MAC: 14:85:54:03:1F:B7)
**Date:** 2026-01-11

**Summary:** The device accepts L2CAP and RFCOMM connections without requiring pairing or authentication. This enables unauthenticated access to all Bluetooth services.

**Accessible without pairing:**
| Layer | PSM/Channel | Service | Status |
|-------|-------------|---------|--------|
| L2CAP | PSM 3 | RFCOMM | **OPEN** |
| L2CAP | PSM 31 | ATT/GATT | **OPEN** |
| RFCOMM | CH 1 | Wireless iAP (CarPlay) | **OPEN** |
| RFCOMM | CH 2 | Android Auto | **OPEN** |
| RFCOMM | CH 7 | Hands-Free | **OPEN** |

**Impact:**
- Enables FINDING-001 (DoS) to be exploited without any authentication
- Any attacker in BT range can interact with CarPlay/AA/HFP services
- Potential for further attacks on protocol handlers (iAP, AA protocols)

**Verification:**
```bash
# Remove any existing pairing
bluetoothctl remove 14:85:54:03:1F:B7

# Connect to RFCOMM without pairing - succeeds
hcitool cc 14:85:54:03:1F:B7
rfcomm connect hci0 14:85:54:03:1F:B7 7
# Result: Connected /dev/rfcomm0 to 14:85:54:03:1F:B7 on channel 7
```
