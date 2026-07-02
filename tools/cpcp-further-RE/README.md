# cpcp Further Reverse Engineering Notes

This directory keeps the focused reverse-engineering notes for understanding the `CreateCarPlay()` config struct format.

Duplicate source snapshots were removed for the public release. Use:

| Need | Canonical path |
|---|---|
| Direct cpcp source | `../cpcp/src/` |
| Runtime shim source | `../carplay-shim/src/carplay_shim.c` |
| cpcp build/deploy workflow | `../cpcp/` |
| Shim build/deploy workflow | `../carplay-shim/` |

## Problem

`cpcp` can load `libcarplay.so` and its HTTP server works, but calling `CreateCarPlay(NULL)` causes the library to crash with an assertion failure. The RE task is to determine the config struct expected by `CreateCarPlay()`.

See `docs/cpcp-future-research-needed.md` for the detailed analysis plan.

## Primary RE Targets

| Target | Why it matters |
|---|---|
| `lylinkapp` | OEM application that successfully uses `libcarplay.so`; trace its `CreateCarPlay()` call site. |
| `libcarplay.so` | Library containing `CreateCarPlay()` and related direct CarPlay APIs. |
| `ly_testcp` | Test utility that may show simpler API usage patterns. |

Raw dongle binaries are not stored in this public `tools/` tree. Keep raw artifacts in a controlled private workspace and use the retained notes here for context.

## Workflow

1. Use `../carplay-shim/` to intercept vendor runtime calls and capture config/delegate structures.
2. Use `../cpcp/` to iterate on direct library calls once the required config fields are known.
3. Use `docs/cpcp-future-research-needed.md` as the current RE checklist.
