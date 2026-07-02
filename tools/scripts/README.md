# Tool Scripts

This directory contains operational and research scripts. Duplicate copies from the old `SCRIPTS/` and `evidence-scripts/` folders were removed.

## Layout

| Path | Covers |
|---|---|
| `top-level/` | Scripts that originally lived at the project root. Prefer these for reader-facing examples. |
| `project-scripts/` | Canonical project scripts copied from the original `SCRIPTS/` directory. |
| `collect_refs.py` | Release-local markdown reference harvester. |

## Scripts

| Script | Covers |
|---|---|
| `top-level/bt-unauth-check.py` | Bluetooth unauthenticated RFCOMM access checks and optional HFP DoS validation. |
| `top-level/carplay-shim-deploy.sh` | Deploys carplay-shim and cpctl-expanded artifacts to the dongle. |
| `top-level/gatt-enum.sh` | GATT service, characteristic, and descriptor enumeration. |
| `top-level/rfcomm-capture.sh` | RFCOMM connection attempts with `btmon` capture. |
| `top-level/rfcomm-fuzz.py` | PyBluez RFCOMM fuzzing. |
| `top-level/rfcomm-fuzz-v2.py` | `/dev/rfcomm0` RFCOMM fuzzing. |
| `top-level/rfcomm-hfp-fuzz.py` | HFP RFCOMM fuzzing with USB crash detection. |
| `top-level/run-wifi-and-bt-capture.sh` | Short Wi-Fi plus Bluetooth capture workflow. |
| `top-level/test_recv_overflow.c` | Local C harness for the suspected `recv()` overflow path. |
| `project-scripts/device_crash_monitor.sh` | Device-side `btapp` crash monitor. |
| `project-scripts/device_dmesg_watch.sh` | Device-side kernel message watcher. |
| `project-scripts/hfp_at_fuzz.py` | HFP AT-command fuzzer using PyBluez. |
| `project-scripts/hfp_at_fuzz_cli.py` | HFP AT-command fuzzer using the `rfcomm` CLI. |
| `project-scripts/hicar_gatt_fuzz.py` | HiCar BLE GATT fuzzer. |
| `project-scripts/lylink_probe.py` | Lylink protocol probe for port 8299. |
| `project-scripts/package-offline.sh` | Offline package assembly helper. |
| `project-scripts/rfcomm_fuzz.py` | Project RFCOMM fuzzer for CarPlay, Android Auto, and HiCar channels. |
| `collect_refs.py` | Copies local files linked from markdown into the release reqfiles area. |
