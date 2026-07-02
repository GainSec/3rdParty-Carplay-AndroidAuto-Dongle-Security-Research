# carplay-shim - RE-Focused libcarplay.so Wrapper

Comprehensive logging shim to capture ALL libcarplay.so API activity for reverse engineering.

## Purpose

The main goal is to understand the `CreateCarPlay()` config format so cpcp can work properly. Currently cpcp crashes because it calls `CreateCarPlay(NULL)` - we need to know what config struct to pass.

## Features

- **All 44+ API functions logged** with full parameters
- **All 18 delegate callbacks intercepted** and logged
- **Hexdump** of all binary data (config, touch, HID, iAP, etc.)
- **CreateCarPlay config saved** to `/tmp/carplay_config.bin`
- **Delegate struct saved** to `/tmp/carplay_delegate.bin`
- HTTP control API on port 8891

## Build (on Kali)

```bash
ssh kali
cd /home/nigel/autopro/carplay-shim
make
```

## Deploy

1. Build on Kali
2. Copy `libcarplay.so` to dongle `/tmp/`
3. Restart lylinkapp with shim:
   ```bash
   killall lylinkapp
   cd /mnt/customer/app
   LD_LIBRARY_PATH=/tmp:/mnt/customer/app ./lylinkapp &
   ```

## Usage

1. Deploy and restart lylinkapp with shim
2. Connect iPhone to trigger CarPlay session
3. Retrieve logs and config:
   ```bash
   cat /tmp/carplay_shim.log
   xxd /tmp/carplay_config.bin
   xxd /tmp/carplay_delegate.bin
   ```

## Output Files

| File | Description |
|------|-------------|
| `/tmp/carplay_shim.log` | All API calls with hexdumps |
| `/tmp/carplay_config.bin` | CreateCarPlay config struct (512 bytes) |
| `/tmp/carplay_delegate.bin` | Delegate struct (144 bytes) |
| `/tmp/carplay_screen.h264` | Screen capture (when enabled) |
| `/tmp/carplay_audio.pcm` | Audio capture (when enabled) |

## HTTP API (port 8891)

- `GET /api/status` - Shim status and counters
- `GET /api/capture/screen/start` - Start screen capture
- `GET /api/capture/screen/stop` - Stop screen capture
- `GET /api/capture/audio/start` - Start audio capture
- `GET /api/capture/audio/stop` - Stop audio capture
- `GET /api/touch?x=400&y=240&action=0` - Inject touch
- `GET /api/siri` - Trigger Siri

## Key Analysis Points

### CreateCarPlay Config
Look for these in the hexdump:
- Screen dimensions (800, 480 typical)
- Frame rate (30 typical)
- Audio sample rate (48000 typical)
- Device identifiers
- Capability flags

### Delegate Callbacks
All 18 callbacks intercepted:
0. on_session_started
1. on_session_stopped
2. on_device_connected
3. on_device_disconnected
4. on_screen_data
5. on_audio_data
6. on_siri_state
7. on_phone_state
8. on_bt_request
9. on_iap_message
10. on_mode_change
11. on_night_mode
12. on_media_info
13. on_volume_change
14. on_video_format
15. on_audio_format
16. on_error
17. on_log

## For authorized security research and educational purposes
