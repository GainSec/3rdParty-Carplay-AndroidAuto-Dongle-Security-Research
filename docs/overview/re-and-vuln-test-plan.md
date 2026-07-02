# Reverse Engineering & Vulnerability Test Plan (ly2601 CarPlay Adapter)

## Goals
- Identify exploitable issues in update path, network services (HTTP, BT/RFCOMM), and CarPlay/AA stacks without destructive actions.
- Map code paths and configurations that gate OTA/BT/Wi-Fi access; log hashes and evidence per AGENTS policy.
- Produce reproducible PoCs or negative-result coverage where no bug is found; keep STOP-TEST in mind if anything unexpected occurs.
- All testing from the Kali lab box over SSH (`ssh kali`/`ssh kali-root`), CLI-only (curl/httpie/nc/python); no Burp/GUI tooling.

## Targets (priority)
1) `app/rcpservice` (changed between builds) — CarPlay/AA control plane.
2) `app/libcarplay.so`, `app/libriap2.so` (changed between builds) — protocol parsers.
3) `app/btapp`, `app/lylinkapp`, `app/lylink*` — BT/link management.
4) Web/OTA: `ota/www/cgi-bin/index.cgi`, `ota/www/js/cpbox.js`, update handler (`id=upload`, `id=sts`, `id=logcat`, `id=p2p`, `id=set*`).
5) Kernel/uImage (OpenWrt 4.9.118) and `modules/8733bs.ko` Wi-Fi/BT driver.
6) USB host side: AOAv2/MTP/HID/UDISK paths (scripts reference udisk/update), descriptor fuzz via Cynthion if available.
7) AP services: hostapd/udhcpd PSK handling, RSN/PMKID parsing, beacon/probe/assoc robustness, channel switch via `wifi` param.
8) mDNS/SSDP/Bonjour (`mdnsd`, `libdns_sd.so`).
9) Bootenv/persistence: `swu_mode`, `boot_partition`, `ly_boot_mode` handling and rollback.
10) Logging/OSS upload: STS response handling, log upload path/key construction.

## Static RE
- Triage binaries: `file`, `readelf -h -S -d`, `strings`, `rabin2 -zI`, `ldd` (where applicable); log hashes for evidence.
- Diff changed binaries (test vs update): `rcpservice`, `libcarplay.so`, `libriap2.so` — use `radiff2`/`bindiff` to spot patched functions.
- Disassembly/decompile: load targets in Ghidra/IDA; annotate protocol handlers, OTA parsing, auth checks, file I/O, exec/spawn paths.
- Config/script review: `app/*.sh`, `ota/www/cgi-bin/index.cgi`, `ota/www/js/cpbox.js`, `app/system.json`, DHCP/hostapd configs.
- Driver/kernel: inspect `8733bs.ko` strings/symbols; check for known CVEs in 4.9.118 and Realtek/Allwinner modules.

## Dynamic & Fuzz
- HTTP/OTA (CLI only: curl/httpie/wget/nc/python requests):
  - Exercise `id=upload` with malformed SWU, oversized CPIO, wrong magic, path traversal in filenames; vary headers (chunked, long headers, odd verbs) against BusyBox httpd.
  - Hit `id=sts`, `id=logcat`, `id=p2p`, `id=set*` params (model, wifi, func, mic/aud/vid/delay, conn) with fuzzed values and observe behavior/logs.
  - Capture responses and crashes (dmesg/logcat equivalents if exposed).
- BT/RFCOMM:
  - Reuse existing RFCOMM fuzz harness; expand channels if SDP shows more; mutate iAP2/AA frames if possible.
  - Monitor stability via `btmon` and device responsiveness.
  - SDP parsing checks and HFP (ch 7) behavior; pairing/bonding logic abuse.
- Wi-Fi/AP:
  - Probe hostapd/udhcpd robustness (association flood, DHCP option fuzz via Scapy), ensure not impacting lab eth.
  - Check for WPS/P2P modes, PMKID/RSN parsing, beacon/probe flood tolerance; channel switch/DoS via `wifi` param.
- CarPlay/iAP2 parsing:
  - Craft malformed iAP2/CarPlay handshake packets (via USB or BT if feasible) against `libriap2.so`/`libcarplay.so` interfaces; start with coverage-guided harness if export points are clear.
- USB-side:
  - Attempt AOAv2/MTP enumeration; fuzz descriptors/endpoints via Cynthion; test UDISK/update entry points referenced in scripts.
- mDNS/SSDP/Bonjour:
  - Fuzz service announcements/queries; observe `mdnsd`/`libdns_sd.so` behavior for format/length edge cases.
- Kernel/driver:
  - Target 4.9.118 CVEs and `8733bs.ko` frame parsing with crafted Wi-Fi frames/HCI inputs.

## Differential Testing
- Compare behavior test vs update firmware: replay same malformed inputs against both to spot fixed bugs; log deltas.
- Note any crash/lockup only on test build as potential fixed vuln.

## Environment & Instrumentation
- Work under `/home/nigel/autopro`; keep captures/logs there. No deletions of prior evidence.
- Use SSH port forward for HTTP (`ssh -N -L 8080:192.168.1.101:80 <kali>`) to drive Burp/curl.
- Packet capture: `run-wifi-and-bt-capture.sh` (fix stop logic if needed) or `tcpdump -i wlan0 host 192.168.1.101 -w http.pcap`.
- For binary tracing (if possible): `strace -f` on userland processes (once shell access is available), or QEMU-user emulation for offline hooks.

## Evidence & Logging
- Record exact commands, inputs, seeds, and timestamps.
- Save pcaps, btmon logs, fuzz logs, crash dumps under `/home/nigel/autopro/`.
- Track hashes of any modified artifacts or PoCs.

## Exit Criteria
- Either: identified reproducible vulnerability with impact + PoC; or
- Documented negative results with coverage (paths tested, inputs, durations) for HTTP upload, BT RFCOMM channels, and key protocol parsers.
