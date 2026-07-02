# cpcp Deployment Guide

CarPlay Control via libcarplay.so (Direct Mode)

## Overview

cpcp bypasses lylinkapp entirely and calls libcarplay.so directly via dlopen/dlsym. This gives full control over the CarPlay session without the lylink protocol layer.

**Port:** 8890 (vs 8888 for cpctl)

## Prerequisites

- Device connected to Kali via hotspot (MAYTON_Pro2-3C48)
- SSH access to device as root
- ARM cross-compiler on Kali (already installed)

## Build (on Kali)

```bash
cd ~/autopro/cpcp
make cross      # Cross-compile for ARM
make package    # Create deployment tarball
```

Output: `dist/cpcp.tar.gz` (73KB)

## Deploy

### Option 1: Make target (recommended)

```bash
make deploy DEVICE_IP=192.168.1.101
```

This will:
1. Stop lylinkapp automatically
2. Upload and extract package
3. Show access URL

### Option 2: Manual deployment

```bash
# Upload package
scp dist/cpcp.tar.gz root@192.168.1.101:/tmp/

# On device: stop lylinkapp, extract, start
ssh root@192.168.1.101 "killall lylinkapp; mkdir -p /mnt/UDISK/cpcp && cd /mnt/UDISK/cpcp && tar xzf /tmp/cpcp.tar.gz --strip-components=1 && ./cpcp.sh start"
```

## Service Management

From Kali:
```bash
make start      # Start cpcp (stops lylinkapp)
make stop       # Stop cpcp
make status     # Check status
make logs       # View logs
make restore-lylinkapp  # Return to normal CarPlay
```

Or on device directly:
```bash
/mnt/UDISK/cpcp/cpcp.sh start
/mnt/UDISK/cpcp/cpcp.sh stop
/mnt/UDISK/cpcp/cpcp.sh status
/mnt/UDISK/cpcp/cpcp.sh log
/mnt/UDISK/cpcp/cpcp.sh restore   # Restart lylinkapp
```

## Access

Web interface: `http://192.168.1.101:8890`

## API Endpoints

```bash
# Status
curl http://192.168.1.101:8890/api/status
curl http://192.168.1.101:8890/api/info

# Touch
curl -X POST http://192.168.1.101:8890/api/touch -d '{"x":400,"y":240,"action":"tap"}'
curl -X POST http://192.168.1.101:8890/api/touch -d '{"x":100,"y":100,"action":"down"}'
curl -X POST http://192.168.1.101:8890/api/touch -d '{"x":200,"y":100,"action":"move"}'
curl -X POST http://192.168.1.101:8890/api/touch -d '{"x":200,"y":100,"action":"up"}'

# Siri
curl -X POST http://192.168.1.101:8890/api/siri -d '{"action":"start"}'
curl -X POST http://192.168.1.101:8890/api/siri -d '{"action":"stop"}'

# Media
curl -X POST http://192.168.1.101:8890/api/media -d '{"action":"play"}'
curl -X POST http://192.168.1.101:8890/api/media -d '{"action":"pause"}'
curl -X POST http://192.168.1.101:8890/api/media -d '{"action":"next"}'
curl -X POST http://192.168.1.101:8890/api/media -d '{"action":"prev"}'

# Navigation
curl -X POST http://192.168.1.101:8890/api/nav -d '{"action":"home"}'
curl -X POST http://192.168.1.101:8890/api/nav -d '{"action":"back"}'

# Knob
curl -X POST http://192.168.1.101:8890/api/knob -d '{"direction":1,"clicks":1}'   # Right
curl -X POST http://192.168.1.101:8890/api/knob -d '{"direction":-1,"clicks":1}'  # Left

# Phone
curl -X POST http://192.168.1.101:8890/api/phone -d '{"action":"answer"}'
curl -X POST http://192.168.1.101:8890/api/phone -d '{"action":"hangup"}'

# Session
curl -X POST http://192.168.1.101:8890/api/session -d '{"action":"start"}'
curl -X POST http://192.168.1.101:8890/api/session -d '{"action":"stop"}'
curl -X POST http://192.168.1.101:8890/api/session -d '{"action":"restart"}'
```

## Troubleshooting

### cpcp fails to start

1. Check if lylinkapp is still running:
   ```bash
   ssh root@192.168.1.101 "ps | grep lylinkapp"
   ```
   Kill it if running: `killall lylinkapp`

2. Check if libcarplay.so exists:
   ```bash
   ssh root@192.168.1.101 "ls -la /tmp/spinor/app/libcarplay.so"
   ```

3. Check logs:
   ```bash
   ssh root@192.168.1.101 "cat /tmp/cpcp.log"
   ```

### Session won't start

The library may need specific initialization. Check logs for dlsym failures - some function names may differ from RE analysis.

### Return to normal CarPlay

```bash
make restore-lylinkapp
# or
ssh root@192.168.1.101 "/mnt/UDISK/cpcp/cpcp.sh restore"
```

## Architecture

```
Browser (http://192.168.1.101:8890)
         │
         ▼ HTTP/REST
┌─────────────────────────┐
│  cpcp (port 8890)       │
│  ├── civetweb server    │
│  ├── REST API handlers  │
│  └── libcp_wrapper      │
└─────────────────────────┘
         │
         ▼ dlopen/dlsym
┌─────────────────────────┐
│  libcarplay.so          │
│  (direct function calls)│
└─────────────────────────┘
```

## Files on Device

```
/mnt/UDISK/cpcp/
├── cpcp              # Binary
├── cpcp.sh           # Service script
└── www/
    ├── index.html
    ├── css/cpcp.css
    └── js/cpcp.js
```

## Configuration

Environment variables for cpcp.sh:
- `BT_MAC` - Bluetooth MAC (default: 14:85:54:03:1F:B7)
- `DEVICE_ID` - Device identifier (default: cpcp-device)
- `PORT` - HTTP port (default: 8890)

Example:
```bash
BT_MAC="AA:BB:CC:DD:EE:FF" PORT=9000 ./cpcp.sh start
```
