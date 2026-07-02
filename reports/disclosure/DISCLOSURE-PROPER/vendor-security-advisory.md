# Security Advisory: Mayton AutoPro2 Wireless CarPlay Adapter

**Document Version:** 1.0
**Date:** 2026-01-12
**Researcher:** Jon "GainSec" Gaines
**Contact:** mayton@gainsecmail.com

---

## Executive Summary

Multiple security vulnerabilities were identified in the Mayton AutoPro2 Wireless CarPlay Adapter (firmware version 24010615.2601.1). These vulnerabilities allow unauthenticated attackers to achieve denial of service, remote code execution, and persistent device compromise.

**Device Information:**
| Property | Value |
|----------|-------|
| Product Name | Mayton AutoPro2 Wireless CarPlay Adapter |
| Firmware Version | 24010615.2601.1 |
| SoC | Allwinner V831 (ARM Cortex-A7) |
| Kernel | Linux 4.9.118 |
| Bluetooth MAC | 14:85:54:03:1F:B7 |
| WiFi SSID | MAYTON_Pro2-3C48 |

**Vendor Identification:**
- Brand: Mayton
- Manufacturer: Lylink/Liaoyuan (based on firmware strings)
- OEM: Unknown

---

## Vulnerability Summary

| ID | Title | Severity | CVSS 3.1 | CWE |
|----|-------|----------|----------|-----|
| VULN-001 | Bluetooth RFCOMM Persistent DoS | Critical | 6.5 | CWE-404 |
| VULN-002 | Unauthenticated Bluetooth Services | High | 7.4 | CWE-306 |
| VULN-003 | Unsigned Firmware Update | Critical | 9.8 | CWE-494 |
| VULN-004 | FEL Mode Full Chip Access | Critical | 6.8 | CWE-1191 |
| VULN-005 | Hardcoded Default Credentials | High | 7.5 | CWE-798 |
| VULN-006 | Weak Password Hashing (DES) | Medium | 5.3 | CWE-328 |
| VULN-007 | Pre-Airborne CarPlay SDK | Critical | 8.8 | CWE-416/CWE-119 |
| VULN-008 | Cloud Credential Exposure | High | 7.5 | CWE-798 |
| VULN-009 | Insufficient Entropy | Medium | 5.9 | CWE-331 |

---

## Detailed Vulnerability Descriptions

### VULN-001: Bluetooth RFCOMM Persistent Denial of Service

**CVE:** [PENDING]
**CVSS 3.1:** 6.5 (AV:A/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:H)
**CWE:** CWE-404 (Improper Resource Shutdown or Release)

**Description:**
The btapp Bluetooth daemon contains a race condition in its RFCOMM disconnect handling. When an external device connects and disconnects from the Wireless iAP service (RFCOMM Channel 1, UUID ec884348-cd41-40a2-9727-575d50bf1fd3), a 2-second timer callback attempts to clean up Bluetooth profiles after the underlying L2CAP transport has already closed. This causes the Realtek rtk_btcoex driver to enter an error state, resulting in a complete Bluetooth stack crash.

**Technical Details:**
- Vulnerable function: `device_request_disconnect()` in btapp
- Timer set at address 0x31a04: `mov r0, 2` (2 second delay)
- Timer callback at 0x31700 calls disconnect helper (0x21474)
- Profile cleanup sends HCI commands after transport closed
- Error: `HCI_RUNNING is not cleared before`, errno -49 (EUNATCH)

**Impact:**
- Complete denial of CarPlay, Android Auto, and HFP services
- Device remains visible but refuses all RFCOMM connections
- Recovery requires physical power cycle
- Attack range: ~10 meters (Bluetooth range)
- Attack duration: ~30 seconds to trigger

**Proof of Concept:**
```bash
#!/bin/bash
# Requires: Linux with BlueZ, root privileges
TARGET_MAC="14:85:54:03:1F:B7"
sudo rfcomm connect 0 "$TARGET_MAC" 1 &
sleep 2
echo "CRASH" > /dev/rfcomm0
sudo rfcomm release 0
# Device crashes ~4 seconds after disconnect
```

**Remediation:**
1. Cancel disconnect timer when transport closes
2. Check transport state in timer callback before cleanup
3. Implement proper state machine for connection lifecycle

---

### VULN-002: Unauthenticated Bluetooth Service Access

**CVE:** [PENDING]
**CVSS 3.1:** 7.4 (AV:A/AC:L/PR:N/UI:N/S:C/C:N/I:N/A:H)
**CWE:** CWE-306 (Missing Authentication for Critical Function)

**Description:**
All Bluetooth services accept connections without requiring pairing or authentication. This enables VULN-001 to be exploited by any attacker within Bluetooth range.

**Affected Services:**
| Layer | PSM/Channel | Service | Status |
|-------|-------------|---------|--------|
| L2CAP | PSM 3 | RFCOMM | OPEN |
| L2CAP | PSM 31 | ATT/GATT | OPEN |
| RFCOMM | CH 1 | Wireless iAP (CarPlay) | OPEN |
| RFCOMM | CH 2 | Android Auto | OPEN |
| RFCOMM | CH 7 | Hands-Free | OPEN |

**Verification:**
```bash
# Without any prior pairing:
hcitool cc 14:85:54:03:1F:B7
rfcomm connect hci0 14:85:54:03:1F:B7 7
# Result: Connected successfully
```

**Remediation:**
1. Require pairing for sensitive services (iAP, AA)
2. Implement SSP (Secure Simple Pairing) with MITM protection
3. Add service-level authentication

---

### VULN-003: Unauthenticated Unsigned Firmware Update

**CVE:** [PENDING]
**CVSS 3.1:** 9.8 (AV:N/AC:L/PR:N/UI:N/S:U/C:H/I:H/A:H)
**CWE:** CWE-494 (Download of Code Without Integrity Check)

**Description:**
The device accepts firmware updates via HTTP POST without authentication or cryptographic signature verification. An attacker on the device's WiFi network can upload arbitrary firmware achieving persistent root code execution.

**Attack Chain:**
1. POST firmware to `http://192.168.1.101/cgi-bin/index.cgi?id=upload`
2. CGI writes to `/tmp/update.tmp` → `/tmp/update.img`
3. `/sbin/update` daemon validates only:
   - Magic bytes: `0xAA55A55A`
   - Project name string: `ly2601`
4. swupdate executes WITHOUT `-k` flag (no signature check)
5. Payload extracted and installed to flash

**Technical Evidence:**
```
# swupdate invocation (from swupdate_cmd.sh):
swupdate -v $check_version_para $swu_param -e $swu_software,$swu_mode
# Note: No -k flag for public key verification

# Firmware validation (from /sbin/update strings):
0xAA55A55A    # Magic bytes check
ly_project_name  # Project name check (strstr)
```

**Additional Issues:**
- CORS header: `Access-Control-Allow-Origin: *`
- No authentication on any CGI endpoint
- No rate limiting

**Proof of Concept Requirements:**
```
SWU file structure:
├── sw-description (libconfig format)
├── Payload files
├── Must contain bytes: 0xAA 0x55 0xA5 0x5A
└── Must contain string: "ly_project_name" or "ly2601"
```

**Remediation:**
1. Enable swupdate signature verification with `-k` flag
2. Generate signing keypair, embed public key in firmware
3. Add authentication to CGI upload endpoint
4. Remove CORS wildcard
5. Implement firmware rollback protection

---

### VULN-004: FEL Mode Provides Full Chip Control

**CVE:** [PENDING]
**CVSS 3.1:** 6.8 (AV:P/AC:L/PR:N/UI:N/S:U/C:H/I:H/A:H)
**CWE:** CWE-1191 (On-Chip Debug and Test Interface With Improper Access Control)

**Description:**
The device can be forced into Allwinner FEL boot ROM mode by holding the reset button while connecting USB. This provides complete low-level access to read/write SPI flash, enable JTAG, and execute arbitrary code, bypassing all software security controls.

**Trigger Method:**
1. Hold reset button
2. Connect USB cable while holding reset
3. Device enumerates as `1f3a:efe8` (Allwinner FEL mode)

**Capabilities:**
| Command | Effect |
|---------|--------|
| `xfel spinor read` | Dump entire 16MB SPI flash |
| `xfel spinor write` | Write arbitrary firmware |
| `xfel jtag` | Enable JTAG debug interface |
| `xfel exec` | Execute code at arbitrary address |
| `xfel ddr` | Initialize and access DRAM |

**Impact:**
- Complete firmware extraction (all secrets exposed)
- Arbitrary firmware modification (persistent backdoors)
- JTAG hardware debugging enabled
- Credential extraction from flash

**Remediation:**
1. Disable FEL mode in production (e-fuse)
2. Implement secure boot chain
3. Enable SPI flash read/write protection
4. Remove reset-to-FEL trigger

---

### VULN-005: Hardcoded Default Credentials

**CVE:** [PENDING]
**CVSS 3.1:** 7.5 (AV:N/AC:L/PR:N/UI:N/S:U/C:H/I:N/A:N)
**CWE:** CWE-798 (Use of Hard-coded Credentials)

**Description:**
The firmware contains hardcoded credentials that are identical across all devices of this model. The root password is the unchanged default TinaLinux password.

**Credentials Found:**
| Type | Location | Value |
|------|----------|-------|
| Root password | /etc/shadow | `tina` |
| WiFi PSK | hostapd.conf | `88888888` |
| Default SSID | hostapd.conf | `smartLinkBox` |

**Impact:**
- Any attacker with shell access can authenticate as root
- WiFi password is trivially guessable (8 identical digits)
- All devices share same credentials

**Remediation:**
1. Generate unique per-device credentials during manufacturing
2. Require password change on first use
3. Use cryptographically random WiFi PSK

---

### VULN-006: Weak Password Hashing Algorithm

**CVE:** [PENDING]
**CVSS 3.1:** 5.3 (AV:N/AC:L/PR:N/UI:N/S:U/C:L/I:N/A:N)
**CWE:** CWE-328 (Use of Weak Hash)

**Description:**
The root password uses legacy DES crypt hashing, which is trivially crackable.

**Hash Details:**
```
Hash: 91rMiZzGliXHM
Format: DES crypt (13 characters, salt: "91")
Max password length: 8 characters
Crack time: < 1 second on modern hardware
```

**Remediation:**
1. Use SHA-512 or bcrypt for password hashing
2. Implement proper password complexity requirements

---

### VULN-007: Pre-Airborne CarPlay SDK Vulnerability

**CVE:** Likely affected by CVE-2025-24132, CVE-2025-24252
**CVSS 3.1:** 8.8 (AV:A/AC:L/PR:N/UI:N/S:U/C:H/I:H/A:H)
**CWE:** CWE-416 (Use After Free) // CWE-119 (Improper Restriction of Operations within the Bounds of a Memory Buffer)

**Description:**
The device implements Apple CarPlay using libcarplay.so dated January 6, 2024, which predates the March 2025 "AirBorne" security patches. The rcpservice binary lacks stack canary protection, making buffer overflows directly exploitable.

**Evidence:**
```json
// system.json
{"appver" : "24010615.2601.1"}  // January 6, 2024
```

**Firmware Date vs Patch Timeline:**
- Firmware date: January 6, 2024
- AirBorne patches: March 31, 2025
- Gap: 14+ months unpatched

**Binary Hardening:**
| Binary | Canary | PIE | NX | RELRO |
|--------|--------|-----|-----|-------|
| rcpservice | **NO** | No | Yes | Partial |
| libcarplay.so | Unknown | No | Yes | Partial |

**AirBorne Vulnerabilities (CVE-2025-24132):**
- Zero-click remote code execution via AirPlay
- Stack-based buffer overflow
- Affects all pre-patch CarPlay SDK implementations

**Remediation:**
1. Update to CarPlay Communication Plug-in R18.1 or later
2. Update to AirPlay audio SDK 2.7.1 / video SDK 3.6.0.126
3. Recompile rcpservice with `-fstack-protector-strong`
4. Enable ASLR/PIE

---

### VULN-008: Cloud Credential Exposure

**CVE:** [PENDING]
**CVSS 3.1:** 7.5 (AV:N/AC:L/PR:N/UI:N/S:U/C:H/I:N/A:N)
**CWE:** CWE-798 (Use of Hard-coded Credentials)

**Description:**
The CGI binary contains hardcoded Alibaba Cloud (Aliyun) credentials that may allow access to vendor infrastructure.

**Credentials Found:**
| Credential | Value |
|------------|-------|
| AccessKeyId | `LTAI5tPPbTZ5JjXvbGWnHe6g` |
| RoleArn | `acs:ram::1869969722566981:role/ramosstest` |
| STS Endpoint | `https://sts.aliyuncs.com` |
| RoleSessionName | `user01` |

**Potential Impact:**
- Access to vendor's Aliyun OSS storage
- Firmware update repository manipulation
- Supply chain attack potential

**Remediation:**
1. Rotate all exposed credentials immediately
2. Use device-specific temporary credentials
3. Implement proper credential storage (HSM/secure enclave)

---

### VULN-009: Weak Random Number Generation

**CVE:** [PENDING]
**CVSS 3.1:** 5.9 (AV:N/AC:H/PR:N/UI:N/S:U/C:H/I:N/A:N)
**CWE:** CWE-331 (Insufficient Entropy)

**Description:**
The device symlinks `/dev/random` to `/dev/urandom`, providing weak entropy for all cryptographic operations.

**Evidence (from lyLoadModule.sh):**
```bash
rm -f /dev/random
ln -s /dev/urandom /dev/random
```

**Impact:**
- Weakened cryptographic key generation
- Predictable session tokens
- Reduced security of TLS/SSL operations

**Remediation:**
1. Use hardware RNG if available
2. Properly seed /dev/random with hardware entropy
3. Don't symlink random to urandom

---

## Attack Surface Summary

### Network Services

| Port | Protocol | Service | Authentication |
|------|----------|---------|----------------|
| 80/tcp | HTTP | Web CGI | **NONE** |
| 8299/tcp | Custom | lylinkapp | Unknown |
| 50721/tcp | iAP2 | CarPlay | **NONE** |
| 67/udp | DHCP | udhcpd | N/A |
| 5353/udp | mDNS | mdnsd | N/A |

### Bluetooth Services

| Channel | Service | Authentication |
|---------|---------|----------------|
| RFCOMM 1 | Wireless iAP (CarPlay) | **NONE** |
| RFCOMM 2 | Android Auto | **NONE** |
| RFCOMM 7 | Hands-Free (HFP) | **NONE** |

### USB Interfaces

| VID:PID | Mode | Trigger |
|---------|------|---------|
| 05ac:12a8 | iPhone passthrough | Normal boot |
| 0525:a4a7 | CDC ACM serial | Hold reset 10s after boot |
| 1f3a:efe8 | FEL boot ROM | Hold reset during USB plug |

---

## Recommended Disclosure Timeline

| Date | Action |
|------|--------|
| 2026-01-12 | Initial vendor notification |
| 2026-01-12 + 7 days | Request acknowledgment |
| 2026-01-12 + 90 days | Public disclosure (if no response) |
| 2026-04-12 | Coordinated public disclosure |

---

## Files and Evidence

| Item | Location |
|------|----------|
| Firmware dump | `/home/nigel/autopro/dump/spinor-full.bin` (16MB) |
| Extracted rootfs | `/home/nigel/autopro/dump/fs1/` |
| Extracted apps | `/home/nigel/autopro/dump/fs2/` |
| btapp binary | SHA256: cd83d7ebe478e1fa72585f3b9ed988a50550eb925bc0eeac2a46b53ab83bea03 |
| DoS PoC script | `payloads/bt-dos-poc.py` |
| Detailed findings | `NOTES/findingslist.md` |

---

## References

- [Oligo Security - AirBorne Disclosure](https://www.oligo.security/blog/airborne)
- [Apple Security Update - AirPlay SDK](https://support.apple.com/en-us/122403)
- CVE-2025-24132, CVE-2025-24252, CVE-2025-24206, CVE-2025-24271
- Bluetooth Core Specification v5.3, Vol 3, Part A (RFCOMM)
- SWUpdate Documentation: https://sbabic.github.io/swupdate/

---

## Disclaimer

These vulnerabilities were discovered during authorized security research. Proof of concept code is provided for vendor verification and should not be used for malicious purposes. Coordinated disclosure is being followed to allow vendor remediation before public release.
