# AutoPro Public Release Tools

Repository path: `https://git.gainpalfam.com/CVE/autopro3/src/branch/main/tools`

This directory is the public release toolset for the AutoPro / Mayton AutoPro2 research package. It has been pruned to remove overlapping snapshot copies and prebuilt binaries. Canonical source trees, web assets, scripts, and documentation remain.

## Tool Map

| Tool | Path | What it is | Use it for |
|---|---|---|---|
| `cpctl` | `cpctl/` | Standalone Lylink-backed CarPlay control service. It serves a browser UI/API and sends control packets to `lylinkapp` on port 8299. | Browser/API control through the dongle's existing Lylink service. |
| `cpcp` | `cpcp/` | Standalone direct CarPlay prototype. It wraps `libcarplay.so`, embeds Civetweb, serves a web UI, and keeps cpcp action/deployment notes. | Direct CarPlay library experiments, upload testing, and SWUpdate packaging work. |
| `carplay-shim` | `carplay-shim/` | Runtime tracing shim for `libcarplay.so`. It logs API calls, delegate callbacks, and captured config/delegate structures. | Reverse engineering how the vendor stack calls `CreateCarPlay()` and related APIs. |
| `carplay-sink` | `carplay-sink/` | USB CarPlay sink prototype extracted from the old integrated snapshot. | Simulating a head unit on Kali and capturing USB-side CarPlay initialization behavior. |
| `cpcp-further-RE` | `cpcp-further-RE/` | Focused notes for `CreateCarPlay()` and direct CarPlay library reverse engineering. | Continuing static/dynamic RE using the canonical `cpcp/` and `carplay-shim/` source trees. |
| `scripts` | `scripts/` | Operational scripts, fuzzers, probes, capture helpers, crash monitors, and release utilities. | Bluetooth/RFCOMM/HiCar testing, device monitoring, packaging, and reference harvesting. |

## Use The Right Tool

| Task | Start with |
|---|---|
| Control the dongle through the existing Lylink service | `cpctl/` |
| Experiment directly with `libcarplay.so` | `cpcp/` |
| Trace vendor CarPlay API calls at runtime | `carplay-shim/` |
| Simulate a USB CarPlay head unit | `carplay-sink/` |
| Continue `CreateCarPlay()` reverse engineering | `cpcp-further-RE/` plus `cpcp/` and `carplay-shim/` |
| Run Bluetooth/RFCOMM fuzzing or capture workflows | `scripts/top-level/` and `scripts/project-scripts/` |

## `cpctl/`

Standalone CarPlay web control service that talks to the dongle's Lylink service.

| Path | What it is |
|---|---|
| `cpctl/src/cpctl.c` | Main Civetweb HTTP/API service. |
| `cpctl/src/lylink_client.c`, `cpctl/src/lylink_client.h` | TCP client for the Lylink service on port 8299. |
| `cpctl/src/lylink_protocol.h` | Lylink packet and command definitions. |
| `cpctl/src/civetweb.c`, `cpctl/src/civetweb.h`, `cpctl/src/*.inl` | Embedded HTTP server support. |
| `cpctl/www/` | Browser UI for touch, media, Siri, phone, volume, home/back, and session controls. |
| `cpctl/scripts/cpctl.sh` | Device-side service helper. |
| `cpctl/scripts/lylink_tester.py` | Python Lylink protocol tester. |
| `cpctl/extras/integrated-sink/` | Unique CLI/deployment helpers from the removed integrated snapshot. |
| `cpctl/prototype.md` | Design notes and API sketch. |
| `cpctl/Makefile` | Build rules. |

## `cpcp/`

Standalone direct CarPlay library prototype.

| Path | What it is |
|---|---|
| `cpcp/src/cpcp.c` | Main HTTP/control service. |
| `cpcp/src/libcp_wrapper.c`, `cpcp/src/libcp_wrapper.h` | Dynamic wrapper around CarPlay library symbols. |
| `cpcp/src/civetweb.c`, `cpcp/src/civetweb.h`, `cpcp/src/*.inl` | Embedded HTTP server support. |
| `cpcp/www/` | Canonical cpcp browser UI assets. |
| `cpcp/scripts/build-swu.sh` | SWUpdate package builder for controlled lab testing. |
| `cpcp/scripts/cpcp.sh` | Device-side cpcp service helper. |
| `cpcp/scripts/deploy-nc.sh` | Netcat-style deployment helper. |
| `cpcp/cpcp-actions-args.md` | Action/argument reference moved from the removed integrated snapshot. |
| `cpcp/cpcp-instructions.md` | Usage notes moved from the removed integrated snapshot. |
| `cpcp/upload-files.md`, `cpcp/upload-files.html`, `cpcp/transfer.html` | Upload and transfer testing notes/pages. |
| `cpcp/deploy-carplaylib.md` | CarPlay library deployment guide. |
| `cpcp/carplay-nextsteps.md` | Follow-up plan for cpcp enhancements. |
| `cpcp/Makefile` | Build rules. |

## `carplay-shim/`

Runtime tracing shim for the vendor CarPlay library path.

| Path | What it is |
|---|---|
| `carplay-shim/src/carplay_shim.c` | Shim implementation. |
| `carplay-shim/Makefile` | Build rules. |
| `carplay-shim/deploy.sh` | Deployment helper. |
| `carplay-shim/README.md` | Build/deploy workflow, expected output files, and HTTP API notes. |

Expected target-side outputs include `/tmp/carplay_shim.log`, `/tmp/carplay_config.bin`, `/tmp/carplay_delegate.bin`, `/tmp/carplay_screen.h264`, and `/tmp/carplay_audio.pcm`.

## `carplay-sink/`

USB CarPlay sink prototype extracted from the old integrated snapshot.

| Path | What it is |
|---|---|
| `carplay-sink/carplay_sink.c`, `carplay-sink/carplay_sink.h` | USB sink source. |
| `carplay-sink/run-sink.sh` | Kali-side test runner. |
| `carplay-sink/Makefile` | Native Linux build rules. |
| `carplay-sink/README.md` | Build/run notes. |

## `cpcp-further-RE/`

Focused reverse-engineering note package. Duplicate source snapshots were removed; use the canonical source in `cpcp/` and `carplay-shim/`.

| Path | What it is |
|---|---|
| `cpcp-further-RE/README.md` | RE workflow, targets, hypotheses, and source pointers. |
| `cpcp-further-RE/docs/cpcp-future-research-needed.md` | Detailed next-step analysis. |

## `scripts/`

Operational and research scripts. Duplicate `SCRIPTS/` and `evidence-scripts/` copies were removed. `project-scripts/` is the canonical project script set; `top-level/` keeps scripts that originally lived at the project root.

| Script | What it is |
|---|---|
| `scripts/collect_refs.py` | Markdown reference-file harvester for copying linked local files into the release reqfiles area. |
| `scripts/top-level/bt-unauth-check.py` | Tests unauthenticated Bluetooth RFCOMM access and optional HFP DoS behavior. |
| `scripts/top-level/carplay-shim-deploy.sh` | Deploys carplay-shim and cpctl-expanded artifacts to the dongle over the lab network. |
| `scripts/top-level/gatt-enum.sh` | Enumerates GATT services, characteristics, and descriptors from the paired adapter. |
| `scripts/top-level/rfcomm-capture.sh` | Captures Bluetooth traffic with `btmon` while attempting RFCOMM connections. |
| `scripts/top-level/rfcomm-fuzz.py` | PyBluez RFCOMM fuzz harness for CarPlay, Android Auto, and HFP channels. |
| `scripts/top-level/rfcomm-fuzz-v2.py` | RFCOMM fuzz harness using `/dev/rfcomm0` instead of PyBluez. |
| `scripts/top-level/rfcomm-hfp-fuzz.py` | Targeted HFP RFCOMM fuzzer with USB crash/reboot detection. |
| `scripts/top-level/run-wifi-and-bt-capture.sh` | Short combined Wi-Fi and Bluetooth capture workflow after pairing. |
| `scripts/top-level/test_recv_overflow.c` | Local C harness modeling the suspected `recv()` overflow path. |
| `scripts/project-scripts/device_crash_monitor.sh` | Device-side `btapp` crash monitor. |
| `scripts/project-scripts/device_dmesg_watch.sh` | Device-side kernel message watcher for crash indicators. |
| `scripts/project-scripts/hfp_at_fuzz.py` | PyBluez HFP AT-command fuzzer for RFCOMM channel 7. |
| `scripts/project-scripts/hfp_at_fuzz_cli.py` | HFP AT-command fuzzer using the `rfcomm` CLI tool. |
| `scripts/project-scripts/hicar_gatt_fuzz.py` | HiCar BLE GATT fuzzer for FE35/FE36 services. |
| `scripts/project-scripts/lylink_probe.py` | Lylink protocol probe for port 8299. |
| `scripts/project-scripts/package-offline.sh` | Offline package assembly helper. |
| `scripts/project-scripts/rfcomm_fuzz.py` | Project RFCOMM fuzzer for CarPlay, Android Auto, and HiCar channels. |

## Notes

- Target-side docs and scripts may reference `/tmp`, `/mnt/customer/app`, `/mnt/UDISK`, `192.168.1.101`, and `14:85:54:03:1F:B7`; those are lab defaults.
- Prebuilt binaries were removed from the public `tools/` tree. Build from source when executable artifacts are needed.
- Removed overlap: `cpcp-carplay-sink/`, duplicate script folders, `cpcp/proper-binaries/`, prebuilt binaries, and duplicate RE source snapshots.
