# Evidence Directory

This directory contains curated evidence that remains in the default Release copy: logs, scans, extracted configuration text, reverse-engineering writeups, and evidence manifests. It does not contain raw firmware images, SPI dumps, extracted root filesystems, payload packages, or shared-library blobs.

## Contents

| Path | Covers |
|---|---|
| `configs/` | Text configuration extracted from the target, including startup scripts, system metadata, Wi-Fi config, and firmware-derived credential files. |
| `logs/` | Bluetooth, RFCOMM, HFP, and runtime logs collected during testing. |
| `scans/` | LAN, SDP, and GATT enumeration outputs. |
| `re/` | Reverse-engineering summaries for `libcarplay`, `lylinkapp`, and related attack surface. |
| `manifests/` | Evidence inventory, evidence-side findings, leads, plans, and checksum records from the original evidence package. |

## Relationship To Excluded Artifacts

The original evidence set included binary dumps, extracted filesystems, and payload material. Those are not present in the public tree. Use the retained notes and reports for context; retrieve raw artifacts only from a controlled private workspace when explicitly approved.
