# cpctl

`cpctl` is the standalone CarPlay web control service. It runs a Civetweb HTTP server, exposes a browser UI/API, and translates control actions into the proprietary Lylink protocol used by `lylinkapp` on port 8299.

## Contents

| Path | Covers |
|---|---|
| `src/cpctl.c` | Main HTTP/API service. |
| `src/lylink_client.c` | TCP client for the Lylink service. |
| `src/lylink_protocol.h` | Packet and command definitions for Lylink control. |
| `www/` | Browser UI for touch, Siri, media, phone, volume, home/back, and session controls. |
| `scripts/cpctl.sh` | Device-side service helper. |
| `scripts/lylink_tester.py` | Protocol tester. |
| `extras/integrated-sink/` | Unique helper scripts and `cpctl-cli` source moved from the former nested `cpcp-carplay-sink/cpctl` copy. |
| `prototype.md` | Design notes and API sketch. |

## Release Role

Keep this directory in the Release tree. It is the clearest standalone source tree for Lylink-backed CarPlay control.
