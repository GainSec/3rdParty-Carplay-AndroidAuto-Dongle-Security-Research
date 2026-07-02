# Runtime Attack Surface - MAYTON_Pro2-3C48

**Device:** MAYTON_Pro2-3C48 CarPlay Adapter
**SoC:** Allwinner V831 (ARM Cortex-A7)
**Kernel:** Linux 4.9.118
**Date:** 2026-01-11
**Access:** Root shell via bind shell (port 4444) or FEL firmware mod

---

## Executive Summary

Once root access is achieved on the device, the attacker gains:

1. **WiFi MITM position** - All client traffic passes through the device
2. **USB attack vector** - Direct USB gadget access to host vehicle/phone
3. **Kernel module loading** - Can load arbitrary kernel code
4. **Cloud credential theft** - Aliyun OSS credentials for vendor infrastructure
5. **Bluetooth device access** - Attack paired phones/vehicles
6. **Persistent backdoor capability** - Writable JFFS2 partitions survive reboot

---

## 1. Network Attack Surface

### 1.1 WiFi Access Point (Hotspot)

| Property | Value |
|----------|-------|
| Interface | wlan0 |
| SSID | MAYTON_Pro2-3C48 |
| IP | 192.168.1.101 |
| Encryption | WPA2-PSK |
| Password | `88888888` |
| Max clients | 8 |
| Channel | 36 (5GHz) |

**Attack potential:**
- All connected clients route through device
- MITM on phone/tablet HTTP/HTTPS traffic (if certs compromised)
- DNS spoofing via DHCP responses
- Traffic capture/injection

### 1.2 Listening TCP Services

| Port | Service | Binary | Attack Surface |
|------|---------|--------|----------------|
| 80 | HTTP/CGI | httpd | Unauthenticated firmware upload (FINDING-007) |
| 4444 | Bind shell | bindshell | Direct root access (planted backdoor) |
| 8299 | lylinkapp | lylinkapp | Unknown protocol - needs RE |
| 50721 | CarPlay | rcpservice | iAP2 protocol - potential iPhone attack |
| 38185-38302 | CarPlay | rcpservice | Multiple iAP2/accessory ports |

### 1.3 Listening UDP Services

| Port | Service | Binary | Attack Surface |
|------|---------|--------|----------------|
| 67 | DHCP | udhcpd | Malicious DHCP responses to clients |
| 5353 | mDNS | mdnsd | Service discovery, potential spoofing |

### 1.4 No Outbound Internet

- Device is WiFi AP only, no WAN uplink
- No NAT/routing to external networks
- IP forwarding disabled (`ip_forward=0`)

---

## 2. USB Attack Surface

### 2.1 USB Gadget Mode (Device acts as USB peripheral)

| Property | Value |
|----------|-------|
| UDC Controller | 5100000.udc-controller |
| Vendor ID | 0x05ac (Apple) |
| Product ID | 0x12a8 (CarPlay accessory) |

**Configured USB Functions:**

| Function | Purpose | Attack Potential |
|----------|---------|------------------|
| `accessory.gs2` | Android Auto | Attack AA host |
| `ffs.adb` | Android Debug Bridge | **Enable ADB for USB shell** |
| `iphonec3.1` | CarPlay config 3 | Attack iPhone |
| `iphonec4.1` | CarPlay config 4 | Attack iPhone |
| `pmtp1.1` | MTP/PTP | File transfer attacks |

**Key insight:** ADB function exists but not enabled. Can be activated with:
```bash
setusbconfig adb && adbd
```

### 2.2 USB to Host Vehicle

When plugged into a vehicle head unit:
- Device presents as Apple CarPlay accessory
- Direct USB communication with vehicle infotainment
- Potential for:
  - Malicious iAP2 responses
  - Fake CarPlay data injection
  - USB descriptor attacks

---

## 3. Bluetooth Attack Surface

### 3.1 Bluetooth Stack

| Property | Value |
|----------|-------|
| Binary | /mnt/customer/app/btapp |
| Base | BlueZ 5.63 (Lylink fork) |
| UART | /dev/ttyS3 |
| Device name | MAYTON_Pro2-3C48 |
| MAC | 14:85:54:03:1F:B7 |

**Running processes:**
```
PID 678: btapp -NMAYTON_Pro2-3C48 -T/dev/ttyS3
PID 684: btapp -NMAYTON_Pro2-3C48 -T/dev/ttyS3
```

### 3.2 Bluetooth Services (RFCOMM)

| Channel | Service | Authentication |
|---------|---------|----------------|
| 1 | Wireless iAP (CarPlay) | None required |
| 2 | Android Auto | None required |
| 7 | Hands-Free (HFP) | None required |

### 3.3 Paired Device Data

Location: `/mnt/UDISK/bluez/14:85:54:03:1F:B7/`

Contains cached pairing information for previously paired devices. Could be used to:
- Extract link keys
- Impersonate trusted devices
- Attack paired phones

---

## 4. Filesystem Attack Surface

### 4.1 Partition Layout

| Partition | Mount | Filesystem | Permissions | Size |
|-----------|-------|------------|-------------|------|
| mtd4 (rootfs) | / | squashfs | RO | 3MB |
| mtd5 (customer) | /mnt/customer | squashfs | RO | 4.5MB |
| mtd8 (logo) | /mnt/logo | jffs2 | **RW** | 1MB |
| mtd9 (UDISK) | /mnt/UDISK | jffs2 | **RW** | 832KB |
| - | /tmp | tmpfs | **RW** | RAM |

### 4.2 Persistent Write Locations

**For backdoor persistence:**

```bash
# Option 1: /mnt/UDISK (survives reboot)
cp /path/to/payload /mnt/UDISK/
echo '/mnt/UDISK/payload &' >> /mnt/UDISK/autostart.sh

# Option 2: /mnt/logo (survives reboot)
cp /path/to/payload /mnt/logo/
```

### 4.3 Key Files

| Path | Purpose |
|------|---------|
| /tmp/hostapd.conf | WiFi AP config (runtime) |
| /tmp/ota/www/cgi-bin/index.cgi | Web interface with Aliyun creds |
| /mnt/customer/app/btapp | Bluetooth stack binary |
| /mnt/customer/app/lylinkapp | Main application |
| /mnt/UDISK/bluez/ | Bluetooth pairing data |

---

## 5. Credentials & Secrets

### 5.1 System Credentials

| Type | Value | Notes |
|------|-------|-------|
| Root password | `tina` | Hash: 91rMiZzGliXHM (DES crypt) |
| WiFi PSK | `88888888` | Same on all devices |

### 5.2 Cloud Credentials (Aliyun)

Found in `/tmp/ota/www/cgi-bin/index.cgi`:

| Credential | Value |
|------------|-------|
| AccessKeyId | `LTAI5tPPbTZ5JjXvbGWnHe6g` |
| RoleArn | `acs:ram::1869969722566981:role/ramosstest` |
| STS Endpoint | `https://sts.aliyuncs.com` |

**Attack potential:**
- Access vendor's Aliyun OSS storage
- Download/upload firmware updates
- Potentially pivot to other cloud resources

---

## 6. Kernel Attack Surface

### 6.1 Kernel Module Loading

| Property | Value |
|----------|-------|
| modules_disabled | 0 (loading **enabled**) |
| Loaded modules | 8733bs (WiFi driver) |
| Module path | /lib/modules/4.9.118/ |

**Attack potential:**
- Load custom kernel modules for rootkit
- Hook system calls
- Hide processes/files

```bash
# Example: Load malicious module
insmod /tmp/evil.ko
```

### 6.2 Serial Interfaces

| Device | Purpose |
|--------|---------|
| /dev/ttyS0 | Console UART (115200 baud) |
| /dev/ttyS3 | Bluetooth UART |

---

## 7. Available Attack Tools

**On-device binaries useful for attacks:**

| Tool | Purpose |
|------|---------|
| `busybox` | Multi-tool (nc, wget, etc. if compiled in) |
| `netstat` | Network enumeration |
| `lsof` | Open file/socket listing |
| `strings` | Binary analysis |
| `insmod/rmmod` | Kernel module loading |
| `wpa_supplicant` | Connect to external WiFi |
| `adbd` | Android Debug Bridge daemon |
| `httpd` | Lightweight web server |
| `hostapd` | WiFi AP control |

---

## 8. Pivot Opportunities

### 8.1 Attack Connected Phones

**Via WiFi (when phone connected to hotspot):**
- MITM all HTTP traffic
- DNS hijacking
- Rogue captive portal

**Via USB (CarPlay/Android Auto):**
- Malicious iAP2 responses
- USB descriptor attacks
- Protocol fuzzing

**Via Bluetooth:**
- Attack paired devices
- HFP/A2DP exploits

### 8.2 Attack Vehicle Head Unit

- USB gadget presents as CarPlay device
- Can send malicious USB descriptors
- Can fuzz iAP2 protocol
- Potential for vehicle infotainment compromise

### 8.3 Attack Vendor Infrastructure

- Aliyun credentials allow cloud access
- Could poison firmware update repository
- Supply chain attack potential

---

## 9. Attack Scenarios

### Scenario 1: WiFi Client MITM

```bash
# Device is already the AP, all traffic passes through
# Capture traffic with tcpdump (if available) or:
cat /proc/net/tcp  # Monitor connections
```

### Scenario 2: Enable ADB for USB Shell

```bash
# From existing root shell:
setusbconfig adb
adbd &
# Now accessible via: adb shell (from connected host)
```

### Scenario 3: Persistent Backdoor

```bash
# Already done via FEL mod (FINDING-008)
# Alternative: Add to writable partition
echo '#!/bin/sh
/bin/bindshell &' > /mnt/UDISK/autostart.sh
chmod +x /mnt/UDISK/autostart.sh
# Modify init to call autostart.sh
```

### Scenario 4: Kernel Rootkit

```bash
# Cross-compile ARM kernel module
# Transfer to device
insmod /tmp/rootkit.ko
# Hide processes, files, network connections
```

### Scenario 5: Cloud Infrastructure Access

```bash
# Use extracted Aliyun credentials
# From external machine with aliyun-cli:
aliyun configure set --access-key-id LTAI5tPPbTZ5JjXvbGWnHe6g ...
aliyun oss ls  # List buckets
```

---

## 10. Boot Sequence & ADB Access

### 10.1 Boot Flow

```
/sbin/init
  └─> /etc/init.d/rcS boot
        ├─> rc_mount (UDISK, logo partitions)
        ├─> rc_load_modules
        ├─> /etc/init.d/S01lyboot
        │     └─> /sbin/ly_boot.sh &
        │           ├─> Check LY_BOOT_MODE from u-boot env
        │           ├─> if "adb": enable ADB mode
        │           ├─> if "update": enter OTA mode
        │           └─> else: $WORKDIR/lyLink.sh
        │                 ├─> Copy libs to /tmp/app
        │                 ├─> mdnsd, rcpservice, lylinkapp
        │                 └─> lyLoadModule.sh (WiFi init)
        └─> rc.final
              └─> /bin/bindshell &  (BACKDOOR)
```

### 10.2 Enable ADB Mode

**Via U-Boot environment (persistent):**
```bash
fw_setenv ly_boot_mode adb
reboot
```

**Via script (one-time):**
```bash
/sbin/adb.sh  # Runs: setusbconfig adb && adbd
```

### 10.3 Weak Entropy

Device symlinks `/dev/random` → `/dev/urandom`:
```bash
rm -f /dev/random && ln -s /dev/urandom /dev/random
```
This weakens cryptographic operations relying on /dev/random.

---

## 11. Binary Security Assessment

| Binary | PIE | Canary | NX | RELRO | Notes |
|--------|-----|--------|-----|-------|-------|
| rcpservice | No | **No** | Yes | Partial | CarPlay - HIGH PRIORITY target |
| lylinkapp | No | Yes | Yes | Partial | Stack protected |
| btapp | No | ? | Yes | Partial | Bluetooth stack |
| index.cgi | No | Yes | Yes | None | Web CGI |

**Key finding:** `rcpservice` lacks stack canary - buffer overflows exploitable.

---

## 12. Defense Recommendations

1. **Enable secure boot** - Prevent firmware modification
2. **Disable kernel module loading** - Set modules_disabled=1 after boot
3. **Change default credentials** - Unique passwords per device
4. **Remove debug tools** - Strip adbd, unnecessary binaries
5. **Implement firewall** - Restrict listening services
6. **Rotate cloud credentials** - Don't embed static keys
7. **Sign firmware updates** - Use swupdate with -k flag
8. **Encrypt sensitive partitions** - Protect /mnt/UDISK data
9. **Add stack canaries** - Recompile rcpservice with -fstack-protector
10. **Use strong entropy** - Don't symlink /dev/random to urandom

---

## Appendix: Running Processes

```
PID   USER     COMMAND
1     root     /sbin/init
532   root     /bin/bindshell                    <- BACKDOOR
596   root     /tmp/app/rcpservice               <- CarPlay
608   root     /tmp/update                       <- Update daemon
631   root     httpd -c /tmp/ota/httpd.conf      <- Web server
660   root     mdnsd                             <- mDNS
678   root     /mnt/customer/app/btapp           <- Bluetooth
684   root     /mnt/customer/app/btapp           <- Bluetooth
711   root     /mnt/customer/app/lylinkapp       <- Main app
715   root     /mnt/customer/app/lylinkapp       <- Main app
731   root     udhcpd                            <- DHCP server
739   root     hostapd                           <- WiFi AP
```
