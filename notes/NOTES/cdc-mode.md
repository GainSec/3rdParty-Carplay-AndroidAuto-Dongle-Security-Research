# CDC ACM / A2A USB Mode Analysis

## Triggering the Mode

**Method:** After device boots normally, hold reset button for 10 seconds

**Result:** Device enters Android Auto Accessory (A2A) mode with CDC ACM serial interface

## USB Device Information

```
Bus 001 Device 037: ID 0525:a4a7 Netchip Technology, Inc. Linux-USB Serial Gadget (CDC ACM mode)

idVendor:      0x0525 (Netchip Technology)
idProduct:     0xa4a7 (Linux-USB Serial Gadget)
bcdDevice:     3.10
Manufacturer:  liaoyuan
Product:       A2A
SerialNumber:  LY0123456789
```

## USB Descriptor Details

```
Configuration 1: 500mA Bus Powered
  iConfiguration: "PTP"

  Interface 0: CDC Communication (Abstract Modem)
    Protocol: AT-commands (v.25ter)
    Endpoint 0x83: Interrupt IN (10 bytes)

  Interface 1: CDC Data
    Endpoint 0x81: Bulk IN (512 bytes)
    Endpoint 0x01: Bulk OUT (512 bytes)
```

## Serial Interface Behavior

**Device:** `/dev/ttyACM0`
**Baud:** 115200 (doesn't matter - USB CDC)

### Output Format

The device broadcasts a fixed 96-byte status packet repeatedly (~1 per second):

```
Offset  Content
0x00    "UUUU" (magic header)
0x04    Device name (16 bytes, null-padded): "MAYTON_Pro2-3C48"
0x14    BT MAC (12 bytes): "148554031FB7"
0x20    Firmware version (16 bytes): "24010615.2601.1"
0x30    WiFi MAC (12 bytes): "148554031fb6"
0x3C    Unknown flags (12 bytes): 01 00 00 00 01 00 00 00 ef 0c 00 00
```

### Input Behavior

**One-way broadcast only.** Device does not respond to:
- AT commands (AT, ATI, AT+DEBUG, etc.)
- Shell commands (sh, help, login, etc.)
- Binary data
- Any input whatsoever

## Hidden USB Vendor Commands

### Working Vendor Control Transfers

**Full scan performed on iPhone-passthrough mode (05ac:12a8):**

170+ OUT requests accepted:
```
0x00, 0x02, 0x09-0x14, 0x1a, 0x1c-0x1d, 0x28-0x29, 0x2c-0x2d, 0x34-0x35,
0x3a, 0x40, 0x46-0x48, 0x4a, 0x51-0x5c, 0x5e-0x7f, 0x80-0x94, 0x97,
0x99-0xa1, 0xa3-0xa6, 0xa8-0xb4, 0xb6-0xbf, 0xc0-0xc2, 0xc4-0xc7,
0xc9, 0xcb-0xcc, 0xce-0xd8, 0xda-0xe4, 0xe6-0xeb, 0xed-0xee,
0xf0-0xf6, 0xf8, 0xfa-0xfc, 0xfe-0xff
```

IN requests with data:
| Request | Type | Response | Notes |
|---------|------|----------|-------|
| 0x53 | IN | `01000000` | Status/version? Returns same for all wValue/wIndex |

**Note:** Sending vendor OUT commands caused USB re-enumeration and mode switching. One command triggered switch to config 4 (USB Ethernet mode).

### Android Open Accessory (AOA) Protocol

Device supports AOA v2:

```python
# Get protocol version
ctrl_transfer(0xC0, 51, 0, 0, 2)  # Returns: 0x0200 (v2)

# Send accessory strings (all accepted)
ctrl_transfer(0x40, 52, 0, 0, b"manufacturer\x00")  # idx 0
ctrl_transfer(0x40, 52, 0, 1, b"model\x00")         # idx 1
ctrl_transfer(0x40, 52, 0, 2, b"description\x00")   # idx 2
ctrl_transfer(0x40, 52, 0, 3, b"version\x00")       # idx 3
ctrl_transfer(0x40, 52, 0, 4, b"uri\x00")           # idx 4
ctrl_transfer(0x40, 52, 0, 5, b"serial\x00")        # idx 5

# Start accessory mode (causes USB re-enumeration)
ctrl_transfer(0x40, 53, 0, 0, None)
```

Sending AOA start causes USB disconnect/reconnect but device stays in same A2A mode.

## USB Gadget ConfigFS Structure (from firmware)

Device has multiple USB configurations available:

```
/sys/kernel/config/usb_gadget/g1/
├── configs/
│   ├── c.1/  (A2A mode - current)
│   │   ├── accessory.gs2
│   │   └── iphone_ptp.gs0
│   ├── c.2/  (iPhone audio/HID)
│   │   ├── iphone_audio.gs0
│   │   ├── iphone_hid.gs0
│   │   └── pmtp1.1
│   ├── c.3/  (iPhone vendor)
│   │   ├── iphone_ptp.gs0
│   │   ├── iphone_vendor1.gs0
│   │   └── iphonec3.1
│   └── c.4/  (iPhone vendor extended)
│       ├── iphone_ptp.gs0
│       ├── iphone_vendor1.gs0
│       ├── iphone_vendor2.gs0
│       └── iphonec4.1
└── functions/
    ├── accessory.gs2
    ├── iphone_audio.gs0
    ├── iphone_hid.gs0
    ├── iphone_ptp.gs0
    ├── iphone_vendor1.gs0
    ├── iphone_vendor2.gs0
    ├── iphonec3.1
    ├── iphonec4.1
    └── pmtp1.1
```

## Impact on Other Services

When in A2A/CDC mode:

| Service | Status |
|---------|--------|
| WiFi AP (MAYTON_Pro2-3C48) | **Running** (SSID visible, can associate) |
| WiFi IP layer (192.168.1.101) | **DOWN** (ARP incomplete, no ping) |
| HTTP/CGI server | **DOWN** (unreachable) |
| Bluetooth | **Unknown** |
| USB Serial broadcast | **Active** |

## Boot Mode References (from firmware)

The device supports multiple boot modes set via `LY_BOOT_MODE`:

```bash
# From lyLink.sh / lyLoadModule.sh
if [ $LY_BOOT_MODE == 'adb' ]; then
    export WORKDIR=/mnt/UDISK/app
elif [ $LY_BOOT_MODE == 'update' ]; then
    export WORKDIR=/mnt/backup/app
else
    export WORKDIR=/mnt/customer/app
fi
```

CGI supports setting connection mode:
- `id=set&conn=aoa` - Normal AOA mode
- `id=set&conn=adb` - ADB mode (needs verification)

## Security Implications

1. **Information Disclosure:** Serial broadcast leaks device name, firmware version, BT MAC, WiFi MAC
2. **No Authentication:** USB interface requires no auth to read device info
3. **Potential Debug Access:** ADB mode reference in firmware - may provide shell if triggerable
4. **Service Disruption:** Entering this mode disables WiFi IP layer / HTTP services

## USB Fuzzing Notes

**Caution:** Sending vendor OUT commands can cause:
- USB re-enumeration
- Config switches (1→2→3→4)
- Device crash/hang (lsusb blocks, device disappears)

Specific effects observed:
- Bulk scanning 170+ vendor OUT commands triggered HID driver binding (`hidraw0` created)
- Further commands caused device to disappear from USB bus
- May require power cycle to recover

## TODO

- [ ] Test if `id=set&conn=adb` via CGI enables actual ADB
- [ ] Find method to switch USB configs (c.1 → c.2/c.3/c.4) reliably
- [ ] Narrow down which specific vendor command(s) cause crashes
- [ ] Investigate vendor requests 0x40, 0x51 functionality
- [x] **DONE**: Reset button modes confirmed (after boot hold 10s = CDC, hold during plug = FEL)
- [ ] Test Bluetooth availability while in CDC mode
- [ ] Test config switching effects on WiFi/HTTP availability
- [x] **DONE**: Dump full SPI flash via FEL mode (16MB obtained)
- [x] **DONE**: Extract and analyze firmware filesystems
- [x] **DONE**: Enable JTAG via xfel
- [ ] Locate JTAG pins on PCB for hardware debugging
- [ ] Patch firmware to auto-enable ADB and reflash via FEL

## iPhone Passthrough Mode (05ac:12a8)

When an iPhone is connected, device presents as Apple iPhone with 4 USB configurations:

```
Config 1: PTP (1 interface)
  - Picture Transfer Protocol only

Config 2: iPod USB Interface (3 interfaces)
  - Audio interface (microphone input)

Config 3: PTP + Apple Mobile Device (2 interfaces)
  - PTP + vendor-specific

Config 4: PTP + Apple Mobile Device + Apple USB Ethernet (3 interfaces)
  - Includes USB Ethernet interface
  - cdc_ncm/ipheth drivers fail to bind (incomplete implementation)
```

### USB Ethernet Binding Failure

```
ipheth 1-2:4.2: ipheth_get_macaddr: usb_control_msg: -32
ipheth 1-2:4.2: probe with driver ipheth failed with error -32
cdc_ncm 1-2:4.2: CDC Union missing and no IAD found
cdc_ncm 1-2:4.2: bind() failure
```

The adapter exposes iPhone-like USB descriptors but doesn't fully implement the Ethernet protocol. Config 4 advertises USB Ethernet but the CDC Union descriptor is missing.

## Mode Switching Summary

| Trigger | Mode | USB VID:PID | Features |
|---------|------|-------------|----------|
| Normal boot | iPhone passthrough | 05ac:12a8 | WiFi AP, HTTP, BT |
| Normal boot, then hold reset 10s | A2A/CDC ACM | 0525:a4a7 | Serial broadcast only |
| Vendor command? | Config 4 | 05ac:12a8 | USB Ethernet (broken) |
| Hold reset + plug in USB | FEL mode | 1f3a:efe8 | Low-level chip access |

## FEL Mode (Allwinner Boot ROM)

**Trigger:** Hold reset button while plugging in USB cable.

### Device Information
```
AWUSBFEX ID=0x00181700(V831) dflag=0x44 dlength=0x08 scratchpad=0x00027e00
SoC ID: 72800000:9c004804:01028400:404d168e
```

### Capabilities (via xfel tool)
- Read/write memory
- Dump SPI NOR flash
- Execute code
- Enable JTAG
- Reset device

### Flash Dump
```bash
xfel spinor  # Detects: 'SFDP' 16MB SPI NOR flash
xfel spinor read 0 16777216 spinor-full.bin
```

## Firmware Analysis (from SPI dump)

### Flash Layout
| Offset | Size | Contents |
|--------|------|----------|
| 0x000000 | ~376KB | Boot0 (eGON.BT0), U-Boot, DTB |
| 0x45C00 | 67KB | Device Tree Blob |
| 0x5C000 | - | GPT partition table |
| 0x4A0000 | 3MB | SquashFS #1 - rootfs |
| 0x7A0000 | 4.5MB | SquashFS #2 - /mnt/customer (apps) |
| 0xC20000 | 1.2MB | SquashFS #3 - /mnt/backup |

### Extracted Credentials & Secrets
```
# /etc/shadow - root:tina
root:91rMiZzGliXHM:1:0:99999:7:::  # password = tina

# Default WiFi password
wpa_passphrase=88888888

# Hardcoded Aliyun credentials (in index.cgi)
AccessKeyId: LTAI5tPPbTZ5JjXvbGWnHe6g
RoleArn: acs:ram::1869969722566981:role/ramosstest
```

### Key Binaries
| Binary | Size | Purpose |
|--------|------|---------|
| btapp | 785KB | Bluetooth application |
| lylinkapp | 107KB | Main link management |
| rcpservice | 507KB | CarPlay service |
| adbd | 103KB | ADB daemon (built-in) |
| index.cgi | 26KB | Web CGI interface |

### ADB Mode
```bash
# Built-in ADB can be enabled via:
/sbin/adb.sh  # Runs: setusbconfig adb && adbd

# Boot modes (LY_BOOT_MODE):
# - 'adb'    -> uses /mnt/UDISK/app
# - 'update' -> uses /mnt/backup/app
# - default  -> uses /mnt/customer/app
```

## Files

- Test scripts: `/home/nigel/autopro/` (on Kali)
- Firmware dump: `/home/nigel/autopro/dump/spinor-full.bin`
- Extracted rootfs: `/home/nigel/autopro/dump/fs1/`
- Extracted apps: `/home/nigel/autopro/dump/fs2/`
- Extracted backup: `/home/nigel/autopro/dump/fs3/`
