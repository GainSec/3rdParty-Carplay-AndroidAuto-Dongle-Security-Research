# Integrated Sink cpctl Extras

These files were the unique, non-duplicate pieces from the former nested `tools/cpcp-carplay-sink/cpctl/` copy. The duplicate cpctl source, web assets, Civetweb files, and protocol client files were removed because the canonical copies live in `../../`.

## Files

| File | Covers |
|---|---|
| `cpctl-cli.c` | Command-line Lylink/CarPlay control client. |
| `cpctl-cli.md` | Usage notes for `cpctl-cli`. |
| `cpctl-deploy.sh` | Helper that builds/deploys `cpctl-cli` material. |
| `deploy-cpctl.sh`, `deploy-nopie.sh`, `deploy-udisk.sh` | Historical deployment helpers. |
| `run-*.sh` | Historical local/WSL/device run helpers. |
| `check-www.sh`, `test-port.sh` | Diagnostics for web assets and service ports. |
| `lylink_test.c` | C-based Lylink protocol test client. |

Use the source and web assets in `../../` when rebuilding or updating cpctl itself.
