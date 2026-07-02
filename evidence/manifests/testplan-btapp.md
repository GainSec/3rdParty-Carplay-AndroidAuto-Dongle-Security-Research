# btapp Static RE Analysis - Test Plan

## Target Binary
- **File:** `app/btapp` (784,952 bytes)
- **Architecture:** ARM 32-bit, EABI5, dynamically linked
- **Libc:** musl (interpreter /lib/ld-musl-armhf.so.1)
- **Status:** Stripped

## Hardening Analysis

| Protection | Status | Impact |
|------------|--------|--------|
| NX (DEP) | **Enabled** | Stack not executable |
| PIE | **Disabled** | Fixed addresses, easier ROP |
| Stack Canary | **None** | Stack overflows exploitable |
| RELRO | **Partial/None** | GOT overwrite possible |
| BIND_NOW | **No** | Lazy binding, GOT writable |

**Verdict:** Weakly hardened. Stack buffer overflows are directly exploitable without bypassing canaries. Fixed addresses simplify ROP gadget usage.

## Dangerous Function Imports

```
strcpy   - unbounded string copy
strcat   - unbounded concatenation
sprintf  - unbounded format
memcpy   - size-dependent
recv     - network input (0x13b28)
recvmsg  - network input (0x139f0)
```

## Potential Vulnerability: recv() with oversized length

### Location
- **Function:** `fcn.00085dc8` (sdp_read_rsp related)
- **recv call:** `0x85eac`

### Disassembly (radare2)
```
r2 = 0xffff        // size = 65535 bytes!
r1 = r5            // buffer (from arg2)
r0 = [r4]          // socket
sym.imp.recv()
```

### Analysis
The recv() call requests up to **65535 bytes** into a buffer passed as arg2. If the caller allocates a smaller buffer, this is a classic **heap or stack buffer overflow**.

### Callers of fcn.00085dc8
1. `fcn.00086a18` @ 0x86a8c - SDP response handling
2. `fcn.0008b230` @ 0x8b320 - Unknown context

### Related Error Strings
```
"Buffer too small"
"Continuation state size exceeds internal buffer"
"Response buffer alloc failure"
```

These suggest the developers were aware of buffer size issues but may not have properly validated all paths.

## Attack Surface via Bluetooth

Based on fuzzing results (FINDING-001, FINDING-003):

1. **No authentication required** - RFCOMM accepts connections without pairing
2. **HFP channel (CH 7)** - Accepts AT commands and binary data
3. **DoS confirmed** - Malformed payloads cause persistent denial of service

The recv() vulnerability in SDP handling could potentially be triggered via:
- L2CAP PSM 1 (SDP)
- Malformed SDP responses during service discovery
- Crafted RFCOMM data that triggers SDP operations

## TODO: Runtime Verification

**When shell access is achieved on device:**

1. [ ] Attach GDB/gdbserver to btapp process
2. [ ] Set breakpoint at recv (0x85eac) to observe buffer sizes
3. [ ] Trace buffer allocation in caller functions
4. [ ] Trigger overflow with crafted SDP/RFCOMM payload
5. [ ] Capture crash dump to confirm exploitability
6. [ ] Check if ASLR is enabled on device (likely not for embedded)

## Exploitation Path (Theoretical)

1. Connect to device via L2CAP PSM 1 (SDP) - no auth required
2. Send malformed SDP response exceeding buffer
3. Overflow overwrites return address (no canary)
4. ROP chain using fixed addresses (no PIE)
5. Execute shellcode or call system() with payload

## Files

- Binary: `/home/nigel/autopro/btapp`
- Ghidra project: `/home/nigel/autopro/ghidra_project/`
- Fuzz logs: `/home/nigel/autopro/rfcomm-hfp-fuzz.log`

## References

- FINDING-001: HFP RFCOMM Persistent DoS (CRITICAL)
- FINDING-003: Unauthenticated Bluetooth Access (High)
- leads.md: btapp analysis notes
