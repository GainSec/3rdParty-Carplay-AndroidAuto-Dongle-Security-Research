# libcarplay.so Reverse Engineering Analysis

## Overview

| Property | Value |
|----------|-------|
| File | `/tmp/spinor/app/libcarplay.so` |
| Size | 2,343,064 bytes (2.3MB) |
| Architecture | ARM 32-bit (EABI5) |
| Type | ELF shared object, stripped |
| Build Date | January 6, 2024 |
| MD5 | `78ff0fdcd961a12322c0a04f6e65e63f` |

**Security Relevance**: This library pre-dates the "Airborne" vulnerability patches announced April-May 2024.

---

## Exported Functions (65 total)

### Session Lifecycle
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `CreateCarPlay` | 0x0008974c | 692 | Initialize CarPlay session with config struct |
| `StartCarPlay` | 0x0008a00c | 80 | Start active CarPlay session |
| `StopCarPlay` | 0x0008a1e8 | 60 | Stop CarPlay session |
| `DestroyCarPlay` | 0x0008a224 | 60 | Clean up and destroy session |
| `UpdateCarPlayService` | 0x0008a0b0 | 60 | Update service parameters |
| `ConnectOnlineDevice` | 0x00089500 | 72 | Connect to discovered device |
| `DisconnectActivedDevice` | 0x00089548 | 60 | Disconnect current device |
| `RequestOnlineDevices` | 0x000894c4 | 60 | Request list of available devices |

### Mode/State Control
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `ChangeModes` | 0x00088dfc | 348 | Change CarPlay mode |
| `ChangeAppState` | 0x00088d30 | 100 | Change application state |
| `ChangeResourceMode` | 0x00088d94 | 104 | Change resource allocation mode |
| `GetModeState` | 0x00088ca8 | 136 | Query current mode state |
| `SendChangeModeRawdata` | 0x00088f58 | 1060 | Send raw mode change data |

### Touch/HID Input
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `SendTouch` | 0x0008919c | 596 | Send single touch event |
| `SendTouchWithUUID` | 0x000891d8 | 604 | Send touch with device UUID |
| `SendMultTouchWithUUID` | 0x00089214 | 492 | Send multi-touch events |
| `SendHIDData` | 0x00089250 | 308 | Send raw HID data |
| `SendKnobAction` | 0x000893b8 | 616 | Send knob button action |
| `SendKnobEvent` | 0x00089410 | 108 | Send knob rotation event |
| `EnableKnob` | 0x00089f40 | 68 | Enable/disable knob input |
| `EnableTouchScreen` | 0x00089fc8 | 68 | Enable/disable touch input |

### Siri/Telephony/Consumer
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `SendSiriAction` | 0x00089304 | 472 | Trigger Siri action |
| `SendTelephonyAction` | 0x0008937c | 1016 | Send phone call action |
| `SendComsumerAction` | 0x00089340 | 700 | Send consumer HID action |

### Audio
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `TakeMainAudio` | 0x000890ac | 60 | Take audio ownership |
| `UntakeMainAudio` | 0x000890e8 | 60 | Release audio ownership |
| `BorrowMainAudio` | 0x00089124 | 60 | Borrow audio temporarily |
| `UnborrowMainAudio` | 0x00089160 | 60 | Return borrowed audio |
| `SetAudioVolume` | 0x0008965c | 60 | Set audio volume level |
| `SetAudioPlayer` | 0x00089c6c | 192 | Configure audio player callbacks |
| `StopAudio` | 0x00089698 | 60 | Stop audio playback |
| `DuckAudio` | 0x000896d4 | 60 | Duck audio volume |
| `UnduckAudio` | 0x00089710 | 60 | Restore ducked audio |
| `ForceSetMusicSamplerate` | 0x0008a2a8 | 60 | Force music sample rate |
| `ForceSetAltAudioSamplerate` | 0x0008a2e4 | 60 | Force alt audio sample rate |
| `UpdateHUSamplerate` | 0x0008a320 | 60 | Update head unit sample rate |
| `DisableHUAudioFormat` | 0x0008a35c | 60 | Disable HU audio format |

### Video/Display
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `TakeScreen` | 0x00088fbc | 60 | Take screen ownership |
| `UntakeScreen` | 0x00088ff8 | 60 | Release screen ownership |
| `BorrowScreen` | 0x00089034 | 60 | Borrow screen temporarily |
| `UnborrowScreen` | 0x00089070 | 60 | Return borrowed screen |
| `SetScreenPlayer` | 0x00089b44 | 148 | Configure video player callbacks |
| `SetVideoPlayerOutputFormat` | 0x00089a00 | 64 | Set video output format |
| `SendForceKeyFrame` | 0x0008928c | 240 | Request video keyframe |
| `SendiAPMessage` | 0x00089488 | 260 | Send iAP protocol message |

### UI/Display Settings
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `RequestUI` | 0x000895e4 | 60 | Request UI change |
| `RequestCallNumUI` | 0x00089620 | 60 | Request call number UI |
| `SetNightMode` | 0x00089e8c | 60 | Enable/disable night mode |
| `SetRightHandDrive` | 0x00089e14 | 60 | Set right-hand drive mode |
| `SetLimitedUI` | 0x00089f04 | 60 | Set UI limitations |
| `SetLimitedUIEnable` | 0x00089ec8 | 60 | Enable UI limitations |

### Delegates/Callbacks
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `SetDelegate` | 0x00089a4c | 208 | Set main delegate callbacks |
| `SetControllerEventDelegate` | 0x00089584 | 84 | Set controller event callbacks |
| `SetCPLogPrintFunc` | 0x00089b28 | 28 | Set logging callback |
| `SetFilterRcpName` | 0x000892c8 | 60 | Set RCP name filter |

### Configuration/Identity
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `SetDeviceId` | 0x00089d9c | 60 | Set device identifier |
| `SetBTId` | 0x00089dd8 | 60 | Set Bluetooth identifier |
| `SetCPI2CAddr` | 0x0008a098 | 24 | Set I2C address for CP |
| `SetInfoFile` | 0x0008a05c | 60 | Set info file path |
| `SetCarPlayKeyChainPath` | 0x0008a260 | 72 | Set keychain path |

### Branding/OEM
| Function | Address | Size | Description |
|----------|---------|------|-------------|
| `SetOEMIconPath` | 0x0008a0ec | 60 | Set OEM icon path |
| `SetOEMIconsPath` | 0x0008a164 | 60 | Set OEM icons directory |
| `SetOEMIconVisible` | 0x00089e50 | 60 | Toggle OEM icon visibility |
| `SetOemIconBuf` | 0x0008a128 | 60 | Set OEM icon from buffer |
| `SetOemIconsBuf` | 0x0008a1a0 | 72 | Set OEM icons from buffer |

---

## Internal Architecture

### Source Files (from debug strings)
- `CarPlayClient.c` - Main client implementation
- Internal logging/assert functions reference line numbers

### Key Internal Functions
| Function | Address | Purpose |
|----------|---------|---------|
| `fcn.00088b64` | 0x00088b64 | Logging/debug output |
| `fcn.00098af0` | 0x00098af0 | Core CarPlay initialization |
| `fcn.0008f384` | 0x0008f384 | Touch input validation (checkPointerEventAllowable) |
| `fcn.0001b998` | 0x0001b998 | HID data preparation |
| `fcn.000b12f8` | 0x000b12f8 | HID data transmission |
| `fcn.0009c2d8` | 0x0009c2d8 | Delegate registration |
| `fcn.0004cccc` | 0x0004cccc | Log level checking |
| `fcn.0004d2b0` | 0x0004d2b0 | Debug logging |

### Delegate Structure (SetDelegate)
The delegate structure contains 18 callback function pointers at these offsets:
```
0x00, 0x04, 0x08, 0x0c, 0x10, 0x14, 0x18, 0x1c,
0x20, 0x24, 0x28, 0x2c, 0x30, 0x34, 0x38, 0x3c,
0x40, 0x44
```

### Client Context Structure
The CarPlay client context (passed as first argument to most functions) has key fields at:
- `+0x44` - Unknown field
- `+0x54` - Touch timing related
- `+0x100` - Session validation token
- `+0x330` - HID session handle
- `+0xa10` - Audio format info ("Formats")
- `+0xa18` - Touch event tracking
- `+0xa1c` - Touch rate limit
- `+0xa20` - Audio output formats
- `+0xa28` - Touch event counter
- `+0xa2c` - Touch event total
- `+0xa98` - Unknown state field

---

## Protocol Details

### Internal Protocols
- **AirPlay**: `_airplay._tcp.` service discovery
- **MFi**: `_mfi-config._tcp.` for MFi configuration
- **iAP**: iPod Accessory Protocol (links `libiap.so`)
- **HTTP/2**: Full HTTP/2 support with error handling
- **Bonjour/mDNS**: Service discovery via DNSServiceBrowse/Resolve

### Event Handlers (from strings)
- `_AsyncConnection_TimeoutHandler`
- `_AsyncConnection_ConnectHandler`
- `_AsyncConnection_EventHandler`
- `_AsyncConnection_DNSCallBack`
- `_AsyncConnection_SRVCallBack`
- `_BonjourService_TXTHandler`
- `_BonjourBrowser_BrowseHandler`
- `_HTTPClientErrorHandler`
- `_HTTPClientTimerFiredHandler`
- `_HTTPClientConnectHandler`
- `_NetworkChangeListenerReadHandler`

### AirPlay Session Functions
- `_AirPlaySessionInitialize`
- `_AirPlaySessionStarted`
- `_AirPlaySessionControl`
- `_AirPlaySessionSetProperty`
- `_AirPlaySessionCopyProperty`
- `_AirPlaySessionModesChanged`
- `_AirPlaySessionDuckAudio`
- `_AirPlaySessionUnduckAudio`
- `_AirPlaySessionRequestUI`
- `_AirPlayReceiverSessionModesChangedRawdata`
- `_AirPlayServerControl`
- `_AirPlayServerSetProperty`
- `_AirPlayServerSessionCreated`

---

## Security Findings

### Critical: Hardcoded Cryptographic Key
```
this is 32-byte key for Poly1305Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.
```
**Impact**: If this Poly1305 key is used for message authentication in production, any attacker can forge authenticated messages.

### Cryptographic Implementation
- **ChaCha20-Poly1305**: Both algorithms present
- **AES**: ECB-AES128, CBC-AES128, AES-CTR modes referenced
- Test vectors embedded in binary

### Potentially Unsafe Functions Imported
- `strcpy` - Unbounded string copy (buffer overflow risk)
- `strcat` - Unbounded string concatenation
- `sprintf` - No bounds checking (via vsprintf)
- `memcpy` - Safe if length controlled

### Authentication
- `AuthDeviceCopyCertificate` - MFi certificate handling
- `AuthDeviceCreateSignature` - MFi signing
- `MFi-Pair-Setup-Salt`, `MFi-Pair-Setup-Info` - MFi pairing constants
- `SetMFiSAP` - MFi SAP setup

### Network Attack Surface
- Full TCP/UDP socket support
- HTTP/2 client/server
- mDNS/Bonjour discovery (potential spoofing)
- RTSP-like streaming protocol

### Input Validation
The `checkPointerEventAllowable` function (fcn.0008f384) implements:
- Rate limiting for touch events ("event will drop : diff[%llu]ms")
- Touch event counter tracking
- Session validation before processing

### Error Messages (Debug Info Leak)
Verbose error messages may leak internal state:
- File paths: `/Library/Preferences/%@.plist`
- IP addresses: `http://10.0.20.1`
- Internal function names in asserts

---

## Binary Plist Processing

The library processes binary plists (`bplist00` format):
- `CFLiteBinaryPlistTest` function present
- Used for configuration and data exchange
- Historical source of vulnerabilities in Apple's ecosystem

---

## Touch Input Flow

```
SendTouch(cnx, touch_data)
    │
    ├─ Validate cnx != NULL (assert_fail if NULL)
    │
    └─► fcn.0009fdb8 (internal touch handler)
           │
           ├─ Validate clientImpl != NULL
           │
           ├─ Session validation (offset 0x100)
           │
           └─► fcn.0008f384 (checkPointerEventAllowable)
                  │
                  ├─ Rate limiting check
                  │
                  ├─ Update touch counters
                  │
                  └─► Actual touch transmission
```

---

## HID Data Flow

```
SendHIDData(cnx, hid_data, size)
    │
    ├─ Validate cnx != NULL
    │
    └─► fcn.000a0280 (CPClientSendHIDData)
           │
           ├─ Validate clientImpl
           │
           ├─ Get HID session from offset 0x330
           │
           ├─► fcn.0001b998 (HID data preparation)
           │
           └─► fcn.000b12f8 (HID transmission)
```

---

## Recommendations for Further Analysis

1. **Fuzzing Targets**:
   - Binary plist parser
   - Touch coordinate validation
   - HID data parsing
   - HTTP/2 frame parsing

2. **Dynamic Analysis**:
   - Hook `SetDelegate` to intercept callbacks
   - Monitor `SendHIDData` for input patterns
   - Trace `AuthDevice*` for MFi protocol

3. **Vulnerability Classes to Check**:
   - Integer overflow in size calculations
   - Race conditions in async handlers
   - Memory corruption in plist parsing
   - Credential/key exposure
   - Session hijacking via predictable tokens

---

## Version Information

| Component | Evidence |
|-----------|----------|
| Build Date | January 6, 2024 (file timestamp) |
| AirPlay Version | Internal AirPlay implementation |
| Protocol | HTTP/2, mDNS, iAP |
| Crypto | ChaCha20-Poly1305, AES-128 (ECB/CBC/CTR) |

**Note**: Pre-dates Airborne CVEs (CVE-2024-27xxx series) announced April-May 2024.

---

*Analysis performed: January 2026*
*Target: MAYTON Pro2 CarPlay Dongle*
