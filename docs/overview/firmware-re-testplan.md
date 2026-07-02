# Firmware RE & Test Plan — ly2601 SWUpdate Bundles

- **Targets**: `Possible-FIrmware/test.img` (sha256 `ef293795ce2df597267cdcbf7e8ca41e925c56ed11288e5fa476848d2753bb8c`), `Possible-FIrmware/update.img` (sha256 `e3c2004dd6a8c267f00a5df06bb7d793a0af75a9295b000150c22826284c009a`). Scope excludes BACKUP/2761 except as sanity comparator.
- **Objective**: enumerate attack surface and validate update chain integrity for ly2601 CarPlay adapter firmware; document findings in `NOTES/findingslist.md`, PoCs in `NOTES/reqs/`, leads in `NOTES/leads.md`.
- **Safety**: no destructive writes; preserve originals read-only; use `STOP-TEST` if unexpected behavior. Run locally (network restricted unless explicitly required); avoid package installs.

## Phase 0 — Prep and Evidence
- Freeze originals read-only; capture sha256 for bundles and extracted `sw-description`, `kernel`, `customer`.
- Extract (`tail -c +46 *.img | cpio -idmv`); log commands/tool versions. Unsquash `customer` into separate read-only trees; keep extraction logs.
- Tooling on hand: `binwalk`, `7z`, `strings`, `rabin2`, `readelf`, `objdump`, `sha256sum`, `hexdump`; optional `qemu-arm-static`, `strace`/`ltrace`, `gdb-multiarch`, `afl++`/`honggfuzz`.
- Run `python3 SCRIPTS/collect_refs.py` before any output sync.

## Phase 1 — Package Container Review
- Inspect SWUpdate headers: 45-byte header, magic, `ly_project_name`, version `0.1.0`, `stable` graph, device paths, bootenv mutations (`swu_mode`, `boot_partition`, `ly_boot_mode`).
- Confirm images list only `kernel` and `customer`; note absence of recovery/boot0 and any signature/metadata blocks.
- Validate CPIO integrity, sizes, and layout consistency between test and update bundles.

## Phase 2 — Kernel Audit
- Run `file`, `readelf -h/-S`, `objdump -x`, `strings` on uImage; pull embedded config if present.
- Hardening review: RELRO, NX, PIE, stack protector; load/entry addresses and compression flags.
- Driver inventory: map modules (`modules/8733bs.ko`, others), firmware blobs; check modinfo, exported symbols, ioctl surfaces.
- Hash-compare kernels (OpenWrt 4.9.118) test vs update to spot deltas.

## Phase 3 — Rootfs Static (SquashFS)
- Full inventory and hashes; diff test vs update to isolate changed binaries (`rcpservice`, `libcarplay.so`, `libriap2.so` expected).
- Secrets/URLs sweep: `rg -i 'pass|token|secret|aliyun|oss|http://'`; review configs (`ota/www`, `app/*.sh`, `app/system.json`, hostapd/udhcpd, mDNS).
- Binary inspection: `rabin2 -I/-zz`, `strings` on `rcpservice`, `lylink*`, `btapp`, `libcarplay.so`, `libriap2.so`, `libiap.so` for IPC endpoints, update URLs, certs.
- Script review: `lyUpdate.sh`, `check_udisk.sh`, `lyLoadModule.sh` for injection/permissions.
- Web assets: `index.html`, `js/cpbox.js`, `cgi-bin/index.cgi` for auth, CSRF, upload validation, version gating, OSS STS handling, offline logic; verify `app/system.json` middle field `2601` drives OSS path.

## Phase 4 — OTA/Update Path
- Trace cpbox.js: bucket/region selection, STS (`id=sts`), version.json fetch, retry/offline behavior, TLS/pinning gaps.
- Server `index.cgi`: map handlers `id=upload|host|logcat|sts`; check auth, size/MIME bounds, path traversal, temp file handling, command execution, bootenv writes.
- Exercise unsigned/modified SWUpdate uploads to confirm enforcement; observe bootenv transitions (`upgrade_kernel` writes to `/dev/by-name/boot` and `/dev/by-name/customer`; `upgrade_usr` cleanup).

## Phase 5 — Network/Service Surface
- Enumerate listeners/configs: hostapd, udhcpd, mdnsd, lylink IPC, sockets from `rcpservice`/`btapp`.
- Inspect advertised mDNS/SSDP records for injection/path traversal.
- Map WLAN defaults (SSID, passphrase, encryption), DHCP ranges, firewall/iptables defaults.

## Phase 6 — Differential Deep-Dive
- Hash/diff all files; focus on changed binaries. Use `rabin2 -zz`, `strings`, `binwalk -E`, and symbol comparisons to locate new code paths or patches.
- Verify unchanged assets (`cpbox.js`, `index.cgi`, `btapp`, `8733bs.ko`) to highlight regression risk and reuse in exploit paths.

## Phase 7 — Dynamic (Non-Destructive)
- Mount SquashFS read-only; optional ARM chroot with `qemu-arm-static`; mock `/dev/by-name/*` to trap writes.
- Run `index.cgi` under busybox httpd/lighttpd with CGI env; drive endpoints via `curl`/browser; capture `strace -f -o logs/...`.
- Exercise update flow with benign SWUpdate bundle; watch bootenv writes, temp file paths, permission checks.
- Monitor file writes (`inotifywait`, `strace`), network calls, stdout/stderr; capture logs as evidence.

## Phase 8 — Fuzzing/Robustness
- Build harnesses for CGI upload/query parsing and `rcpservice`/lylink IPC parsers; fuzz with AFL++/honggfuzz using legit corpus.
- Mutate SWUpdate headers (short/invalid magic/truncated CPIO) to stress parsers; log crashes and repro payloads.
- Fuzz OSS STS responses and version.json parsing in JS via local server to test error handling.

## Phase 9 — Crypto/Signing
- Check for SWUpdate signature blocks and certificate validation; search rootfs for certs/keys; inspect SSL verification and pinning in HTTP clients.
- Assess OTA transport security (HTTP vs HTTPS) and STS token scope/privileges.

## Phase 10 — Coverage & Reporting
- Record tool versions, commands, hashes; maintain negative-result matrix (functions/endpoints, inputs, iterations).
- Store PoCs/logs/repros in `NOTES/reqs/`; cite with hashes in `NOTES/findingslist.md`. Add exploratory leads to `NOTES/leads.md`.
