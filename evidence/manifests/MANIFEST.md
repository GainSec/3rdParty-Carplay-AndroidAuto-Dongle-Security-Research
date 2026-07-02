# Evidence Manifest

**Project:** MAYTON Pro2 Security Research
**Date Collected:** 2026-01-12
**Source:** Kali Linux lab environment (`/home/nigel/autopro/`)
**Total Size:** ~68 MB

---

## Firmware Files (`dump/`)

| File | Size | SHA256 |
|------|------|--------|
| spinor-full.bin | 16 MB | `5f36838550eb280ecff3f47c805026f2ef5b8b96f5b940437cdcb78c53faa72c` |
| spinor-modified.bin | 16 MB | `d7cda82a1d6c3178856dd1fc3239300a843ba87164d67a3d26ccffa7c8cbb2a7` |
| squashfs1.bin | 3 MB | Rootfs image |
| squashfs2.bin | 4.5 MB | /mnt/customer image |
| squashfs3.bin | 3.9 MB | /mnt/backup image |
| gpt.bin | 34 KB | GPT partition table |
| fs1/ | ~8 MB | Extracted rootfs (397 files) |
| fs2/ | ~10 MB | Extracted /mnt/customer (70 files) |
| fs3/ | ~3 MB | Extracted /mnt/backup (22 files) |

---

## Evidence Files Included

### Binaries (`binaries/`)

Key executables extracted from firmware for static analysis:

| File | Size | Description |
|------|------|-------------|
| btapp | 785 KB | Bluetooth daemon (BlueZ 5.63 fork) |
| rcpservice | 507 KB | CarPlay service (AirPlay SDK) |
| lylinkapp | 107 KB | Main link management application |
| index.cgi | 26 KB | Web CGI interface |

### Configuration Files (`configs/`)

| File | Description |
|------|-------------|
| shadow | /etc/shadow - contains root password hash |
| passwd | /etc/passwd - user accounts |
| hostapd.conf | WiFi AP configuration (SSID, PSK) |
| system.json | Firmware version info |
| ly_boot.sh | Main boot script |
| lyLink.sh | Application startup script |
| lyLoadModule.sh | WiFi/module loader script |

### Scripts (`scripts/`)

Research and testing tools:

| File | Description |
|------|-------------|
| hfp_at_fuzz.py | HFP AT command fuzzer |
| hfp_at_fuzz_cli.py | CLI version of HFP fuzzer |
| lylink_probe.py | Port 8299 protocol probe tool |

### Payload Files (`payload/`)

Proof of concept materials:

| File | Description |
|------|-------------|
| shell.swu | SWU package template |
| shell-plain.swu | Plain SWU package |
| start_telnetd.sh | Telnet enabler script |
| sw-description | SWUpdate description file |

### Logs and Outputs (Root Directory)

Fuzzing logs and enumeration outputs:

| File | Description |
|------|-------------|
| btmon.log | Bluetooth monitor capture |
| btmon-fuzz-v2.log | BTmon during fuzzing |
| rfcomm-fuzz*.log | RFCOMM fuzzing outputs |
| rfcomm-hfp-*.log | HFP-specific fuzzing logs |
| bt-fuzz.log | General BT fuzzing log |
| sdp.txt | SDP service enumeration |
| gatt-*.txt | GATT enumeration outputs |
| lan-*.txt | Network scan results |

### Dump Files (`dump/`)

| File | Description |
|------|-------------|
| fs1-modified.squashfs | Modified rootfs with backdoor |
| hash.txt | Password hash extract |
| index.cgi.asm | CGI disassembly snippet |
| index.cgi.xxd | CGI hexdump |

---

## Python Scripts (Root Level)

| File | Description |
|------|-------------|
| rfcomm-fuzz.py | Basic RFCOMM fuzzer |
| rfcomm-fuzz-v2.py | Improved RFCOMM fuzzer |
| rfcomm-hfp-fuzz.py | HFP-targeted fuzzer |
| rfcomm_fuzz.py | Alternative fuzzer implementation |
| bt-unauth-check.py | BT authentication checker |
| extract_recv.py | recv() analysis helper |

## Shell Scripts (Root Level)

| File | Description |
|------|-------------|
| connect-mayton.sh | Device connection helper |
| gatt-enum.sh | GATT enumeration script |
| rfcomm-capture.sh | RFCOMM capture script |
| run-wifi-and-bt-capture.sh | Combined capture script |
| autoprotest2.sh | Automated test script |

---

## Hash Verification

All file hashes are recorded in `SHA256SUMS.txt`. Verify with:

```bash
cd evidence/
shasum -a 256 -c SHA256SUMS.txt
```

---

## Notes

1. All firmware dumps and extracted filesystems are included locally
2. All tools and scripts needed for reproduction are included
3. Binary analysis can be performed on included executables
4. Original evidence also preserved on Kali at `/home/nigel/autopro/`
