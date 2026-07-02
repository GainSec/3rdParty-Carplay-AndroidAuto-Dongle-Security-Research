# CarPlay Stack Overview (ly2601 / V831)

## Provenance
- Source image: `firmware-dump/spinor-full.bin` (Allwinner V831, 16MB SPI NOR).
- Partition offsets: rootfs @ `0x4A0000` (3MB), customer @ `0x7A0000` (4.5MB), backup @ `0xC20000` (~1.2MB).
- Extracted customer SquashFS via `7z x part-customer.sqsh` into `/tmp/spinor/`.
- App version from `system.json`: `24010615.2601.1` (matches update build).

## CarPlay Components (customer SquashFS → `/mnt/customer/app/`)
- `rcpservice` (507,216 bytes): CarPlay/iAP2 daemon (ARM/musl, stripped, no PIE/canary per prior assessment).
- `lylinkapp` (107,448 bytes): Control/orchestration; drives CarPlay session state, uses `/tmp/lyrcpok`, `iap-cli`.
- `ly_testcp` (73,380 bytes): Helper started alongside `rcpservice`.
- Libraries: `libcarplay.so` (2.3MB), `librcarplay.so` (487KB), `libriap2.so` (145KB), `libiap.so`, `liblylink*` (pcm/server/ui/mw/x264), `libx264.so.159`, `libswresample.so.3`, `libavutil.so.56`, `libdns_sd.so`, `liblog.so`.
- Assets/config: `logo/`, `my.ttf`, `system.json` (appver), `udhcpd-cp.conf`, `lyhostapd`, `lyUpdate.sh`, `update`, `update_kill_service.sh`.

## Runtime Bring-up (`app/lyLink.sh`)
- Selects WORKDIR (`/mnt/customer/app` by default; `/mnt/UDISK/app` for `adb`; `/mnt/backup/app` for `update` mode).
- Stages CarPlay libs/binaries to `/tmp/app/`, sets `LD_LIBRARY_PATH`/`PATH`.
- Resets USB gadget (`/bin/setusbconfig none` if present).
- Starts `mdnsd`, `ly_testcp`, then `rcpservice` (nice -9) and `lylinkapp` (nice -15).
- Invokes `lyUpdate.sh` and `lyLoadModule.sh` (Wi-Fi + hostapd/udhcpd for CarPlay AP).

## Network/USB Exposure (from firmware + prior runtime observation)
- CarPlay TCP listeners served by `rcpservice`: 50721 and 38185–38302 (iAP2/accessory ports).
- Wi-Fi AP: `MAYTON_Pro2-3C48` WPA2 PSK `88888888`, static 192.168.1.101/24 (`lyLoadModule.sh`).
- USB gadget configs include Apple VID:PID 05ac:12a8 (`iphonec3.1`/`iphonec4.1`); `/dev/iap` HID endpoint referenced in `rcpservice` strings.

## Storage & Persistence
- Authoritative copies in customer SquashFS (`/mnt/customer/app/`) and backup SquashFS (`/mnt/backup/app/`).
- Runtime copies live in `/tmp/app/` each boot.
- Firmware bundle originals: `Possible-FIrmware/{test,update}.img` (SWUpdate, project `ly2601`); carve at offsets above matches extracted contents.

## Validation Notes
- Files/versions above are from direct extraction of `firmware-dump/spinor-full.bin` (Jan 06 2024 timestamps on binaries/libs).
- Layout and component list match prior documentation in `README.md` and `NOTES/attack-surface.md` (no deviations observed).
