# Firmware Snapshot (ly2601 CarPlay Adapter)

- Applicable images: `Possible-FIrmware/test.img` (sha256 `ef293795ce2df597267cdcbf7e8ca41e925c56ed11288e5fa476848d2753bb8c`), `Possible-FIrmware/update.img` (sha256 `e3c2004dd6a8c267f00a5df06bb7d793a0af75a9295b000150c22826284c009a`). Both are SWUpdate bundles for project `ly2601` (CarPlay adapter).
- Structure: 45-byte header + CPIO (`sw-description`, `kernel`, `customer`). `kernel` is U-Boot uImage OpenWrt Linux 4.9.118 ARM (uncompressed). `customer` is SquashFS (xz).
- Versions: `app/system.json` → test `23121917.2601.1`, update `24010615.2601.1`. Web UI assets (`ota/www/js/cpbox.js`, `ota/www/cgi-bin/index.cgi`) are identical across both builds.
- Changed binaries between test→update: `app/rcpservice`, `app/libcarplay.so`, `app/libriap2.so`. Unchanged: `app/btapp`, Wi-Fi driver `modules/8733bs.ko`, and most other app files.
- Update flow (`sw-description`): flashes `kernel` to `/dev/by-name/boot`, `customer` to `/dev/by-name/customer`; bootenv `swu_mode` sequence `upgrade_kernel`→`upgrade_usr` then clears `swu_*` and sets `ly_boot_mode=normal`.
- Rootfs layout highlights: `app/` (CarPlay/AA libs, lylink*, hostapd, btapp), `modules/8733bs.ko`, `ota/www/` front-end using weui; `cpbox.js` pulls firmware from Alibaba OSS bucket path keyed by the middle appver field (`2601`).
- Non-applicable: `DiffVersionOfPossibleFirmware/update.img` is an OSS error XML; `2761/` firmware is project `ly2761` (Android bootimg, smaller rootfs) and not for this device.
- Web UI/CGI quirks: `index.cgi?id=host` returns malformed JSON until all numeric fields are set. Setters via `index.cgi?id=set&...` fix it (e.g., `wifi=36` to populate `sig`, `mic=0&vid=0&aud=0&delay=0&conn=aoa`). After setting, `id=host` returns valid JSON and the homepage renders.
