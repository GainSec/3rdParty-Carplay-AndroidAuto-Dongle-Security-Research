# lylinkapp Reverse Engineering Analysis

## Binary Info
- **Path:** `/app/lylinkapp`
- **Type:** ELF 32-bit ARM, dynamically linked, stripped
- **Size:** 107KB
- **Interpreter:** `/lib/ld-musl-armhf.so.1`

## Dependencies
- `libcarplay.so` - CarPlay library (Apple CarPlay implementation)
- `libiap.so` - iAP2 (Made for iPhone) protocol library

---

## Class Structure

### Client Classes (TCP connections to host)
| Class | Purpose |
|-------|---------|
| `CCmdClient` | Command/control channel |
| `CHidClient` | HID input (touch, buttons, Siri) |
| `CVideoClient` | Video streaming (H.264) |
| `CAltAudioClient` | Alternative audio (Siri, navigation) |
| `CMainAudioClient` | Main audio (music, phone) |
| `CRecordClient` | Recording/microphone |
| `CIAPClient` | iAP2 MFi protocol |

### Service Classes
| Class | Purpose |
|-------|---------|
| `CSocketServer` | TCP server for connections |
| `CBtService` | Bluetooth service |
| `CPhoneManagerImpl` | Phone call management |

---

## Command IDs (from switch statement at 0x1adf8)

### 0x2000 Series (CarPlay Control)
| ID | Name | Description |
|----|------|-------------|
| 0x2000 | (unknown) | Possibly session start |
| 0x2001 | `cmd_take_screen` | Request screen capture |
| 0x2002 | `cmd_untake_screen` | Release screen capture |
| 0x2003 | `cmd_take_audio` | Request audio capture |
| 0x2004 | `cmd_untake_audio` | Release audio capture |
| 0x2005 | `cmd_aoa_attach` | Android Open Accessory attach |
| 0x2006 | `cmd_aoa_detach` | Android Open Accessory detach |
| 0x2007 | `cmd_start_cp` | Start CarPlay |
| 0x2008 | `cmd_init_screen` | Initialize screen |
| 0x2009 | `cmd_quit_screen` | Quit/stop screen |
| 0x200a | `cmd_set_initdata` | Set initialization data |
| 0x200b | `cmd_check_manufacture` | Check manufacturer |

### 0x3000 Series (Mode/Configuration)
| ID | Name | Description |
|----|------|-------------|
| 0x3000 | `cmd_rcpvideo_status` | RCP video status |
| 0x3002 | `cmd_ui_request` | UI request |
| 0x3003 | `cmd_mode_change` | Mode change |
| 0x3004 | `cmd_rcp_start` | RCP start |
| 0x3008 | `cmd_night_mode` | Night mode toggle |
| 0x300b | `COMMAD_REQ_KEYFRAME` | Request keyframe |
| 0x300c | `COMMAD_HU_SAMPLERATE` | Head unit sample rate |

---

## libcarplay.so Imports

### Screen Functions
```c
int TakeScreen(void *ctx, int width, int height, int fps);
int UntakeScreen(void *ctx);
```
- Called from `_doTakeProc()` at 0x17250
- Parameters observed: width=500, height=1000 (possibly scaled)

### HID Functions
```c
int SendHIDData(void *hidData);
int SendSiriAction(int action);
```

### Audio Functions
```c
int TakeMainAudio(void *ctx);
int UntakeMainAudio(void *ctx);
int SetAudioPlayer(void *player);
int ForceSetMusicSamplerate(int rate);
int UpdateHUSamplerate(float rate);
```

### Session Functions
```c
int StartCarPlay(void *ctx);
int StopCarPlay(void *ctx);
int DestroyCarPlay(void *ctx);
int ChangeModes(int mode);
int SendChangeModeRawdata(void *data, int len);
int SendForceKeyFrame(void);
int RequestUI(void);
int SetNightMode(int mode);
```

### iAP2 Functions
```c
int CreateiAP2(void);
int DestroyiAP2(void);
int SetiAP2BTAddr(const char *addr);
int SetiAPI2CAddr(const char *addr);
int SendiAPMessage(void *msg);
```

---

## Video Processing Functions

### Screen Player
```c
void ScreenPlayerProcessAVCCFrame(const void *ctx, const unsigned char *data,
                                   unsigned int size, unsigned long long pts,
                                   void (*callback)(void*), void *userData);
void ScreenPlayerProcessNormalFrame(...);  // Similar signature
void ScreenPlayerSetParam(const void *ctx, unsigned int width,
                          unsigned int height, unsigned int fps);
void ScreenPlayerStart(const void *ctx);
void ScreenPlayerStop(const void *ctx);
void ScreenPlayerDestroy(const void *ctx);
```

### Audio Player
```c
void AudioPlayerCreate(void *ctx, unsigned int sampleRate,
                       unsigned int sampleSize, unsigned int channels,
                       unsigned int audioType, unsigned char hasInput);
void AudioPlayerStart(const void *ctx);
void AudioPlayerStop(const void *ctx);
void AudioPlayerDestroy(const void *ctx);
void AudioPlayerSetVolume(const void *ctx, unsigned short volume);
void AudioPlayerDuck(const void *ctx, unsigned short level, unsigned int duration);
void AudioPlayerUnduck(const void *ctx, unsigned int duration);
```

---

## Event Callbacks

```c
void ReceiveCpCtrlService(unsigned char cmd, void *data);
void ReceiveNotifyEvent(unsigned int event, int change, void *data);
void ReceiveModesChanged(ModeState_t *state, void *data);
void ReceiveModesChangedRaw(char *data, unsigned int len, void *data);
void ReceiveChangeModesResponse(int result, ModeState_t *state, void *data);
void ReceiveRequestUI(void *data);
void ReceiveSessionEvent(unsigned int event, unsigned long long ts, void *data);
void ReceiveMainAudioEvent(unsigned int videoEvent, unsigned int audioType, void *data);
void ReceiveAltAudioEvent(unsigned int event, void *data);
void ReceiveDisableBluetooth(char *reason, void *data);
void ReceiveDuckAudio(int level, int duration, void *data);
```

---

## Protocol Observations

### Internal Send Functions
Found in CCmdClient/CHidClient:
```
sendVideoStart / sendVideoStop
sendMainAudioStart / sendMainAudioStop
sendAltAudioStart / sendAltAudioStop
sendAudioDuck
sendChangemode / sendChangemodeRaw / sendChangemodeResponceRaw
sendKeepAlive / sendKeepAliveData
sendLinkEstablish
sendLinkForeGround / sendLinkBackGround
sendPhoneCalling
sendUIRequest
sendH264Data / sendH264Head
sendCmd
```

### Debug Strings
```
"%s %d:widthePixel:%d ,heightPixel:%d, fps:%d"
"CCmdClient recv COMMAD_HU_SAMPLERATE=%f"
"CCmdClient recv COMMAD_MODE_CHANGE, mode size =%d"
"CCmdClient recv COMMAD_UI_REQUEST =%d"
"ReceiveModesChanged screen= %d,mainaudio=%d,phonecall=%d,speechentity=%d,speechmode=%d,turnByTurn=%d"
```

---

## Screen Capture Implementation

The `TakeScreen` function is called from `_doTakeProc` (thread) when a screen capture is requested:

1. Check current state via `fcn.00015718`
2. If state allows, call `TakeScreen(ctx, 500, 1000, 1000)`
   - Parameters likely: width, height, quality/fps
3. Video frames received via `ScreenPlayerProcessAVCCFrame` (H.264 AVCC format)
4. Call `UntakeScreen` to release

### Video Frame Flow
```
lylinkapp receives cmd_take_screen (0x2001)
  -> calls TakeScreen() in libcarplay.so
  -> libcarplay starts capturing CarPlay screen
  -> H.264 frames sent to ScreenPlayerProcessAVCCFrame callback
  -> frames forwarded on video channel (channel 1)
```

---

## HID Input Flow

HID data sent via `SendHIDData()` which wraps data for CarPlay HID subsystem.

Touch events (channel 4):
- Action 0 = down
- Action 1 = up
- Action 2 = move
- Coordinates: 0-800 (x), 0-480 (y) for standard CarPlay display

---

## Files Referenced
- `/tmp/lyHidDes.bin` - HID descriptor
- `/tmp/hostapd.conf` - WiFi AP configuration
- `/tmp/ly_force_musicrate` - Force music sample rate
- `/mnt/customer/app/wifi/hostapd.conf` - Customer WiFi config

---

## Complete libcarplay.so API (65 functions)

### Session Management
```c
CreateCarPlay()           // Create CarPlay instance
DestroyCarPlay()          // Destroy instance
StartCarPlay()            // Start CarPlay session
StopCarPlay()             // Stop session
UpdateCarPlayService()    // Update service
```

### Screen Control
```c
TakeScreen()              // Take ownership of screen stream
UntakeScreen()            // Release screen
BorrowScreen()            // Borrow screen (readonly access)
UnborrowScreen()          // Return borrowed screen
SetScreenPlayer()         // Set screen frame callback
EnableTouchScreen()       // Enable touch input
```

### Audio Control
```c
TakeMainAudio()           // Take main audio stream
UntakeMainAudio()         // Release main audio
BorrowMainAudio()         // Borrow main audio
UnborrowMainAudio()       // Return borrowed audio
SetAudioPlayer()          // Set audio callback
SetAudioVolume()          // Set volume level
DuckAudio()               // Duck audio (reduce volume)
UnduckAudio()             // Restore ducked audio
StopAudio()               // Stop audio
ForceSetMusicSamplerate() // Force music sample rate
ForceSetAltAudioSamplerate() // Force alt audio rate
UpdateHUSamplerate()      // Update head unit rate
DisableHUAudioFormat()    // Disable audio format
```

### HID/Input
```c
SendTouch()               // Send single touch event
SendTouchWithUUID()       // Touch with device UUID
SendMultTouchWithUUID()   // Multi-touch with UUID
SendHIDData()             // Raw HID data
SendSiriAction()          // Siri action (start/stop)
SendTelephonyAction()     // Phone actions
SendKnobAction()          // Knob rotation
SendKnobEvent()           // Knob events
SendComsumerAction()      // Consumer HID (play/pause/etc)
EnableKnob()              // Enable knob input
```

### Mode Control
```c
ChangeModes()             // Change CarPlay modes
SendChangeModeRawdata()   // Raw mode change data
GetModeState()            // Get current mode state
ChangeAppState()          // Change app state
ChangeResourceMode()      // Change resource mode
SendForceKeyFrame()       // Force video keyframe
```

### Device Management
```c
RequestOnlineDevices()    // List connected devices
ConnectOnlineDevice()     // Connect to device
DisconnectActivedDevice() // Disconnect current device
SetDeviceId()             // Set device identifier
SetBTId()                 // Set Bluetooth ID
SetCPI2CAddr()            // Set I2C address
SendiAPMessage()          // Send iAP message
```

### UI Control
```c
RequestUI()               // Request UI
RequestCallNumUI()        // Request call number UI
SetLimitedUI()            // Set limited UI mode
SetLimitedUIEnable()      // Enable limited UI
SetNightMode()            // Toggle night mode
SetRightHandDrive()       // Set RHD mode
SetVideoPlayerOutputFormat() // Set video format
```

### OEM Customization
```c
SetOEMIconPath()          // Set OEM icon path
SetOEMIconVisible()       // Show/hide OEM icon
SetOEMIconsPath()         // Set icons path
SetOemIconBuf()           // Set icon buffer
SetOemIconsBuf()          // Set icons buffer
SetInfoFile()             // Set info file
SetFilterRcpName()        // Filter RCP name
SetCarPlayKeyChainPath()  // Set keychain path
```

### Callbacks
```c
SetDelegate()             // Set main delegate
SetControllerEventDelegate() // Set controller events
SetCPLogPrintFunc()       // Set log function
```

---

## Key Findings for cpctl Enhancement

1. **Screen Capture:** Use cmd_take_screen (0x2001) and cmd_untake_screen (0x2002)
   - Requires calling TakeScreen/UntakeScreen in libcarplay.so
   - Video frames come via channel 1

2. **Volume Control:** Already implemented via HID (14/15)

3. **Night Mode:** cmd_night_mode (0x3008) or SetNightMode() API

4. **Keyframe Request:** COMMAD_REQ_KEYFRAME (0x300b) for video

5. **Mode States:** ReceiveModesChanged provides:
   - screen state
   - main audio state
   - phone call state
   - speech entity
   - speech mode
   - turn-by-turn state

---

## cpctl Implementation

### Overview
cpctl is a web-based CarPlay control interface running on port 8889. It provides HTTP REST APIs and a mobile-friendly web UI for remote control of CarPlay functionality.

### Architecture
```
[Browser/Client] <--HTTP/WS--> [cpctl:8889] <--TCP:8299--> [lylinkapp] <---> [CarPlay]
```

### Files
| File | Description |
|------|-------------|
| `cpctl-full/src/cpctl.c` | Main HTTP server (civetweb) |
| `cpctl-full/src/lylink_client.c/h` | lylink protocol client |
| `cpctl-full/src/lylink_protocol.h` | Protocol definitions |
| `cpctl-full/www/index.html` | Web UI |
| `cpctl-full/www/css/cpctl.css` | Styles |
| `cpctl-full/www/js/cpctl.js` | Frontend JavaScript |

---

## cpctl API Reference

### Status & Connection

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/api/status` | GET | Connection status and display info |
| `/ws/status` | WS | Real-time connection status |

**Response:**
```json
{"connected":true,"display":{"width":800,"height":480}}
```

---

### Touch Input

| Endpoint | Method | Payload | Description |
|----------|--------|---------|-------------|
| `/api/touch` | POST | `{x,y,action,finger}` | Touch event |

**Actions:** `down`, `up`, `move`, `tap` (down+up)
**Coordinates:** 0-800 (x), 0-480 (y)
**Finger:** 0-4 for multi-touch

---

### HID Controls

| Endpoint | Method | Payload | Description |
|----------|--------|---------|-------------|
| `/api/siri` | POST | `{action}` | Siri control (start/stop) |
| `/api/media` | POST | `{action}` | Media (play/pause/next/prev) |
| `/api/volume` | POST | `{action,steps}` | Volume (up/down) |
| `/api/phone` | POST | `{action}` | Phone (answer/hangup) |
| `/api/nav` | POST | `{action}` | Navigation (home/back) |
| `/api/knob` | POST | `{direction,clicks}` | Knob (left/right/press) |

**HID Command IDs (Channel 5):**
```c
LYLINK_HID_SIRI_START   = 1
LYLINK_HID_SIRI_STOP    = 2
LYLINK_HID_PHONE_ANSWER = 3
LYLINK_HID_PHONE_HANGUP = 4
LYLINK_HID_MEDIA_PLAY   = 5
LYLINK_HID_MEDIA_PAUSE  = 6
LYLINK_HID_MEDIA_NEXT   = 7
LYLINK_HID_MEDIA_PREV   = 8
LYLINK_HID_KNOB_LEFT    = 9
LYLINK_HID_KNOB_RIGHT   = 10
LYLINK_HID_KNOB_PRESS   = 11
LYLINK_HID_HOME         = 12
LYLINK_HID_BACK         = 13
LYLINK_HID_VOLUME_UP    = 14
LYLINK_HID_VOLUME_DOWN  = 15
```

---

### Session Control

| Endpoint | Method | Payload | Description |
|----------|--------|---------|-------------|
| `/api/session` | POST | `{action}` | Session (start/stop/restart) |

**Protocol:**
- `start` → LYLINK_CMD_FOREGROUND (5)
- `stop` → LYLINK_CMD_BACKGROUND (6) + disconnect

---

### Extended Commands (0x2000 Series)

| Endpoint | Method | Payload | Protocol ID | Description |
|----------|--------|---------|-------------|-------------|
| `/api/screen` | POST | `{action}` | 0x2001/0x2002 | Screen capture (take/untake) |
| `/api/audio` | POST | `{action}` | 0x2003/0x2004 | Audio capture (take/untake) |
| `/api/aoa` | POST | `{action}` | 0x2005/0x2006 | Android Open Accessory (attach/detach) |
| `/api/carplay` | POST | `{action,...}` | 0x2007-0x2009 | CarPlay session control |

**CarPlay Actions:**
| Action | Payload | Protocol ID | Description |
|--------|---------|-------------|-------------|
| `start` | - | 0x2007 | Start CarPlay |
| `init_screen` | `{width,height,fps}` | 0x2008 | Initialize screen (default: 800x480@30) |
| `quit_screen` | - | 0x2009 | Quit screen mode |
| `rcp_start` | - | 0x3004 | Start RCP |

---

### Extended Commands (0x3000 Series)

| Endpoint | Method | Payload | Protocol ID | Description |
|----------|--------|---------|-------------|-------------|
| `/api/nightmode` | POST | `{action}` | 0x3008 | Night mode (on/off) |
| `/api/keyframe` | POST | - | 0x300b | Request video keyframe |
| `/api/config` | POST | `{action,...}` | Various | Device configuration |

**Config Actions:**
| Action | Payload | Protocol ID | Description |
|--------|---------|-------------|-------------|
| `check_manuf` | - | 0x200b | Check manufacturer |
| `mode_change` | `{mode}` | 0x3003 | Change mode (0/1) |
| `ui_request` | `{mode}` | 0x3002 | UI request |
| `samplerate` | `{samplerate}` | 0x300c | Set audio sample rate (e.g. 48000) |

---

### Touch Macros

| Endpoint | Method | Payload | Description |
|----------|--------|---------|-------------|
| `/api/macro` | POST | `{name}` | Execute predefined touch sequence |

**Available Macros:**
```
music, maps, phone, messages - Home screen apps
podcasts, spotify, waze, audiobooks - Second row apps
home, back, now_playing - Navigation helpers
dock1-dock5 - Dock slots
```

**List macros:** `{name: "list"}`

---

## Protocol Summary

### Channel IDs
```c
LYLINK_CHAN_CMD = 0   // Command channel
LYLINK_CHAN_VID = 1   // Video (H.264)
LYLINK_CHAN_AUO = 2   // Audio
LYLINK_CHAN_REC = 3   // Recording
LYLINK_CHAN_KEY = 4   // Input (touch/mouse)
LYLINK_CHAN_HID = 5   // HID (Siri, phone, media)
```

### Packet Format
```c
struct lylink_packet {
    uint32_t channel;   // Channel ID
    uint32_t command;   // Command/action ID
    uint32_t length;    // Payload length
    uint8_t  payload[]; // Variable payload
};
```

### Touch Payload
```c
struct lylink_touch {
    uint16_t x;       // 0-800
    uint16_t y;       // 0-480
    uint8_t  action;  // 0=down, 1=up, 2=move
    uint8_t  finger;  // 0-4 for multi-touch
};
```

---

## Deployment

### Build (on Kali)
```bash
cd ~/cpctl_full_build/src
arm-linux-gnueabihf-gcc -static -Os \
  -DUSE_WEBSOCKET=1 -DNO_SSL=1 -DNO_CGI=1 \
  -o cpctl_full cpctl.c lylink_client.c civetweb.c -lpthread
```

### Deploy (to device)
```bash
# Upload binary
curl --data-binary @cpctl_full \
  'http://192.168.1.101/cgi-bin/upload.cgi?file=tmp/cpctl_full/cpctl_full'

# Upload web files
curl --data-binary @www/index.html \
  'http://192.168.1.101/cgi-bin/upload.cgi?file=tmp/cpctl_full/www/index.html'
curl --data-binary @www/css/cpctl.css \
  'http://192.168.1.101/cgi-bin/upload.cgi?file=tmp/cpctl_full/www/css/cpctl.css'
curl --data-binary @www/js/cpctl.js \
  'http://192.168.1.101/cgi-bin/upload.cgi?file=tmp/cpctl_full/www/js/cpctl.js'

# Kill and restart
echo 'killall cpctl_full; cd /tmp/cpctl_full && ./cpctl_full &' | nc 192.168.1.101 4444
```

### Access
- **Web UI:** http://192.168.1.101:8889
- **API:** http://192.168.1.101:8889/api/*
- **WebSocket:** ws://192.168.1.101:8889/ws/status

---

## Implementation Status

### Fully Implemented ✓
- Touch input (single and multi-touch)
- Siri start/stop
- Media controls (play/pause/next/prev)
- Volume up/down
- Phone answer/hangup
- Navigation home/back
- Knob rotation and press
- Session foreground/background
- Night mode on/off
- Request keyframe
- Screen take/untake
- Audio take/untake
- AOA attach/detach
- CarPlay start/init_screen/quit_screen
- Mode change
- UI request
- Sample rate configuration
- Manufacturer check
- Touch macros

### Not Yet Implemented
- Video stream reception (channel 1)
- Audio stream reception (channel 2)
- RCP video status callbacks (0x3000)
- Mode state callbacks (ReceiveModesChanged)
- OEM customization APIs
- Device management (RequestOnlineDevices, etc.)

---

## Testing

### API Tests
```bash
# Status
curl http://192.168.1.101:8889/api/status

# Touch tap
curl -X POST http://192.168.1.101:8889/api/touch \
  -d '{"x":400,"y":240,"action":"tap"}'

# Media play
curl -X POST http://192.168.1.101:8889/api/media \
  -d '{"action":"play"}'

# Night mode
curl -X POST http://192.168.1.101:8889/api/nightmode \
  -d '{"action":"on"}'

# CarPlay init
curl -X POST http://192.168.1.101:8889/api/carplay \
  -d '{"action":"init_screen","width":800,"height":480,"fps":30}'
```

### WebSocket Test
```bash
wscat -c ws://192.168.1.101:8889/ws/status
```
