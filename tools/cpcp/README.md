# cpcp

`cpcp` is the standalone direct CarPlay control prototype. It wraps `libcarplay.so`, embeds Civetweb, serves a web UI, and documents upload/deployment workflows used during the assessment.

## Contents

| Path | Covers |
|---|---|
| `src/cpcp.c` | Main HTTP/control service. |
| `src/libcp_wrapper.c`, `src/libcp_wrapper.h` | Dynamic wrapper around CarPlay library symbols. |
| `src/civetweb.*`, `src/*.inl` | Embedded HTTP server support. |
| `www/` | Canonical cpcp web UI assets. |
| `scripts/build-swu.sh` | SWUpdate package builder. |
| `scripts/cpcp.sh` | Device-side cpcp service helper. |
| `scripts/deploy-nc.sh` | Netcat deployment helper. |
| `cpcp-actions-args.md` | Action/argument reference from the removed integrated snapshot. |
| `cpcp-instructions.md` | Usage notes from the removed integrated snapshot. |
| `upload-files.md`, `upload-files.html` | Upload workflow notes and helper page. |
| `transfer.html` | Transfer helper page. |
| `deploy-carplaylib.md` | CarPlay library deployment guide. |
| `carplay-nextsteps.md` | Follow-up plan for cpcp enhancements. |

## Release Role

Use this as the canonical direct CarPlay library prototype. The old integrated snapshot and duplicate web/binary payloads were removed.
