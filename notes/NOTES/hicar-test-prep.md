# HiCar Testing - Preparation Checklist

**Date:** 2026-01-11

---

## 1. Kali Lab Box Requirements

### 1.1 BLE Tools (VERIFIED INSTALLED)

| Tool | Status | Package |
|------|--------|---------|
| `gatttool` | Installed | bluez |
| `hcitool` | Installed | bluez |
| `bluetoothctl` | Installed | bluez |
| `python3` | Installed | python3 |
| `bluepy` | Installed | python3-bluepy |
| `bluez-hcidump` | Installed | bluez-hcidump |

### 1.2 Files to Deploy to Kali

```bash
# Copy fuzzer script to Kali
scp scripts/hicar_gatt_fuzz.py kali:~/

# Make executable
ssh kali "chmod +x ~/hicar_gatt_fuzz.py"
```

### 1.3 Pre-flight Check (Kali)

```bash
# Verify BLE adapter
ssh kali-root "hciconfig hci0 up && hciconfig -a"

# Test BLE scanning
ssh kali-root "timeout 5 hcitool lescan"

# Verify bluepy works
ssh kali "python3 -c 'from bluepy.btle import Peripheral; print(\"OK\")'"
```

---

## 2. Device Requirements

### 2.1 Available Tools

| Tool | Available | Notes |
|------|-----------|-------|
| `pgrep` | Yes | Process lookup |
| `pidof` | Yes | Alternative to pgrep |
| `ps` | Yes | Process status |
| `dmesg` | Yes | Kernel messages |
| `busybox` | Yes | Multi-tool |
| `strace` | **NO** | Not available |
| `watch` | **NO** | Use shell loop instead |
| `gdb` | **NO** | Not available |

### 2.2 Files to Deploy to Device

```bash
# Connect to device
ssh kali "nc 192.168.1.101 4444"

# On device, create crash monitor script:
cat > /tmp/crash_monitor.sh << 'SCRIPT'
#!/bin/sh
LOG="/tmp/crash_monitor.log"
BTAPP_PID=$(pgrep -o btapp)
echo "[*] Monitoring btapp PID: $BTAPP_PID"
CRASH_COUNT=0
while true; do
    if ! kill -0 $BTAPP_PID 2>/dev/null; then
        CRASH_COUNT=$((CRASH_COUNT + 1))
        echo "[!] CRASH #$CRASH_COUNT at $(date)" | tee -a $LOG
        dmesg | tail -20 | tee -a $LOG
        sleep 1
        NEW_PID=$(pgrep -o btapp)
        [ -n "$NEW_PID" ] && BTAPP_PID=$NEW_PID && echo "[*] Restarted: $NEW_PID"
    fi
    sleep 0.5
done
SCRIPT
chmod +x /tmp/crash_monitor.sh

# Create dmesg watcher:
cat > /tmp/dmesg_watch.sh << 'SCRIPT'
#!/bin/sh
dmesg -w 2>/dev/null | grep -iE 'segfault|fault|btapp|killed' || \
while true; do dmesg | tail -5 | grep -iE 'segfault|fault|btapp'; sleep 1; done
SCRIPT
chmod +x /tmp/dmesg_watch.sh
```

---

## 3. Pre-Test Verification

### 3.1 Device Connectivity

```bash
# From Kali - verify device hotspot connection
ssh kali "ip addr show wlan0 | grep 192.168.1"

# Ping device
ssh kali "ping -c 1 192.168.1.101"

# Test bind shell
ssh kali "echo 'id' | nc -w 3 192.168.1.101 4444"
```

### 3.2 Get Device BLE MAC

**IMPORTANT:** BLE MAC may differ from BR/EDR MAC!

```bash
# From device shell:
hciconfig -a
# Look for "BD Address" - this is the BLE MAC

# Or check btapp config:
ps w | grep btapp
# Note the -N parameter for device name
```

**Known MACs:**
- BR/EDR: `14:85:54:03:1F:B7`
- BLE: `14:85:54:03:1F:B6` (often -1 from BR/EDR, needs verification)

### 3.3 Verify HiCar Services Advertised

```bash
# From Kali root - scan for device
ssh kali-root "timeout 10 hcitool lescan | grep -i mayton"

# Try to enumerate GATT services
ssh kali-root "gatttool -b 14:85:54:03:1F:B6 --primary"

# Look for FE35/FE36 UUIDs
# Expected: 0000fe35-... and 0000fe36-...
```

---

## 4. Test Execution

### 4.1 Terminal Setup

**Terminal 1 - Kali Fuzzer:**
```bash
ssh kali-root
cd ~
python3 hicar_gatt_fuzz.py 14:85:54:03:1F:B6 -o hicar_fuzz.log
```

**Terminal 2 - Device Crash Monitor:**
```bash
ssh kali
nc 192.168.1.101 4444
/tmp/crash_monitor.sh
```

**Terminal 3 - Device dmesg:**
```bash
ssh kali
nc 192.168.1.101 4444
/tmp/dmesg_watch.sh
```

### 4.2 Quick Start (Single Command)

```bash
# Deploy and run crash monitor in background on device
ssh kali "echo '/tmp/crash_monitor.sh > /tmp/crash.out 2>&1 &' | nc 192.168.1.101 4444"

# Run fuzzer on Kali
ssh kali-root "python3 ~/hicar_gatt_fuzz.py 14:85:54:03:1F:B6 2>&1 | tee ~/hicar_fuzz.log"

# Check for crashes
ssh kali "echo 'cat /tmp/crash_monitor.log' | nc 192.168.1.101 4444"
```

---

## 5. Scripts Location

| Script | Location | Purpose |
|--------|----------|---------|
| `hicar_gatt_fuzz.py` | `scripts/` → deploy to Kali `~/` | BLE GATT fuzzer |
| `device_crash_monitor.sh` | `scripts/` → deploy to device `/tmp/` | Crash detection |
| `device_dmesg_watch.sh` | `scripts/` → deploy to device `/tmp/` | Kernel message watch |

---

## 6. Troubleshooting

### 6.1 BLE Connection Refused

```bash
# Device may not be advertising BLE
# Check if HiCar mode needs to be triggered

# Try BR/EDR first to wake device
ssh kali-root "hcitool cc 14:85:54:03:1F:B7"

# Then retry BLE
ssh kali-root "gatttool -b 14:85:54:03:1F:B6 --primary"
```

### 6.2 No FE35/FE36 Services

HiCar services may only appear when:
- Huawei phone is nearby (triggers HiCar mode)
- Device is in specific state

Try:
```bash
# Enumerate ALL services to see what's available
ssh kali-root "gatttool -b <MAC> --primary"
ssh kali-root "gatttool -b <MAC> --characteristics"
```

### 6.3 Device Offline

```bash
# Check Kali WiFi connection to device hotspot
ssh kali "iwconfig wlan0"
ssh kali "ip route | grep 192.168.1"

# Reconnect if needed
ssh kali-root "nmcli dev wifi connect MAYTON_Pro2-3C48 password 88888888"
```

---

## 7. Post-Test

### 7.1 Collect Logs

```bash
# From Kali
scp kali:~/hicar_fuzz.log ./logs/

# From device
ssh kali "echo 'cat /tmp/crash_monitor.log' | nc 192.168.1.101 4444" > ./logs/crash_monitor.log
ssh kali "echo 'dmesg' | nc 192.168.1.101 4444" > ./logs/device_dmesg.log
```

### 7.2 Analyze Crashes

Look for:
1. Timestamp correlation between fuzzer and crash monitor
2. Specific payload that triggered crash
3. Register values in dmesg (if available)
4. Crash address (PC/IP value)

---

## 8. Ready Checklist

- [ ] Device powered on and connected to Kali via WiFi hotspot
- [ ] Bind shell accessible (nc 192.168.1.101 4444)
- [ ] Fuzzer script deployed to Kali
- [ ] Crash monitor script deployed to device
- [ ] Device BLE MAC confirmed
- [ ] FE35/FE36 services accessible via GATT
- [ ] Three terminals ready (fuzzer, crash monitor, dmesg)
