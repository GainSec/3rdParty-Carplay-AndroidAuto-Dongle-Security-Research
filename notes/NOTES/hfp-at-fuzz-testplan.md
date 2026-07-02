# HFP AT Command Fuzzing Test Plan

**Target:** MAYTON Pro2 (14:85:54:03:1F:B7)
**Service:** HFP (Hands-Free Profile) on RFCOMM Channel 7
**Binary:** btapp
**Date:** 2026-01-11

---

## Objective

Identify memory corruption vulnerabilities (format string, buffer overflow, integer overflow) in btapp's HFP AT command parser that could lead to RCE.

---

## Prerequisites

**On Kali:**
```bash
# Verify BT adapter
hciconfig hci0 up
hcitool scan  # Should see 14:85:54:03:1F:B7

# Verify target HFP service
sdptool browse 14:85:54:03:1F:B7 | grep -A5 "Hands-Free"
```

**Fuzzer location:**
```
/home/nigel/autopro/scripts/hfp_at_fuzz.py
```

---

## Test Phases

### Phase 1: Connectivity Test

```bash
# Interactive mode - verify basic AT communication
python3 /home/nigel/autopro/scripts/hfp_at_fuzz.py -i

# Try basic commands:
AT> AT
AT> AT+BRSF=0
AT> AT+CIND?
```

**Expected:** Device responds with OK or +BRSF/+CIND responses.

### Phase 2: Quick Fuzz (Smoke Test)

```bash
# Quick test with subset of payloads
python3 /home/nigel/autopro/scripts/hfp_at_fuzz.py --quick -d 0.5
```

**Monitor (Terminal 2):**
```bash
# On device via bind shell
nc 192.168.1.101 4444
dmesg -w | grep -iE 'segfault|fault|btapp|killed'
```

### Phase 3: Full Fuzzing Campaign

```bash
# Full fuzzer run
python3 /home/nigel/autopro/scripts/hfp_at_fuzz.py \
    -t 14:85:54:03:1F:B7 \
    -c 7 \
    -d 0.3 \
    -l /home/nigel/autopro/hfp_fuzz_$(date +%Y%m%d_%H%M%S).log
```

**Payload Categories:**
| Category | Count | Target |
|----------|-------|--------|
| Format strings | ~375 | `%s`, `%n`, `%x` in AT params |
| Integer overflow | ~425 | Large numbers in numeric params |
| Buffer overflow | ~500 | Long strings in params |
| Boundary values | ~250 | Edge cases (0, 127, 255, etc.) |
| Null injection | ~125 | `\x00` in various positions |
| Syntax abuse | ~500 | Malformed AT syntax |
| Encoding | ~125 | Invalid UTF-8, overlong |
| Malformed | ~20 | Invalid command structures |

**Total:** ~2300+ payloads

**Estimated time:** ~12 minutes at 0.3s delay

### Phase 4: Targeted Follow-up

Based on Phase 3 results, create targeted payloads for:
- Commands that returned errors (parser reached)
- Commands that caused disconnects (potential crash)
- Commands with numeric parameters (AT+BRSF, AT+VGS, AT+VGM)

---

## Monitoring Setup

### Terminal 1: Fuzzer
```bash
ssh kali
cd /home/nigel/autopro
python3 scripts/hfp_at_fuzz.py -l hfp_fuzz.log
```

### Terminal 2: Device dmesg
```bash
ssh kali
nc 192.168.1.101 4444
while true; do dmesg | tail -3 | grep -iE 'fault|btapp'; sleep 1; done
```

### Terminal 3: btapp Process Monitor
```bash
ssh kali
nc 192.168.1.101 4444
BTAPP_PID=$(pgrep -o btapp)
echo "Monitoring btapp PID: $BTAPP_PID"
while true; do
    NEW_PID=$(pgrep -o btapp)
    if [ "$NEW_PID" != "$BTAPP_PID" ]; then
        echo "[!] btapp RESTARTED: $BTAPP_PID -> $NEW_PID"
        BTAPP_PID=$NEW_PID
    fi
    sleep 1
done
```

---

## Success Criteria

| Outcome | Indicator | Impact |
|---------|-----------|--------|
| **Crash** | btapp PID changes, dmesg segfault | DoS confirmed |
| **Memory corruption** | Crash with controlled `ip` register | Potential RCE |
| **Format string** | Leaked memory in response | Info leak / RCE |
| **Integer overflow** | Unexpected behavior, crash | Logic bug / DoS |

---

## Post-Fuzzing Analysis

1. **Parse log for crashes:**
```bash
grep -E "CRASH|reconnect_failed|BT Error" hfp_fuzz.log
```

2. **Identify crash-causing payloads:**
```bash
grep -B1 "CRASH" hfp_fuzz.log | grep -v "^--$"
```

3. **Check dmesg for crash details:**
```bash
# On device
dmesg | grep -iE 'segfault|fault' | tail -20
```

4. **If crash found, get register state:**
```bash
# Parse segfault line for ip/sp values
# Example: btapp[123]: segfault at ADDR ip IP sp SP error N
```

---

## Files

| Path | Description |
|------|-------------|
| `/home/nigel/autopro/scripts/hfp_at_fuzz.py` | Fuzzer script |
| `/home/nigel/autopro/hfp_fuzz_*.log` | Fuzzing logs |
| `/home/nigel/autopro/nOBEX/` | nOBEX toolkit |

---

## Commands Quick Reference

```bash
# Interactive test
python3 scripts/hfp_at_fuzz.py -i

# Full fuzz
python3 scripts/hfp_at_fuzz.py -d 0.3 -l /tmp/fuzz.log

# Check device is alive
ssh kali "hcitool cc 14:85:54:03:1F:B7 && echo 'Device reachable'"

# Manual AT test
ssh kali "echo -e 'AT+BRSF=0\r' | rfcomm connect hci0 14:85:54:03:1F:B7 7"
```
