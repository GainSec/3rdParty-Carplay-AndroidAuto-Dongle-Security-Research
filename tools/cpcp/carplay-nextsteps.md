# CarPlay Next Steps - cpcp Enhancement Plan

## Features to Implement

### 1. Screen Capture/Recording
**Status:** Will implement
**Feasibility:** High - APIs exist

| Function | Purpose |
|----------|---------|
| `TakeScreen` | Take display ownership |
| `SetScreenPlayer` | Set callback for video frames |
| `BorrowScreen` | Temporarily capture without full takeover |

Implementation approach:
- Set up `SetScreenPlayer` with callback that receives H.264/raw frames
- Write frames to file or stream via WebSocket
- Add `/api/screen/capture` endpoint

### 2. Audio Capture/Recording
**Status:** Will implement
**Feasibility:** High - APIs exist

| Function | Purpose |
|----------|---------|
| `TakeMainAudio` | Take audio ownership |
| `SetAudioPlayer` | Set callback for audio data |
| `BorrowMainAudio` | Temporarily capture |

Implementation approach:
- Set up `SetAudioPlayer` callback for PCM/AAC data
- Write to file or stream
- Add `/api/audio/capture` endpoint

### 3. Video/Image Injection
**Status:** Will implement
**Feasibility:** Medium - requires understanding frame format

| Function | Purpose |
|----------|---------|
| `SetScreenPlayer` | May allow pushing frames |
| `SetVideoPlayerOutputFormat` | Configure format |
| `SendForceKeyFrame` | Request/send keyframes |

Implementation approach:
- Reverse the video callback to understand push capability
- Inject H.264 NAL units or raw frames
- Add `/api/video/inject` endpoint

### 4. Audio Injection
**Status:** Will implement
**Feasibility:** Medium - requires format matching

| Function | Purpose |
|----------|---------|
| `SetAudioPlayer` | May allow pushing audio |
| `ForceSetMusicSamplerate` | Set sample rate |
| `DuckAudio` / `UnduckAudio` | Mix with existing |

Implementation approach:
- Understand audio callback bidirectionality
- Inject PCM samples at correct sample rate
- Add `/api/audio/inject` endpoint

### 5. Full Session Control
**Status:** Will implement
**Feasibility:** High - core functionality

| Function | Purpose |
|----------|---------|
| `TakeScreen` + `TakeMainAudio` | Full takeover |
| `ChangeModes` | Switch CarPlay modes |
| `ChangeAppState` | Control app state |
| `EnableTouchScreen` | Enable/disable touch |
| `EnableKnob` | Enable/disable knob |

Implementation approach:
- Wrap all mode/state functions
- Add `/api/session/takeover` for full control
- Add `/api/input/disable` to lock out phone control

### 6. Enhanced Telephony
**Status:** Will implement (logging/research only)
**Feasibility:** High

| Function | Purpose |
|----------|---------|
| `SendTelephonyAction` | Full phone control |
| `RequestCallNumUI` | Request call UI |

Implementation approach:
- Wrap with all action codes
- Log all telephony events via delegate
- Add `/api/phone/action` with full action set

### 7. Night Mode / UI Control
**Status:** Will implement
**Feasibility:** High

| Function | Purpose |
|----------|---------|
| `SetNightMode` | Toggle night mode |
| `SetLimitedUI` | Limit UI elements |
| `SetRightHandDrive` | RHD mode |
| `RequestUI` | Request UI changes |

---

## Features NOT Implementing (Ethical Boundary)

### Covert Call Functionality
**Will not implement**
**Technical feasibility: LIKELY POSSIBLE**

How it could theoretically work:
1. `TakeScreen` - take display control
2. Inject fake/static video showing normal CarPlay UI
3. `SendTelephonyAction` - initiate call in background
4. Phone makes call, but CarPlay display shows fake content
5. User unaware call is active

Why possible:
- Display and telephony are separate subsystems
- Can control display independently of phone functions
- `SendTelephonyAction` doesn't require UI confirmation on dongle side

Limitation:
- Phone itself would still show call in progress
- Only hides from CarPlay display, not phone screen

### Call Interception/Merging (Wiretapping)
**Will not implement**
**Technical feasibility: LIKELY POSSIBLE**

How it could theoretically work:
1. Monitor delegate callbacks for incoming/outgoing call events
2. When call detected, use `SendTelephonyAction` with conference/merge action
3. Merge in third-party number
4. Third party now on call without user explicitly adding them

Why possible:
- `SendTelephonyAction` is 1016 bytes - large function suggesting many actions
- Standard telephony HID includes conference/merge/swap actions
- CarPlay has call control authority once connected

Limitations:
- Phone may show "Conference" or merged call status
- Some carriers may not support 3-way calling
- Call logs would show the merge

### Text Message Interception
**Will not implement**
**Technical feasibility: POSSIBLY POSSIBLE**

How it could theoretically work:
1. Delegate callbacks (18 slots) may include notification callbacks
2. CarPlay displays text previews - this data comes from somewhere
3. If delegate receives message content, capture it
4. Dongle has WiFi - could exfiltrate via network

Why possibly possible:
- CarPlay definitely receives message content for display
- Delegate structure has many unused/unknown callbacks
- One callback likely handles notifications/messages

Unknown factors:
- Whether full message content is passed or just preview
- Whether outgoing messages are visible
- Exact delegate callback structure

### Automatic Text Sending
**Will not implement**
**Technical feasibility: POSSIBLY POSSIBLE**

How it could theoretically work:
1. `SendSiriAction` - activate Siri
2. Inject audio via `SetAudioPlayer`: "Send a text to [number] saying [message]"
3. Siri processes and sends text
4. Possibly confirm via injected "Yes" audio

Why possibly possible:
- Siri voice commands can send texts
- Audio injection may be bidirectional
- No PIN/confirmation required for Siri texts on some configs

Unknown factors:
- Whether audio injection actually reaches Siri
- Timing and format requirements
- Whether Siri requires wake word from real mic

### Event-Triggered Actions
**Will not implement**
**Technical feasibility: LIKELY POSSIBLE**

Triggering on calls/texts to perform automatic actions:
1. Delegate callbacks provide event stream
2. Pattern match on caller ID, message content, etc.
3. Trigger actions (merge call, forward text, etc.)

Why likely possible:
- Delegate callbacks exist for events
- Can programmatically respond to any event
- Full telephony/Siri control available

---

## Summary: Attack Surface Assessment

| Capability | Feasibility | Based On |
|------------|-------------|----------|
| Screen capture | HIGH | TakeScreen, SetScreenPlayer APIs |
| Audio capture | HIGH | TakeMainAudio, SetAudioPlayer APIs |
| Video injection | MEDIUM | SetScreenPlayer, frame format TBD |
| Audio injection | MEDIUM | SetAudioPlayer, format TBD |
| Hidden calls | LIKELY | Separate display/telephony control |
| Call wiretapping | LIKELY | SendTelephonyAction conference actions |
| Text interception | POSSIBLY | Delegate callbacks, unknown structure |
| Auto-send texts | POSSIBLY | Siri + audio injection chain |
| Event triggers | LIKELY | Delegate event stream |

---

## Recommended Research Path

1. **Implement capture first** - understand data formats
2. **Map delegate callbacks** - hook SetDelegate, log all 18 callbacks
3. **Trace SendTelephonyAction** - identify all action codes
4. **Document for responsible disclosure** - if surveillance capabilities confirmed

---

## Files to Create

```
cpcp/
├── src/
│   ├── capture.c          # Screen/audio capture
│   ├── capture.h
│   ├── inject.c           # Video/audio injection
│   ├── inject.h
│   └── telephony.c        # Enhanced telephony (research)
└── www/
    └── js/
        └── capture.js     # Capture UI controls
```

---

*Document created: January 2025*
*For authorized security research only*
