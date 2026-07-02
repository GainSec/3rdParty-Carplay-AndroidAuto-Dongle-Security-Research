# Current Deployment Status

Last tested: 2026-01-21

## Test Results

| Test | Result |
|------|--------|
| Dongle reachable | ✓ |
| lylinkapp running | ✓ |
| cpctl proxy starts | ✓ |
| deploy.sh restore | ✓ |

## What Works Now

```bash
cd ~/autopro-offline
./deploy.sh proxy    # Runs cpctl on WSL → http://localhost:8888
./deploy.sh status   # Check services
./deploy.sh restore  # Restart lylinkapp
```

### Proxy Mode (Recommended)

The proxy mode runs cpctl locally on WSL and connects to lylinkapp on the dongle:

```bash
./deploy.sh proxy
```

Then open: **http://localhost:8888**

Features available:
- Touch simulation (tap, swipe, drag)
- Siri activation
- Media controls (play/pause/skip)
- Phone call controls
- Button simulation (home, back)

## Issue Fixed

The cpctl binaries were compiled with `-DNO_FILES` which prevented civetweb from starting when a document_root was specified. Rebuilt without that flag.

## What Needs More Work

### cpcp Mode (Full Suite)

The cpcp binary looks for libcarplay.so at `/tmp/spinor/app/` but the library is at `/mnt/customer/app/`. Options to fix:

1. Modify cpcp source to use correct path
2. Create symlink on dongle (partially works - symlink exists but resolution is inconsistent)
3. Copy library to expected location (read-only filesystem issue)

### Device Mode

The ARM cpctl binary (`cpctl-static-nopie`) also needs to be rebuilt without the `-DNO_FILES` flag to work on the dongle itself.

## Network Topology

```
┌──────────────────────────────────────────────┐
│  Windows (connected to MAYTON hotspot)       │
│  ┌────────────────────────────────────────┐  │
│  │  WSL Ubuntu                            │  │
│  │    cpctl-linux64-static (:8888)  ✓     │  │
│  │         │                              │  │
│  │         └────────► dongle:8299         │  │
│  └────────────────────────────────────────┘  │
└──────────────────────────────────────────────┘
              │
        WiFi (192.168.1.x)
              │
┌─────────────┴────────────────────────────────┐
│  MAYTON Pro2 Dongle (192.168.1.101)          │
│    lylinkapp (:8299)  ✓                      │
│    Shell (:4444)      ✓                      │
│    cpctl (:8888)      - (use proxy instead)  │
│    cpcp (:8890)       - (needs path fix)     │
│    shim (:8891)       - (not deployed)       │
└──────────────────────────────────────────────┘
```

## Files in Package

```
~/autopro-offline/
├── deploy.sh                        (18K)  ✓ Working
├── binaries/
│   ├── wsl/cpctl-linux64-static     (1.4M) ✓ Fixed & working
│   └── dongle/
│       ├── cpctl-static-nopie       (268K) ✗ Needs rebuild
│       └── cpcp-dynamic             (159K) ✗ Needs path fix
├── shim/carplay_shim.so             (39K)  ✓ Built
├── www/                             ✓ Present
└── www-cpcp/                        ✓ Present
```

## Quick Commands

```bash
# Start proxy (RECOMMENDED)
cd ~/autopro-offline && ./deploy.sh proxy

# Check status
./deploy.sh status

# Restore normal operation
./deploy.sh restore
```

## Prerequisites

1. Windows WiFi connected to `MAYTON_Pro2-3C48`
2. Password: `88888888`
3. WSL installed on Windows
