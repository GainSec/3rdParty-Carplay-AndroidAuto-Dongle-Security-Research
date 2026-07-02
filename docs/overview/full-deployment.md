# Offline Deployment: cpcp/cpctl for Windows WSL

Control MAYTON Pro2 CarPlay dongle from Windows WSL without internet.

## Package Summary

| File | Size | Purpose |
|------|------|---------|
| `autopro-offline/deploy.sh` | 14K | Menu-driven deployment script |
| `autopro-offline/README.md` | 5.1K | Quick start guide |
| `scripts/package-offline.sh` | 2.2K | Package assembly script |
| `autopro-offline.tar.gz` | 553K | Complete package tarball |

**Package contents:**
```
autopro-offline/
├── deploy.sh                    (14K)
├── README.md                    (5.1K)
├── binaries/
│   ├── wsl/cpctl-linux64-static (939K)
│   └── dongle/cpctl-static-nopie (268K)
├── www/                         (web UI assets)
├── scripts/cpctl.sh
└── docs/                        (instructions)
```

---

## Step 1: Build Shim on Kali (One-Time Setup)

The shim requires musl 1.1.24 cross-compiler to match the dongle's C library.

```bash
ssh kali
cd /home/nigel/autopro

# Download musl-cross-make
git clone https://github.com/richfelker/musl-cross-make.git
cd musl-cross-make

# Configure for ARM32 with old musl
cat > config.mak << 'EOF'
TARGET = arm-linux-musleabihf
OUTPUT = /opt/musl-old
MUSL_VER = 1.1.24
GCC_VER = 9.4.0
BINUTILS_VER = 2.33.1
EOF

# Build toolchain (15-30 minutes)
make -j$(nproc)
sudo make install

# Verify installation
/opt/musl-old/bin/arm-linux-musleabihf-gcc --version
```

### Build the Shim

```bash
cd /home/nigel/autopro/cpcp-carplay-sink-20260120
/opt/musl-old/bin/arm-linux-musleabihf-gcc -shared -fPIC -Wall -O2 \
    -o carplay_shim.so src/carplay_shim.c -ldl -lpthread

# Verify
file carplay_shim.so
# Should show: ELF 32-bit LSB shared object, ARM, EABI5
```

---

## Step 2: Copy Shim to Package

From macOS:

```bash
scp kali:/home/nigel/autopro/cpcp-carplay-sink-20260120/carplay_shim.so \
    <repo-root>/autopro-offline/shim/
```

---

## Step 3: Re-package and Transfer to Windows

```bash
cd <repo-root>
tar czf autopro-offline.tar.gz autopro-offline/
scp autopro-offline.tar.gz winbox:~/
```

---

## Step 4: Deploy from WSL

### Prerequisites
- Windows connected to `MAYTON_Pro2-3C48` hotspot (password: `88888888`)

### Extract and Run

```bash
# SSH to Windows box, then enter WSL
ssh winbox
wsl

# Extract package
cd ~
tar xzf autopro-offline.tar.gz
cd autopro-offline

# Make executables
chmod +x deploy.sh binaries/wsl/* binaries/dongle/*

# Run deployment
./deploy.sh
```

---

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

Enables screen/audio capture via LD_PRELOAD.

```bash
./deploy.sh shim
```

API endpoints (when active):
- `GET /api/status` - Shim status
- `GET /api/frame` - Latest video frame (JPEG)
- `POST /api/touch` - Inject touch events

---

## Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                      Windows Box (winbox)                        │
│  ┌───────────────────────────────────────────────────────────┐  │
│  │                        WSL (Ubuntu)                        │  │
│  │                                                            │  │
│  │   cpctl-linux64-static ──────┐                             │  │
│  │   (runs locally on :8888)    │                             │  │
│  │                              │    TCP :8299                │  │
│  │   Web Browser ───────────────┼──────────────────┐          │  │
│  │   http://localhost:8888      │                  │          │  │
│  └──────────────────────────────┼──────────────────┼──────────┘  │
└─────────────────────────────────┼──────────────────┼─────────────┘
                                  │                  │
                           WiFi (192.168.1.101)      │
                                  │                  │
┌─────────────────────────────────┼──────────────────┼─────────────┐
│                    MAYTON Pro2 Dongle              │             │
│                                                    ▼             │
│   lylinkapp (:8299) ◄──────────────────────────────┘             │
│       │                                                          │
│       ▼                                                          │
│   libcarplay.so (or carplay_shim.so)                             │
│                                                                  │
│   Optional: cpctl (:8888) - for direct control                   │
│   Optional: shim (:8891) - for capture/injection                 │
└──────────────────────────────────────────────────────────────────┘
```

---

## Command Line Reference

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

---

## Verification

### After Mode 1 (WSL Proxy):
```bash
curl http://localhost:8888/api/info
# Open browser: http://localhost:8888
```

### After Mode 2 (Device cpctl):
```bash
curl http://192.168.1.101:8888/api/info
```

### After Mode 3 (Shim):
```bash
curl http://192.168.1.101:8891/api/status
# Should return JSON with shim:true
```

---

## Troubleshooting

### Cannot connect to dongle
1. Ensure Windows WiFi is connected to `MAYTON_Pro2-3C48`
2. Password: `88888888`
3. Verify: `ping 192.168.1.101`

### cpctl binary won't run
```bash
chmod +x binaries/wsl/cpctl-linux64-static
```

### Shim not loading
- Ensure shim was built with musl 1.1.24 toolchain
- Check: `file shim/carplay_shim.so` should show ARM 32-bit

### Restore normal operation
```bash
./deploy.sh restore
```

---

## Notes

- Files uploaded to `/tmp/` are lost on dongle reboot
- For persistence, modify deploy.sh to use `/mnt/UDISK/` (~832KB available)
- Use Mode 4 (Restore) to return dongle to normal operation
