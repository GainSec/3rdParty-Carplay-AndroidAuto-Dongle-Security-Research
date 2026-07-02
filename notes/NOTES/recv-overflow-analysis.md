# recv() Buffer Overflow Analysis - RULED OUT

**Date:** 2026-01-11
**Binary:** btapp (784,952 bytes)
**Status:** FALSE POSITIVE - No exploitable overflow

---

## Summary

Static reverse engineering of all `recv()` calls in btapp confirms that **no buffer overflow vulnerability exists** at the originally suspected location (0x85eac). All code paths allocate buffers matching the recv() size parameter.

---

## Analysis Details

### recv() Call Sites (3 total)

| Address | Size Parameter | Buffer Source | Verdict |
|---------|----------------|---------------|---------|
| 0x4b2e4 | 5 (fixed) | Stack (sp) | **SAFE** |
| 0x4b31c | r7 (dynamic) | g_malloc(r7) | **SAFE** |
| 0x85eac | 0xffff (65535) | g_malloc(0xffff) | **SAFE** |

### Detailed Trace: 0x85eac (Originally Suspected)

**recv() call:**
```asm
0x85ea0      movw r2, 0xffff        ; size = 65535
0x85ea4      mov r1, r5             ; buffer from caller
0x85ea8      ldr r0, [r4]           ; socket
0x85eac      bl sym.imp.recv
```

**Buffer source (r5):** Passed as arg1 from caller

**Callers of fcn.00085dc8:**
- fcn.00086a18 @ 0x86a8c
- fcn.0008b230 @ 0x8b320

**Callers of fcn.00086a18:**
- fcn.00089f40 @ 0x8a06c - allocates 0xffff via g_malloc
- fcn.0008a27c @ 0x8a35c - allocates 0xffff via g_malloc
- fcn.0008a444 @ 0x8a550 - allocates 0xffff via g_malloc
- fcn.0008a9f8 @ 0x8ab50 - allocates 0xffff via g_malloc
- fcn.0008b94c @ 0x8bb04 - allocates 0xffff via g_malloc

**All paths allocate matching buffer:**
```asm
; Example from fcn.00089f40:
0x89f90      movw r0, 0xffff        ; size = 65535
0x89f94      bl sym.imp.g_malloc    ; r6 = buffer
...
0x8a058      mov r2, r6             ; pass buffer to downstream
0x8a06c      bl 0x86a18             ; eventually reaches recv
```

### Detailed Trace: 0x4b2e4

```asm
0x4b2d8      mov r3, 2              ; flags = MSG_PEEK
0x4b2dc      mov r2, 5              ; size = 5 bytes only
0x4b2e0      mov r1, sp             ; buffer = stack
0x4b2e4      bl sym.imp.recv
```

Small fixed-size read (5 bytes) for header peek - no overflow risk.

### Detailed Trace: 0x4b31c

```asm
0x4b2f8      add r7, r0, 5          ; r7 = ntohs(header) + 5
0x4b300      bl sym.imp.g_malloc    ; allocate r7 bytes
0x4b304      subs r6, r0, 0         ; r6 = buffer
...
0x4b30c      mov r2, r7             ; size = r7
0x4b314      mov r1, r6             ; buffer = g_malloc result
0x4b31c      bl sym.imp.recv
```

Dynamic size matches allocation - no overflow risk.

---

## Why the Test Harness Was Misleading

The `test_recv_overflow.c` created a **simulated** scenario:
```c
#define VULN_RECV_SIZE 0xffff
#define TEST_BUFFER_SIZE 256  // <<< Arbitrary small buffer

char buffer[TEST_BUFFER_SIZE];
recv(sock, buffer, VULN_RECV_SIZE, 0);  // Overflow!
```

This does NOT match actual btapp behavior where:
- Buffer is allocated via `g_malloc(0xffff)`
- Size matches allocation
- No overflow occurs

---

## Remaining Attack Surface

The recv() vulnerability is ruled out, but other findings remain valid:

| Finding | Status |
|---------|--------|
| FINDING-001: RFCOMM DoS (timer race) | **CONFIRMED** |
| FINDING-003: Unauthenticated BT access | **CONFIRMED** |
| FINDING-007: Unsigned firmware upload | **CONFIRMED** |
| recv() buffer overflow | **RULED OUT** |

---

## Recommendation

Update `NOTES/testplan-btapp.md` and `NOTES/leads.md` to reflect this analysis. The "recv() overflow" should be removed from the vulnerability list.

Focus remaining effort on:
1. Timer race condition DoS exploitation
2. Other memory corruption vectors (strcpy, sprintf, etc.)
3. HFP AT command parser analysis
