# ONESHOT: Offline CarPlay Control Deployment

Everything is pre-compiled and ready on winbox WSL. No internet required.

## The ONE Script

```bash
# In WSL on winbox
cd ~/autopro-offline
./deploy.sh
```

## Available Modes

| # | Mode | Command | Web UI |
|---|------|---------|--------|
| 1 | WSL Proxy | `./deploy.sh proxy` | http://localhost:8888 |
| 2 | Device cpctl | `./deploy.sh device` | http://192.168.1.101:8888 |
| 3 | Shim Capture | `./deploy.sh shim` | http://192.168.1.101:8891 |
| **4** | **cpcp (Full)** | **`./deploy.sh cpcp`** | **http://192.168.1.101:8890** |
| 5 | Restore | `./deploy.sh restore` | - |
| 6 | Status | `./deploy.sh status` | - |

## Quick Commands

```bash
# Full cpcp suite (replaces lylinkapp, direct libcarplay.so control)
./deploy.sh cpcp

# Lightweight control via lylinkapp
./deploy.sh device

# WSL proxy (no upload to dongle)
./deploy.sh proxy

# Check what's running
./deploy.sh status

# Restore normal operation
./deploy.sh restore
```

## Prerequisites

1. Connect Windows WiFi to `MAYTON_Pro2-3C48` (password: `88888888`)
2. That's it - everything else is pre-compiled

## Package Contents

```
~/autopro-offline/
├── deploy.sh                        (18K)  - Menu-driven deployment
├── binaries/
│   ├── wsl/cpctl-linux64-static     (939K) - x86-64 for WSL
│   └── dongle/
│       ├── cpctl-static-nopie       (268K) - ARM32 cpctl
│       └── cpcp-dynamic             (159K) - ARM32 cpcp (full)
├── shim/carplay_shim.so             (39K)  - LD_PRELOAD shim
├── www/                             - cpctl web UI
└── www-cpcp/                        - cpcp web UI
```

## Mode Comparison

| Feature | cpctl (1,2) | cpcp (4) | Shim (3) |
|---------|-------------|----------|----------|
| Touch control | ✓ | ✓ | ✓ |
| Siri | ✓ | ✓ | - |
| Media controls | ✓ | ✓ | - |
| Phone controls | ✓ | ✓ | - |
| Screen capture | - | ✓ | ✓ |
| Audio capture | - | ✓ | ✓ |
| Direct libcarplay | - | ✓ | - |
| Keeps lylinkapp | ✓ | - | ✓ |

## Troubleshooting

```bash
# Can't connect?
ping 192.168.1.101

# Check services
./deploy.sh status

# Restore normal operation
./deploy.sh restore
```
