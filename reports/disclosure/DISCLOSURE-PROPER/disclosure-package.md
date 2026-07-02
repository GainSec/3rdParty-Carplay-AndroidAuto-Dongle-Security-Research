# Disclosure Package Summary

**Research Target:** Mayton AutoPro2 Wireless CarPlay Adapter
**Firmware:** 24010615.2601.1
**Research Period:** 2026-01-11 to 2026-01-12

---

## Files Created

| File | Purpose |
|------|---------|
| `vendor-security-advisory.md` | Full vendor disclosure (all 9 vulns with technical details) |
| `cve-submissions.md` | MITRE CVE request templates for each vulnerability |
| `README.md` | Disclosure package overview and status tracking |
| `disclosure-package.md` | This summary document |

---

## Vulnerability Summary for CVE Submission

| ID | Title | CVSS | CWE |
|----|-------|------|-----|
| VULN-001 | Bluetooth RFCOMM Persistent DoS | 6.5 | CWE-404 |
| VULN-002 | Unauthenticated Bluetooth Services | 7.4 | CWE-306 |
| VULN-003 | Unsigned Firmware Update (RCE) | 8.8 | CWE-494 |
| VULN-004 | FEL Mode Full Chip Access | 6.8 | CWE-1191 |
| VULN-005 | Hardcoded Default Credentials | 7.5 | CWE-798 |
| VULN-006 | Weak Password Hashing (DES) | 4.0 | CWE-328 |
| VULN-007 | Pre-Airborne CarPlay SDK | 8.8 | CWE-119 |
| VULN-008 | Cloud Credential Exposure | 7.5 | CWE-798 |
| VULN-009 | Weak Random Number Generation | 5.9 | CWE-330 |

**Total: 9 vulnerabilities (4 Critical, 3 High, 2 Medium)**

---

## Key Information for Disclosure

| Field | Value |
|-------|-------|
| Vendor (OEM) | Lylink/Liaoyuan |
| Brand | Mayton |
| Product | AutoPro2 Wireless CarPlay Adapter |
| Firmware Version | 24010615.2601.1 |
| SoC | Allwinner V831 (ARM Cortex-A7) |
| Kernel | Linux 4.9.118 |
| Bluetooth MAC | 14:85:54:03:1F:B7 |
| WiFi SSID | MAYTON_Pro2-3C48 |

---

## Ruled Out (Not Vulnerable)

| Attack Vector | Result | Evidence |
|---------------|--------|----------|
| HFP AT command injection | **RULED OUT** | 344 payloads tested, 0 crashes |
| btapp recv() buffer overflow | **RULED OUT** | All callers allocate 0xffff buffers via g_malloc |
| CGI command injection | **RULED OUT** | All 7 system() calls use hardcoded strings |
| lylinkapp port 8299 | **INCONCLUSIVE** | Protocol not fully reversed, no crashes observed |

---

## Confirmed Vulnerabilities

### Critical (4)

1. **VULN-001: Bluetooth RFCOMM DoS**
   - Race condition in btapp disconnect timer
   - Crashes entire BT stack, requires power cycle
   - No authentication required
   - PoC: `payloads/bt-dos-poc.py`

2. **VULN-003: Unsigned Firmware Update**
   - HTTP POST to CGI, no auth, no signature verification
   - Magic bytes (0xAA55A55A) + project name (ly2601) only
   - Full RCE via malicious SWU
   - CORS wildcard enables cross-origin exploitation

3. **VULN-004: FEL Mode Access**
   - Hold reset + plug USB = full chip access
   - Read/write SPI flash, enable JTAG
   - Firmware extraction and modification

4. **VULN-007: Pre-Airborne CarPlay SDK**
   - libcarplay.so dated Jan 2024, pre-patch
   - rcpservice lacks stack canary
   - Likely vulnerable to CVE-2025-24132

### High (3)

5. **VULN-002: Unauthenticated Bluetooth**
   - All RFCOMM services open without pairing
   - Enables exploitation of VULN-001

6. **VULN-005: Hardcoded Credentials**
   - Root: `tina`, WiFi: `88888888`
   - Unchanged TinaLinux defaults

7. **VULN-008: Cloud Credential Exposure**
   - Aliyun AccessKeyId in CGI binary
   - Potential vendor infrastructure access

### Medium (2)

8. **VULN-006: Weak Password Hash**
   - DES crypt (13 char, 8 char max password)
   - Crackable in < 1 second

9. **VULN-009: Weak Entropy**
   - /dev/random symlinked to /dev/urandom
   - Weakens all cryptographic operations

---

## Evidence Locations

### On Kali (`/home/nigel/autopro/`)

| Path | Description |
|------|-------------|
| `dump/spinor-full.bin` | Original 16MB firmware dump |
| `dump/spinor-modified.bin` | Modified firmware with backdoor |
| `dump/fs1/` | Extracted rootfs |
| `dump/fs2/` | Extracted /mnt/customer (apps) |
| `dump/fs3/` | Extracted /mnt/backup |
| `scripts/hfp_at_fuzz.py` | HFP fuzzer |
| `scripts/lylink_probe.py` | Protocol probe tool |

### Public Release Paths

| Path | Description |
|------|-------------|
| `NOTES/findingslist.md` | Detailed finding writeups |
| `NOTES/attack-surface.md` | Full attack surface analysis |
| `NOTES/rfcomm-crash-finding.md` | BT DoS root cause analysis |
| `NOTES/leads.md` | Research leads and status |
| `tools/scripts/` | Included research and validation scripts |
| `reports/disclosure/DISCLOSURE-PROPER/` | This disclosure package |

---

## Binary Hashes

| Binary | SHA256 |
|--------|--------|
| btapp | `cd83d7ebe478e1fa72585f3b9ed988a50550eb925bc0eeac2a46b53ab83bea03` |
| spinor-full.bin | `5f36838550eb280ecff3f47c805026f2ef5b8b96f5b940437cdcb78c53faa72c` |

---

## Disclosure Timeline

| Date | Action | Status |
|------|--------|--------|
| 2026-01-11 | Vulnerability discovery | Complete |
| 2026-01-11 | Root cause analysis | Complete |
| 2026-01-12 | Documentation | Complete |
| 2026-01-12 | Disclosure package created | Complete |
| TBD | Vendor identification | Pending |
| TBD | Vendor notification | Pending |
| TBD | CVE submission to MITRE | Pending |
| TBD + 7d | Vendor acknowledgment deadline | - |
| TBD + 90d | Public disclosure deadline | - |

---

## Next Steps

1. [ ] Calculate SHA256 hash of spinor-full.bin
2. [ ] Identify vendor security contact (search Lylink/Liaoyuan)
3. [ ] Send `vendor-security-advisory.md` via email
4. [ ] Submit CVE requests using `cve-submissions.md` templates
5. [ ] Set 7-day acknowledgment reminder
6. [ ] Set 90-day public disclosure reminder
7. [ ] Prepare sanitized PoCs for public release

---

## Contact Information

**Researcher:** [REDACTED]
**Email:** [REDACTED]
**PGP Key:** [REDACTED]
