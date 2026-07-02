# AutoPro CarPlay Control - Offline Deployment

Control MAYTON Pro2 CarPlay dongle from Windows WSL without internet.

## Quick Start

```bash
# 1. Connect Windows to MAYTON_Pro2-3C48 hotspot (pw: 88888888)

# 2. In WSL:
cd ~/autopro-offline
./deploy.sh

# 3. Select Mode 1 (WSL Proxy)
# 4. Open browser: http://localhost:8888
```

## Available Modes

| Mode | Description | Web UI |
|------|-------------|--------|
| 1 - WSL Proxy | cpctl runs locally, connects to dongle | http://localhost:8888 |
| 2 - Device cpctl | cpctl runs on dongle | http://192.168.1.101:8888 |
| 3 - Shim | LD_PRELOAD capture/inject | http://192.168.1.101:8891 |

### Mode 1: WSL Proxy (Recommended)

Best for basic control. No files uploaded to dongle.

```bash
./deploy.sh proxy
# or: ./deploy.sh 1
```

Features:
- Touch simulation (tap, swipe, drag)
- Siri activation
- Media controls (play/pause/skip)
- Phone call controls
- Button simulation (home, back)

### Mode 2: Device cpctl

Runs cpctl directly on the dongle. Use when WSL networking is unreliable.

```bash
./deploy.sh device
```

### Mode 3: Shim Capture

Enables screen/audio capture via LD_PRELOAD. Requires shim built with musl 1.1.24.

```bash
./deploy.sh shim
```

API endpoints (when active):
- `GET /api/status` - Shim status
- `GET /api/frame` - Latest video frame (JPEG)
- `POST /api/touch` - Inject touch events

## Command Line Options

```bash
./deploy.sh [OPTIONS] [MODE]

Options:
  -t, --target IP    Set dongle IP (default: 192.168.1.101)
  -h, --help         Show help

Modes:
  proxy              WSL proxy mode
  device             Device cpctl mode
  shim               Shim capture mode
  restore            Restore normal lylinkapp
  status             Check service status

Examples:
  ./deploy.sh                    # Interactive menu
  ./deploy.sh proxy              # Start proxy directly
  ./deploy.sh -t 10.0.0.1 status # Check status at custom IP
```

## Troubleshooting

### Cannot connect to dongle

1. Ensure Windows WiFi is connected to `MAYTON_Pro2-3C48`
2. Password: `88888888`
3. Verify connectivity: `ping 192.168.1.101`

### cpctl binary won't run

```bash
chmod +x binaries/wsl/cpctl-linux64-static
```

### Web UI not loading

- Mode 1: Check http://localhost:8888/api/info
- Mode 2: Check http://192.168.1.101:8888/api/info

### Shim not loading

The shim requires musl 1.1.24 (device's C library version).

To build shim on Kali:
```bash
# One-time toolchain setup
cd /home/nigel/autopro
git clone https://github.com/richfelker/musl-cross-make.git
cd musl-cross-make

cat > config.mak << 'EOF'
TARGET = arm-linux-musleabihf
OUTPUT = /opt/musl-old
MUSL_VER = 1.1.24
GCC_VER = 9.4.0
BINUTILS_VER = 2.33.1
EOF

make -j$(nproc)
sudo make install

# Build shim
cd /home/nigel/autopro/cpcp-carplay-sink-20260120
/opt/musl-old/bin/arm-linux-musleabihf-gcc -shared -fPIC -Wall -O2 \
    -o carplay_shim.so src/carplay_shim.c -ldl -lpthread
```

## Directory Structure

```
autopro-offline/
├── deploy.sh              # Main deployment script
├── README.md              # This file
├── binaries/
│   ├── wsl/
│   │   └── cpctl-linux64-static   # x86-64 static (961KB)
│   └── dongle/
│       └── cpctl-static-nopie     # ARM32 static (274KB)
├── shim/
│   └── carplay_shim.so    # Pre-built shim (if available)
├── www/
│   ├── index.html
│   ├── css/
│   └── js/
├── scripts/
│   └── cpctl.sh           # Device service script
└── docs/
    ├── cpcp-instructions.md
    └── cpcp-actions-args.md
```

## Network Topology

```
┌──────────────────────────────────────────────┐
│  Windows (connected to MAYTON hotspot)       │
│  ┌────────────────────────────────────────┐  │
│  │  WSL Ubuntu                            │  │
│  │    cpctl-linux64-static (:8888)        │  │
│  │         │                              │  │
│  │         └────────► dongle:8299         │  │
│  └────────────────────────────────────────┘  │
└──────────────────────────────────────────────┘
              │
        WiFi (192.168.1.x)
              │
┌─────────────┴────────────────────────────────┐
│  MAYTON Pro2 Dongle (192.168.1.101)          │
│    lylinkapp (:8299)                         │
│    [optional] cpctl (:8888)                  │
│    [optional] shim (:8891)                   │
└──────────────────────────────────────────────┘
```

## Notes

- Files uploaded to `/tmp/` are lost on dongle reboot
- For persistence, use `/mnt/UDISK/` (~832KB available)
- Use Mode 4 (Restore) to return dongle to normal operation
