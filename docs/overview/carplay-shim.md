# CarPlay Shim & Expanded cpctl

Two separate sub-projects for CarPlay reverse engineering and control.

---

## Project 1: carplay-shim (RE-Focused)

**Purpose:** Comprehensive logging shim to capture ALL libcarplay.so API activity for reverse engineering. This will help us understand the `CreateCarPlay()` config format so cpcp can work.

### Directory Structure
```
carplay-shim/
├── Makefile              # Cross-compile for ARM
├── README.md
├── deploy.sh             # Build/deploy/logs helper
└── src/
    └── carplay_shim.c    # Enhanced shim (~1000 lines)
```

### Key Enhancements

| Feature | Description |
|---------|-------------|
| `hexdump()` | Dumps all binary data in hex + ASCII format |
| Touch/HID logging | **ENABLED** (was disabled as "too noisy") |
| Delegate interception | All 18 callbacks wrapped with logging |
| Config dump | `CreateCarPlay()` config saved to `/tmp/carplay_config.bin` |
| Delegate dump | Struct saved to `/tmp/carplay_delegate.bin` |
| iAP hexdumps | Full message content logged |
| Event counters | Touch/HID event statistics |

### Output Files

| File | Description |
|------|-------------|
| `/tmp/carplay_shim.log` | All API calls with hexdumps |
| `/tmp/carplay_config.bin` | CreateCarPlay config struct (512 bytes) |
| `/tmp/carplay_delegate.bin` | Delegate struct (144 bytes) |
| `/tmp/carplay_screen.h264` | Screen capture (when enabled) |
| `/tmp/carplay_audio.pcm` | Audio capture (when enabled) |

### Delegate Callbacks Intercepted

All 18 callbacks are wrapped:
```
 0. on_session_started      9. on_iap_message
 1. on_session_stopped     10. on_mode_change
 2. on_device_connected    11. on_night_mode
 3. on_device_disconnected 12. on_media_info
 4. on_screen_data         13. on_volume_change
 5. on_audio_data          14. on_video_format
 6. on_siri_state          15. on_audio_format
 7. on_phone_state         16. on_error
 8. on_bt_request          17. on_log
```

### HTTP API (port 8891)

| Endpoint | Description |
|----------|-------------|
| `GET /api/status` | Shim status and counters |
| `GET /api/capture/screen/start` | Start screen capture |
| `GET /api/capture/screen/stop` | Stop screen capture |
| `GET /api/capture/audio/start` | Start audio capture |
| `GET /api/capture/audio/stop` | Stop audio capture |
| `GET /api/touch?x=400&y=240&action=0` | Inject touch |
| `GET /api/siri` | Trigger Siri |

---

## Project 2: cpctl-expanded (Control Interface)

**Purpose:** Enhanced web control interface merging cpctl + cpctl-full features.

### Directory Structure
```
cpctl-expanded/
├── Makefile              # Cross-compile for ARM
├── README.md
├── scripts/
│   └── cpctl.sh          # Service control script
├── src/
│   ├── cpctl.c           # Main server (port 8888)
│   ├── lylink_client.c/h # Protocol client
│   ├── lylink_protocol.h
│   └── civetweb.*        # HTTP server
└── www/
    ├── index.html
    ├── css/cpctl.css
    └── js/cpctl.js
```

### Features

- Full touch control (multi-touch, tap, swipe)
- Media controls (play, pause, next, prev)
- Volume via HID buttons (up/down)
- Siri, phone, navigation controls
- Knob control (left, right, press)
- Session management (start/stop/restart)
- Night mode toggle
- Screen/audio take/untake
- Touch macros for app locations
- WebSocket for real-time status
- **Port 8888** (unified)

### API Endpoints

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/api/status` | GET | Connection status |
| `/api/touch` | POST | Touch events |
| `/api/media` | POST | Media controls |
| `/api/volume` | POST | Volume up/down |
| `/api/siri` | POST | Siri control |
| `/api/nav` | POST | Home/back |
| `/api/knob` | POST | Rotary knob |
| `/api/phone` | POST | Phone answer/hangup |
| `/api/session` | POST | Session control |
| `/api/nightmode` | POST | Night mode |
| `/api/macro` | POST | Touch macros |
| `/api/screen` | POST | Screen take/untake |
| `/api/audio` | POST | Audio take/untake |
| `/api/carplay` | POST | CarPlay session |
| `/ws/status` | WS | Real-time status |

---

## Build & Deploy

### Build on Kali
```bash
ssh kali

# Build carplay-shim
cd /home/nigel/autopro/carplay-shim
make

# Build cpctl-expanded
cd /home/nigel/autopro/cpctl-expanded
make cross-dynamic
```

### Deploy via winbox WSL
```bash
ssh winbox
wsl
cd ~/autopro-offline
./deploy.sh shim   # For carplay-shim
./deploy.sh cpctl  # For cpctl-expanded
```

### On Dongle - Start with Shim
```bash
# Kill existing lylinkapp
killall lylinkapp

# Start with shim
cd /mnt/customer/app
LD_LIBRARY_PATH=/tmp:/mnt/customer/app ./lylinkapp &

# Start cpctl
cd /tmp/cpctl
./cpctl &
```

---

## RE Workflow

1. **Deploy shim** and restart lylinkapp with `LD_LIBRARY_PATH=/tmp:/mnt/customer/app`
2. **Connect iPhone** to trigger CarPlay session
3. **Retrieve logs**: `cat /tmp/carplay_shim.log`
4. **Analyze config**: `xxd /tmp/carplay_config.bin`
5. **Use findings** to fix cpcp's `CreateCarPlay(NULL)` crash

### Key Analysis Points

Look for these in the CreateCarPlay config hexdump:
- Screen dimensions (800, 480 typical)
- Frame rate (30 typical)
- Audio sample rate (48000 typical)
- Device identifiers
- Capability flags

---

## Build Environment

| System | Path | Purpose |
|--------|------|---------|
| macOS | `<repo-root>/` | Source repo |
| Kali | `/home/nigel/autopro/` | Cross-compilation (musl 1.1.24) |
| winbox WSL | `~/autopro-offline/` | Deployment |
| Dongle | `/tmp/` | Runtime |

---

## Success Criteria

### carplay-shim
- [x] All 44+ API calls logged with parameters
- [x] All 18 delegate callbacks intercepted and logged
- [x] Touch/HID data hexdumped
- [x] CreateCarPlay config hexdumped to `/tmp/carplay_config.bin`
- [x] iAP messages hexdumped
- [x] Log file readable and parseable

### cpctl-expanded
- [x] Web UI accessible on port 8888
- [x] All controls functional (touch, media, volume, etc.)
- [x] WebSocket status updates working
- [x] Session management working

---

*For authorized security research and educational purposes*
