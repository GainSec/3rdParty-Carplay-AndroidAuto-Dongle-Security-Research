# Findings Directory

This directory collects confirmed findings, leads, and evidence-derived finding summaries for the Mayton AutoPro2 / ly2601 assessment. It is the main technical issue index for readers who want vulnerability detail before reviewing disclosure drafts.

## Files

| File | Covers |
|---|---|
| `findingslist.md` | Canonical confirmed findings copied from the project notes, including reproduction notes, impact, affected components, and evidence pointers. |
| `leads.md` | Research leads, ruled-out hypotheses, incomplete chains, and recommended follow-up work. |
| `evidence-findingslist.md` | Findings summary duplicated from the evidence package, kept for traceability to collected evidence. |
| `evidence-leads.md` | Evidence-side leads summary, kept for traceability to evidence collection. |
| `reqfiles/_refmap.csv` | Manifest produced by the markdown reference harvester for local files linked from Markdown. |

## How To Read

Start with `findingslist.md` for confirmed vulnerabilities, then read `leads.md` for unfinished or ruled-out work. Use `reports/disclosure/DISCLOSURE-PROPER/vendor-security-advisory.md` when you need the vendor-facing version of the same issues.

Firmware-derived credential findings are retained. Personal/API credentials from the research environment should not be added to this public tree.
