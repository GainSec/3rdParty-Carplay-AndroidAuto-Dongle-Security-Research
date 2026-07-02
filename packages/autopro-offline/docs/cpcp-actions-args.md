# CarPlay Shim - Actions, Arguments & Output Reference

## HTTP API Endpoints

Base URL: `http://192.168.1.101:8891`

---

### GET /api/status

Get current shim status and statistics.

**Arguments:** None

**Example:**
```bash
curl http://192.168.1.101:8891/api/status
```

**Output:**
```json
{
  "shim": true,
  "ctx": "0xb6a12345",
  "screen_frames": 1523,
  "audio_samples": 48000,
  "capture_screen": false,
  "capture_audio": false
}
```

**Output Fields:**

| Field | Type | Description |
|-------|------|-------------|
| `shim` | boolean | Always `true` - indicates shim is active |
| `ctx` | string | CarPlay context pointer address. `"0"` if no phone connected |
| `screen_frames` | integer | Total video frames received since start |
| `audio_samples` | integer | Total audio samples received since start |
| `capture_screen` | boolean | Whether screen capture is currently active |
| `capture_audio` | boolean | Whether audio capture is currently active |

---

### GET /api/capture/screen/start

Start capturing H.264 video stream to file.

**Arguments:** None

**Output File:** `/tmp/carplay_screen.h264`

**Example:**
```bash
curl http://192.168.1.101:8891/api/capture/screen/start
```

**Output:**
```json
{
  "ok": true,
  "capture": "screen",
  "action": "start"
}
```

**Notes:**
- Overwrites existing file if present
- Data appended continuously until stopped
- Format: Raw H.264 NAL units

---

### GET /api/capture/screen/stop

Stop capturing screen data and close file.

**Arguments:** None

**Example:**
```bash
curl http://192.168.1.101:8891/api/capture/screen/stop
```

**Output:**
```json
{
  "ok": true,
  "capture": "screen",
  "action": "stop"
}
```

---

### GET /api/capture/audio/start

Start capturing PCM audio stream to file.

**Arguments:** None

**Output File:** `/tmp/carplay_audio.pcm`

**Example:**
```bash
curl http://192.168.1.101:8891/api/capture/audio/start
```

**Output:**
```json
{
  "ok": true,
  "capture": "audio",
  "action": "start"
}
```

**Notes:**
- Format: Raw PCM (typically 48kHz, 16-bit, stereo)
- Overwrites existing file if present

---

### GET /api/capture/audio/stop

Stop capturing audio data and close file.

**Arguments:** None

**Example:**
```bash
curl http://192.168.1.101:8891/api/capture/audio/stop
```

**Output:**
```json
{
  "ok": true,
  "capture": "audio",
  "action": "stop"
}
```

---

### GET /api/touch

Inject a touch event into the CarPlay session.

**Arguments (query string):**

| Argument | Type | Required | Description |
|----------|------|----------|-------------|
| `x` | integer | Yes | X coordinate (pixels from left) |
| `y` | integer | Yes | Y coordinate (pixels from top) |
| `action` | integer | Yes | Touch action type |

**Action Values:**

| Value | Action | Description |
|-------|--------|-------------|
| `0` | Down | Finger touches screen |
| `1` | Up | Finger lifts from screen |
| `2` | Move | Finger moves while touching |

**Example - Tap at (400, 300):**
```bash
# Touch down
curl "http://192.168.1.101:8891/api/touch?x=400&y=300&action=0"
# Touch up
curl "http://192.168.1.101:8891/api/touch?x=400&y=300&action=1"
```

**Example - Swipe from (100,200) to (500,200):**
```bash
curl "http://192.168.1.101:8891/api/touch?x=100&y=200&action=0"
curl "http://192.168.1.101:8891/api/touch?x=300&y=200&action=2"
curl "http://192.168.1.101:8891/api/touch?x=500&y=200&action=2"
curl "http://192.168.1.101:8891/api/touch?x=500&y=200&action=1"
```

**Success Output:**
```json
{
  "ok": true,
  "action": "touch"
}
```

**Error Output (no CarPlay session):**
```json
{
  "ok": false,
  "error": "no context"
}
```

---

### GET /api/siri

Trigger Siri voice assistant.

**Arguments:** None

**Example:**
```bash
curl http://192.168.1.101:8891/api/siri
```

**Success Output:**
```json
{
  "ok": true,
  "action": "siri"
}
```

**Error Output (no CarPlay session):**
```json
{
  "ok": false,
  "error": "no context"
}
```

---

## Error Responses

### 404 Not Found

Returned for unknown endpoints.

```json
{
  "error": "not found"
}
```

### 500 Internal Server Error

Returned when action fails (e.g., no CarPlay context).

```json
{
  "ok": false,
  "error": "no context"
}
```

---

## Intercepted CarPlay API Functions

The shim logs all calls to these libcarplay.so functions:

### Session Management

| Function | Arguments | Description |
|----------|-----------|-------------|
| `CreateCarPlay` | `config` | Create CarPlay context |
| `StartCarPlay` | `ctx` | Start CarPlay session |
| `StopCarPlay` | `ctx` | Stop CarPlay session |
| `DestroyCarPlay` | `ctx` | Destroy CarPlay context |

### Configuration

| Function | Arguments | Description |
|----------|-----------|-------------|
| `SetDelegate` | `ctx`, `delegate` | Set event delegate |
| `SetDeviceId` | `ctx`, `id` | Set device identifier |
| `SetBTId` | `ctx`, `id` | Set Bluetooth MAC address |
| `SetNightMode` | `ctx`, `mode` | Set night mode (0/1) |
| `SetInfoFile` | `path` | Set info file path |
| `SetCPI2CAddr` | `addr` | Set I2C address |
| `SetCarPlayKeyChainPath` | `path` | Set keychain path |
| `SetFilterRcpName` | `name` | Set RCP filter name |
| `SetCPLogPrintFunc` | `func` | Set logging function |
| `SetOemIconBuf` | `ctx`, `buf`, `len` | Set OEM icon buffer |

### Screen Control

| Function | Arguments | Description |
|----------|-----------|-------------|
| `SetScreenPlayer` | `ctx`, `callback`, `user_ctx` | Set screen callback (HOOKED) |
| `SetVideoPlayerOutputFormat` | `ctx`, `format` | Set video output format |
| `TakeScreen` | `ctx` | Take screen control |
| `UntakeScreen` | `ctx` | Release screen control |
| `BorrowScreen` | `ctx` | Borrow screen temporarily |
| `UnborrowScreen` | `ctx` | Return borrowed screen |
| `SendForceKeyFrame` | `ctx` | Request keyframe |

### Audio Control

| Function | Arguments | Description |
|----------|-----------|-------------|
| `SetAudioPlayer` | `ctx`, `callback`, `user_ctx` | Set audio callback (HOOKED) |
| `SetAudioVolume` | `ctx`, `volume` | Set audio volume |
| `TakeMainAudio` | `ctx` | Take audio control |
| `UntakeMainAudio` | `ctx` | Release audio control |
| `BorrowMainAudio` | `ctx` | Borrow audio temporarily |
| `UnborrowMainAudio` | `ctx` | Return borrowed audio |
| `DuckAudio` | `ctx` | Duck audio (lower volume) |
| `UnduckAudio` | `ctx` | Unduck audio (restore volume) |
| `UpdateHUSamplerate` | `ctx`, `rate` | Update head unit sample rate |
| `ForceSetMusicSamplerate` | `ctx`, `rate` | Force music sample rate |

### Input/Control

| Function | Arguments | Description |
|----------|-----------|-------------|
| `SendTouch` | `ctx`, `touch_data` | Send touch event |
| `SendHIDData` | `ctx`, `hid_data` | Send HID data |
| `SendSiriAction` | `ctx`, `action` | Trigger Siri |
| `SendKnobEvent` | `ctx`, `delta` | Send knob rotation |
| `SetControllerEventDelegate` | `ctx`, `delegate` | Set controller delegate |

### Mode Control

| Function | Arguments | Description |
|----------|-----------|-------------|
| `ChangeModes` | `ctx`, `mode` | Change CarPlay mode |
| `SendChangeModeRawdata` | `ctx`, `data`, `len` | Send raw mode change |
| `RequestUI` | `ctx`, `ui` | Request UI change |

### Communication

| Function | Arguments | Description |
|----------|-----------|-------------|
| `SendiAPMessage` | `ctx`, `msg`, `len` | Send iAP message |
| `DisconnectActivedDevice` | `ctx` | Disconnect active device |

---

## Output Files

| File | Format | Description |
|------|--------|-------------|
| `/tmp/carplay_shim.log` | Text | API call log with timestamps |
| `/tmp/carplay_screen.h264` | H.264 | Raw video NAL units |
| `/tmp/carplay_audio.pcm` | PCM | Raw audio (48kHz/16-bit/stereo) |

---

## Playing Captured Media

### H.264 Video
```bash
# Play directly
ffplay -f h264 carplay_screen.h264

# Convert to MP4
ffmpeg -f h264 -i carplay_screen.h264 -c copy output.mp4

# With specific framerate
ffmpeg -f h264 -framerate 30 -i carplay_screen.h264 -c copy output.mp4
```

### PCM Audio
```bash
# Play (48kHz, 16-bit signed little-endian, stereo)
ffplay -f s16le -ar 48000 -ac 2 carplay_audio.pcm

# Convert to WAV
ffmpeg -f s16le -ar 48000 -ac 2 -i carplay_audio.pcm output.wav

# Convert to MP3
ffmpeg -f s16le -ar 48000 -ac 2 -i carplay_audio.pcm -b:a 192k output.mp3
```
