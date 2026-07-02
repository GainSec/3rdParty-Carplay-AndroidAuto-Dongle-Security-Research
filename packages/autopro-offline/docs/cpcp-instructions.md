# CarPlay Shim Wrapper - Usage Instructions

## Overview

The CarPlay shim wrapper (`libcarplay.so`) intercepts all calls between `lylinkapp` and the real `libcarplay.so`, providing:

- Full logging of CarPlay API calls
- Screen capture (H.264 video stream)
- Audio capture (PCM audio stream)
- Touch/control injection via HTTP API
- lylinkapp continues to work normally

## Files

| File | Location | Description |
|------|----------|-------------|
| `libcarplay.so` | `/tmp/cpcp/libcarplay.so` | Wrapper library (shim) |
| `carplay_shim.log` | `/tmp/carplay_shim.log` | API call log |
| `carplay_screen.h264` | `/tmp/carplay_screen.h264` | Captured screen data |
| `carplay_audio.pcm` | `/tmp/carplay_audio.pcm` | Captured audio data |

## Deployment

### Upload the wrapper to the dongle:

```bash
# From WSL/Kali (connected to dongle network)
curl -s --data-binary @libcarplay.so "http://192.168.1.101/cgi-bin/upload.cgi?file=libcarplay.so"
```

### Start lylinkapp with the wrapper:

```bash
# Via bindshell (nc 192.168.1.101 4444)
killall lylinkapp 2>/dev/null
export LD_LIBRARY_PATH=/tmp/cpcp:/mnt/customer/app
/mnt/customer/app/lylinkapp &
```

The wrapper is loaded first (from `/tmp/cpcp`), which then loads the real library from `/mnt/customer/app/libcarplay.so`.

## HTTP Control API

The shim exposes an HTTP API on **port 8891**.

### Check Status

```bash
curl http://192.168.1.101:8891/api/status
```

Response:
```json
{
  "shim": true,
  "ctx": "0xADDRESS",
  "screen_frames": 0,
  "audio_samples": 0,
  "capture_screen": false,
  "capture_audio": false
}
```

- `ctx` - CarPlay context address (0 if no phone connected)
- `screen_frames` - Number of video frames received
- `audio_samples` - Number of audio samples received

### Screen Capture

```bash
# Start capturing screen (H.264)
curl http://192.168.1.101:8891/api/capture/screen/start

# Stop capturing
curl http://192.168.1.101:8891/api/capture/screen/stop
```

Data is written to `/tmp/carplay_screen.h264` on the dongle.

### Audio Capture

```bash
# Start capturing audio (PCM)
curl http://192.168.1.101:8891/api/capture/audio/start

# Stop capturing
curl http://192.168.1.101:8891/api/capture/audio/stop
```

Data is written to `/tmp/carplay_audio.pcm` on the dongle.

### Touch Injection

```bash
# Inject touch event
curl "http://192.168.1.101:8891/api/touch?x=400&y=300&action=0"
```

Parameters:
- `x` - X coordinate
- `y` - Y coordinate
- `action` - Touch action (0=down, 1=up, 2=move)

### Trigger Siri

```bash
curl http://192.168.1.101:8891/api/siri
```

## Viewing Logs

```bash
# Via bindshell
cat /tmp/carplay_shim.log

# Or tail for live viewing
tail -f /tmp/carplay_shim.log
```

Example log output:
```
[02:32:38] CarPlay Shim Wrapper loaded (PID 5075)
[02:32:38] Real library: /mnt/customer/app/libcarplay.so
[02:32:38] HTTP server listening on port 8891
[02:32:38] SetCPLogPrintFunc(func=0x169f4)
[02:33:54] HTTP: GET /api/status
[02:35:12] CreateCarPlay(config=0x12345)
[02:35:12] CreateCarPlay returned ctx=0xabcdef
[02:35:12] SetScreenPlayer(ctx=0xabcdef, cb=0x11111, user_ctx=0x22222)
```

## Downloading Captured Data

```bash
# From bindshell, base64 encode and copy
base64 /tmp/carplay_screen.h264 > /tmp/screen.b64

# Or use nc to transfer
cat /tmp/carplay_screen.h264 | nc -l -p 9999 &
# Then from your machine:
nc 192.168.1.101 9999 > screen.h264
```

## Playing Captured Media

### H.264 Video

```bash
# With ffplay
ffplay -f h264 carplay_screen.h264

# Convert to MP4
ffmpeg -f h264 -i carplay_screen.h264 -c copy output.mp4
```

### PCM Audio

```bash
# Assuming 48kHz 16-bit stereo (common for CarPlay)
ffplay -f s16le -ar 48000 -ac 2 carplay_audio.pcm

# Convert to WAV
ffmpeg -f s16le -ar 48000 -ac 2 -i carplay_audio.pcm output.wav
```

## Restoring Normal Operation

```bash
# Kill lylinkapp with shim
killall lylinkapp

# Start without shim (normal LD_LIBRARY_PATH)
export LD_LIBRARY_PATH=/mnt/customer/app
/mnt/customer/app/lylinkapp &
```

## Building from Source

```bash
# On WSL with musl 1.1.24 toolchain
cd /home/nigel/autopro/cpcp
export PATH=/home/nigel/musl-old/tmp/musl-cross-build/musl-cross-make/output/bin:$PATH

# Build wrapper library
arm-linux-musleabihf-gcc -shared -fPIC -Wall -O2 \
  -o libcarplay.so src/carplay_shim.c -ldl -lpthread
```

## Troubleshooting

### "symbol not found" errors
The wrapper may be missing exports that lylinkapp needs. Check which symbols are missing and add them to `carplay_shim.c`.

### HTTP port not listening
Check if lylinkapp started correctly:
```bash
ps | grep lylink
netstat -tlnp | grep 8891
```

### No screen/audio data
- Ensure a phone is connected via CarPlay
- Check that `ctx` in `/api/status` is non-zero
- Verify capture is enabled (`capture_screen: true`)

## Technical Details

The shim works by:
1. Being placed in `/tmp/cpcp/` with higher priority in `LD_LIBRARY_PATH`
2. Exporting all the same symbols as the real `libcarplay.so`
3. Loading the real library from `/mnt/customer/app/libcarplay.so` via `dlopen()`
4. Forwarding all calls to the real library while logging them
5. Wrapping screen/audio callbacks to capture data
6. Running an HTTP server for external control
