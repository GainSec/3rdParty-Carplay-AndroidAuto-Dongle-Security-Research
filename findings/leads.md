## Leads
- `ota/www/cgi-bin/index.cgi` contains hardcoded Aliyun STS params including `AccessKeyId=LTAI5tPPbTZ5JjXvbGWnHe6g`, `RoleArn=acs:ram::1869969722566981:role/ramosstest`, `RoleSessionName=user01`, and signing strings; investigate if full AccessKeySecret is embedded or derivable and whether the device can be tricked to issue usable STS creds.
- ~~Update CGI is CORS-wide open~~ **CONFIRMED CRITICAL (FINDING-007)**: CGI upload writes to `/tmp/update.img` with NO authentication. `/sbin/update` daemon monitors this file and only validates magic (`0xAA55A55A`) + project name (`ly2601`). **swupdate runs WITHOUT signature verification** (-k flag not used). Full RCE via malicious SWU confirmed possible.
- ~~CGI offers `id=logcat` path piping `dmesg`/`logcat` through gzip and allows `id=p2p` to start `p2p.sh`; could be command injection risk if parameters are unsanitized.~~ **RULED OUT**: Exhaustive static RE shows ALL 7 system() calls use hardcoded strings. No user input flows into shell commands. Parameters used only for JSON formatting and memcmp comparisons.
- Strings reference `/tmp/lyHidDes.bin` and `(cat /tmp/lyHidDes.bin && echo ly20211110 && dmesg && logcat ...)` for log capture; potential leak of HID descriptor or abuse vector if attacker can write that file.
- Hostapd/UDHCP configs and UDISK handling: strings show `rm -rf /mnt/UDISK/* /mnt/UDISK/.*` during reset; scripts reference `ap.sh stop`, `p2p.sh start`, `lyhostapd`, `lylinkapp`—map exact commands/configs for Wi-Fi/USB attack surface.
- `lyLoadModule.sh` brings up wlan0 at 192.168.1.101/24, symlinks `/dev/random` → `/dev/urandom`, runs `udhcpd` using leases stored on `/mnt/UDISK/dnsmasq.leases`, and starts `lyhostapd` without a bundled hostapd config (expects `/etc/wifi/hostapd`); confirm AP defaults (SSID/PSK/WPA state) and whether they are user-controlled or open.
- Hardening gaps: `app/rcpservice` lacks stack canary/RELRO (NX only); `ota/www/cgi-bin/index.cgi` has no RELRO and minimal hardening. Favor memory-corruption payload development paths here.
- Update deltas: only `libcarplay.so`, `libiap.so`, `librcarplay.so`, `libriap2.so`, `lyLink.sh` (adds `touch /tmp/ly_no_hugps`), `lylinkapp`, `rcpservice`, `system.json` changed test→update. Focus diffing these for vulns/regressions and to detect any attempted patches.
- `cpbox.js` fetches firmware/version from Alibaba OSS bucket derived from middle `appver` field (e.g., `/2601/`) with no TLS pinning/auth; STS tokens from `id=sts` likely drive OSS access. Assess if attacker can point to hostile `version.json`/SWU and trigger arbitrary update.
- `app/btapp` handles RFCOMM/HFP and is vulnerable to DoS via malformed payloads (see FINDING-001). ~~recv() at 0x85eac uses 0xffff size into caller-provided buffer~~ **RULED OUT (2026-01-11)**: Full call chain traced - all callers allocate 0xffff buffers via g_malloc before calling recv(). No overflow. See `recv-overflow-analysis.md` for details. Test harness was a simulation that didn't match actual code.
- ~~HFP AT command parser accepts garbage before valid commands; test for format string bugs (`%n`, `%s`) and integer overflows in numeric parameters~~ **RULED OUT (2026-01-11)**: HFP AT fuzzing campaign (344 payloads) found NO crashes. Format strings (`%n`, `%s`), buffer overflows (64-4096 bytes), and integer overflows all timeout with no response. Parser appears minimal - responds `AT+BRSF=0` to ANY basic AT command. See `hfp-at-fuzz-testplan.md` and logs at `/tmp/hfp_full_fuzz.log` on Kali.
- **CDC/A2A USB Mode** (see cdc-mode.md): Hold reset 10s to enter. Exposes USB 0525:a4a7 with serial broadcast of device info (MAC, firmware). Supports AOA v2 and hidden vendor commands (0x40, 0x51, 0x53). Disables WiFi IP layer. Firmware references `conn=adb` mode—investigate if ADB shell accessible.
- **rcpservice lacks stack canary** (2026-01-12): Static analysis shows rcpservice compiled without -fstack-protector. Combined with lack of PIE, any buffer overflow is directly exploitable. libcarplay.so dated Jan 2024 - predates Airborne patches.
- **ADB enable via U-Boot**: `fw_setenv ly_boot_mode adb && reboot` enables ADB USB mode. Alternative: run `/sbin/adb.sh` from existing shell.
- **Weak entropy**: Device runs `ln -s /dev/urandom /dev/random` - all crypto using /dev/random gets weak PRNG instead.

## FEL Mode & Firmware Analysis (2026-01-11)

- **FEL Mode Access** (see FINDING-004): Device enters Allwinner FEL boot ROM mode (1f3a:efe8) after USB crash + power cycle. Use `xfel` tool for full chip access. V831 SoC confirmed.
- **Full firmware dumped** via `xfel spinor read 0 16777216 spinor-full.bin`. Stored at `/home/nigel/autopro/dump/` on Kali. Contains 3 SquashFS partitions at offsets 0x4A0000, 0x7A0000, 0xC20000.
- **JTAG enabled** via `xfel jtag`. Hardware debug interface now accessible if JTAG pins located on PCB.
- **ADB daemon built-in** at `/bin/adbd`. Enable via `/sbin/adb.sh` which runs `setusbconfig adb && adbd`. Test CGI `id=set&conn=adb` when WiFi restored.
- **Firmware modification possible**: `xfel spinor write` can flash modified firmware. Consider patching to auto-enable ADB or add telnetd.
- **U-Boot environment**: Device uses U-Boot. Check for `fw_printenv`/`fw_setenv` to modify boot params without reflashing. `LY_BOOT_MODE` variable controls app directory.
- **CarPlay/iAP libraries** extracted: `libcarplay.so` (2.3MB), `librcarplay.so`, `libiap.so`, `libriap2.so`. Good targets for protocol RE.

## Files on Kali

| Path | Description |
|------|-------------|
| `/home/nigel/autopro/dump/spinor-full.bin` | Full 16MB SPI flash dump |
| `/home/nigel/autopro/dump/fs1/` | Extracted rootfs (busybox-based) |
| `/home/nigel/autopro/dump/fs2/` | Extracted /mnt/customer (apps, OTA) |
| `/home/nigel/autopro/dump/fs3/` | Extracted /mnt/backup |
| `/home/nigel/autopro/dump/squashfs*.bin` | Raw SquashFS images |

## Next Steps

1. ~~**Enable ADB**~~: **DONE** - Via `fw_setenv ly_boot_mode adb && reboot` or `/sbin/adb.sh`
2. ~~**Test CGI vulns**: Boot device normally, connect to WiFi, test cgitestplan.md items~~ **DONE** - See FINDING-007 for confirmed unsigned firmware upload
3. **Build malicious SWU PoC**: Create SWU with magic `0xAA55A55A`, project `ly2601`, and payload (e.g., enable telnetd/ADB)
4. **RE CarPlay libs / Airborne**: Analyze libcarplay.so (dated Jan 2024) for Airborne CVEs (CVE-2025-24252, CVE-2025-24132)
5. ~~**Crack root hash**~~: **DONE** - password is `tina`
6. ~~**Find FEL trigger**~~: **DONE** - Hold reset button while plugging in USB
7. ~~**Exhaustive CGI analysis**~~: **DONE** - No command injection (all system() hardcoded), but unsigned firmware upload confirmed
8. **Fuzz rcpservice**: No stack canary + Airborne-era SDK = high priority target for CarPlay protocol fuzzing
9. ~~**Full enumeration**~~: **DONE** - See attack-surface.md for comprehensive system analysis

## CGI Analysis Summary (2026-01-11)

**Exhaustive static RE of index.cgi completed:**

| Vulnerability | Status | Notes |
|---------------|--------|-------|
| Command injection | **RULED OUT** | All 7 system() calls use hardcoded strings |
| Firmware upload w/o auth | **CONFIRMED** | FINDING-007 - no signature verification |
| STS token exposure | Confirmed | Needs runtime test for OSS access |
| Factory reset w/o auth | Confirmed | `id=set&rst=1` |
| Info disclosure | Confirmed | `id=logcat` leaks logs |
| CORS bypass | Confirmed | `Access-Control-Allow-Origin: *` |

**Key findings:**
- Magic bytes: `0xAA55A55A`
- Project name: `ly2601`
- swupdate invoked without -k (no signature check)
- No .pem/.key/.crt files in firmware
