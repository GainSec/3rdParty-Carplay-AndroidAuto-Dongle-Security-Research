# cpcp Future Research: CreateCarPlay() Config Format

## Problem Summary

cpcp's HTTP server runs successfully, but **CarPlay session initialization crashes** because we don't know the proper config struct format for `CreateCarPlay()`.

**Current state:**
- HTTP server: Working (port 8890)
- API endpoints: Working (`/api/info` returns valid JSON)
- CarPlay session: **NOT WORKING** - crashes on `CreateCarPlay(NULL)`

**Error when calling `CreateCarPlay(NULL)`:**
```
CreateCarPlay 659,display physical:1885561449 * 1817903104
CreateCarPlay 660,display pixel:978472786 * 1380261981
CreateCarPlay 661:display fps:1701987104
CreateCarPlay 662,carplay interface name:ateCarPlay returned NULL

CarPlayClient :00:19:11.930 [CPClientCreate] Create instance with Version(14.6.4.5(320.17.6))
Assertion failed: outClient (CarPlayClient.c: CPClientCreate: 2058)
```

The garbage values (1885561449, 978472786, etc.) indicate the library is reading uninitialized memory from the NULL config pointer.

---

## What We Know

### 1. Library Location
- **Path:** `/mnt/customer/app/libcarplay.so`
- **Dependencies:** `libdns_sd.so` (same directory)
- **Runtime:** musl libc 1.1.24 (pre-time64)

### 2. CreateCarPlay Function Signature
```c
typedef void* (*CreateCarPlay_fn)(void *config);
```

- Takes a `void *config` parameter
- Returns a context pointer used by all other functions
- **Passing NULL causes assertion failure in library**

### 3. Discovered Symbols (from dlsym)
All these symbols were successfully loaded:
```
CreateCarPlay, StartCarPlay, StopCarPlay, DestroyCarPlay
SetDelegate, SetDeviceId, SetBTId
SendTouch, SendHIDData, SendSiriAction, SendKnobEvent
TakeScreen, TakeMainAudio, SetNightMode
SetScreenPlayer, SetAudioPlayer
UntakeScreen, UntakeMainAudio
BorrowScreen, UnborrowScreen, BorrowMainAudio, UnborrowMainAudio
SetVideoPlayerOutputFormat, SetAudioVolume
SendForceKeyFrame, DuckAudio, UnduckAudio
```

**Not found (may not exist or different names):**
```
SetVideoConfig, SendMediaCommand, SendPhoneCommand, SendNavCommand
```

### 4. Library Internal Info (from crash output)
```
CarPlayClient Version: 14.6.4.5(320.17.6)
Build: Jan 4 2024 10:32:29
```

### 5. Config Struct Likely Contains
Based on the crash output printing "display physical", "display pixel", "display fps", "carplay interface name", the config struct likely has fields for:
- Display physical dimensions (width x height in mm?)
- Display pixel dimensions (width x height in pixels)
- Display FPS
- CarPlay interface name (string)

---

## Research Approaches

### Approach 1: Shim Interception (Recommended First)

Use the LD_PRELOAD shim to intercept lylinkapp's call to `CreateCarPlay()` and dump the config struct.

**Steps:**
1. Deploy shim mode: `./deploy.sh shim`
2. This restarts lylinkapp with `LD_PRELOAD=/tmp/cpctl/libcarplay.so`
3. The shim logs all calls to `/tmp/carplay_shim.log`
4. Connect a phone to trigger CarPlay session
5. Check log for `CreateCarPlay(config=0xNNNNNNNN)` - the config pointer
6. Add code to shim to hexdump the config struct

**Shim file:** `cpcp-carplay-sink-20260120/src/carplay_shim.c`

**Modify CreateCarPlay in shim to dump config:**
```c
void* CreateCarPlay(void *config) {
    load_real_library();
    shim_log("CreateCarPlay(config=%p)", config);

    // Add this: dump first 256 bytes of config struct
    if (config) {
        unsigned char *p = (unsigned char *)config;
        shim_log("Config hexdump:");
        for (int i = 0; i < 256; i += 16) {
            shim_log("%04x: %02x %02x %02x %02x %02x %02x %02x %02x  %02x %02x %02x %02x %02x %02x %02x %02x",
                i, p[i], p[i+1], p[i+2], p[i+3], p[i+4], p[i+5], p[i+6], p[i+7],
                p[i+8], p[i+9], p[i+10], p[i+11], p[i+12], p[i+13], p[i+14], p[i+15]);
        }
    }

    if (!real_CreateCarPlay) return NULL;
    void *ctx = real_CreateCarPlay(config);
    g_carplay_ctx = ctx;
    shim_log("CreateCarPlay returned ctx=%p", ctx);
    return ctx;
}
```

### Approach 2: Static Analysis of lylinkapp

Disassemble lylinkapp to find where it constructs the config struct before calling CreateCarPlay.

**Location:** `/mnt/customer/app/lylinkapp` on dongle

**Tools:**
- Ghidra (free, works well with ARM)
- IDA Pro
- Binary Ninja

**Search for:**
1. Cross-references to `CreateCarPlay` symbol
2. The code that allocates/populates the config struct before the call
3. String references: "display", "carplay", "interface"

### Approach 3: Runtime Debugging with GDB

Attach GDB to lylinkapp and set breakpoint on CreateCarPlay to inspect the config parameter.

**On dongle (if gdbserver available):**
```bash
gdbserver :9999 --attach $(pidof lylinkapp)
```

**From Kali:**
```bash
arm-linux-gnueabihf-gdb
target remote 192.168.1.101:9999
break CreateCarPlay
continue
# When breakpoint hits, examine first argument (r0 on ARM)
x/64x $r0
```

### Approach 4: Analyze Library Directly

Disassemble libcarplay.so to understand what CreateCarPlay expects.

**Location:** `/mnt/customer/app/libcarplay.so`

**In Ghidra/IDA:**
1. Find CreateCarPlay export
2. Trace what it does with the config pointer
3. Identify struct field offsets from how it accesses config->field

---

## Relevant Files

| File | Location | Purpose |
|------|----------|---------|
| `libcarplay.so` | Dongle: `/mnt/customer/app/` | The CarPlay library to RE |
| `lylinkapp` | Dongle: `/mnt/customer/app/` | OEM app that uses libcarplay.so correctly |
| `carplay_shim.c` | Repo: `cpcp-carplay-sink-20260120/src/` | LD_PRELOAD shim for interception |
| `libcp_wrapper.c` | Repo: `cpcp-carplay-sink-20260120/src/` | Our wrapper that calls CreateCarPlay |
| `libcp_wrapper.h` | Repo: `cpcp-carplay-sink-20260120/src/` | Function pointer typedefs |
| `cpcp.c` | Repo: `cpcp-carplay-sink-20260120/src/` | Main cpcp application |

---

## Likely Config Struct Format (Hypothesis)

Based on the crash output fields, the struct probably looks something like:

```c
typedef struct {
    // Display physical size (mm)
    int physical_width;     // offset 0x00?
    int physical_height;    // offset 0x04?

    // Display pixel size
    int pixel_width;        // offset 0x08? (should be 800)
    int pixel_height;       // offset 0x0C? (should be 480)

    // Frame rate
    int fps;                // offset 0x10? (should be 30)

    // Interface name
    char *interface_name;   // offset 0x14? (or embedded string)

    // ... more unknown fields ...
} CarPlayConfig;
```

**Known display values for this device:**
- Resolution: 800x480 pixels
- FPS: 30

---

## Build & Deploy Commands

**Rebuild shim on Kali:**
```bash
cd /home/nigel/autopro/cpcp-carplay-sink-20260120
make shim
```

**Deploy shim:**
```bash
cd ~/autopro-offline
./deploy.sh shim
```

**Check shim logs:**
```bash
# From winbox WSL, via dongle shell
echo "cat /tmp/carplay_shim.log" | nc 192.168.1.101 4444
```

**Rebuild cpcp after fixing:**
```bash
# On Kali
cd /home/nigel/autopro/cpcp-carplay-sink-20260120
make clean && make cross-dynamic

# Copy to macOS
scp kali:/home/nigel/autopro/cpcp-carplay-sink-20260120/cpcp-dynamic \
    <repo-root>/autopro-offline/binaries/dongle/

# Transfer to winbox and deploy
# (use deploy.sh cpcp)
```

---

## Success Criteria

cpcp is fully working when:
1. `CreateCarPlay(config)` succeeds (returns non-NULL context)
2. `StartCarPlay(ctx)` succeeds
3. CarPlay session becomes active (`session_active: true` in API)
4. Screen/audio capture works via API endpoints

---

## Environment Details

| System | Path | Purpose |
|--------|------|---------|
| macOS | `<repo-root>/` | Source repo |
| Kali | `/home/nigel/autopro/` | Cross-compilation |
| winbox WSL | `~/autopro-offline/` | Deployment |
| Dongle | `/mnt/customer/app/` | Target libraries |

**Dongle access:**
- IP: `192.168.1.101` (via device hotspot from winbox)
- Shell: `nc 192.168.1.101 4444`
- Must be connected to hotspot SSID: `MAYTON_Pro2-3C48` (password: `88888888`)
