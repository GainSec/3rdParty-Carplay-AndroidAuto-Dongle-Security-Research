# Notes Directory

This directory contains the organized research notes copied from the working project. These notes are closer to the research process than the disclosure reports: they include confirmed findings, ruled-out hypotheses, test plans, attack-surface mapping, reverse-engineering notes, and next-step ideas.

## Main Path

| Path | Covers |
|---|---|
| `NOTES/` | Canonical project notes preserved from the source workspace. |

## Key Files

| File | Covers |
|---|---|
| `NOTES/findingslist.md` | Confirmed findings in working-note form. |
| `NOTES/leads.md` | Leads, status updates, ruled-out paths, and recommended follow-up work. |
| `NOTES/attack-surface.md` | Runtime attack surface across Wi-Fi, Bluetooth, USB, web/CGI, CarPlay, filesystems, and firmware. |
| `NOTES/rfcomm-crash-finding.md` | Detailed RFCOMM persistent DoS finding and reproduction context. |
| `NOTES/cgitestplan.md` | Static and dynamic review plan for `index.cgi`. |
| `NOTES/cdc-mode.md` | USB CDC/A2A mode behavior and command surface. |
| `NOTES/recv-overflow-analysis.md` | Ruled-out `recv()` overflow hypothesis and call-chain analysis. |

## Reading Guidance

Use these notes when you need analyst-level detail. Use `../reports/disclosure/` when you need a vendor-facing narrative, and use `../findings/` when you need the condensed confirmed issue index.
