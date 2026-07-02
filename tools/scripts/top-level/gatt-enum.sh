#!/usr/bin/env bash
set -euo pipefail

# Enumerate GATT services/characteristics/descriptors from the paired adapter.
# Run this on the Kali host (root). Outputs land in /home/nigel/autopro by default.

OUTDIR=${OUTDIR:-/home/nigel/autopro}
MAC=${1:-14:85:54:03:1F:B7}
IFACE=${IFACE:-hci0}

mkdir -p "$OUTDIR"
rm -f "$OUTDIR"/gatt-primary.txt "$OUTDIR"/gatt-char.txt "$OUTDIR"/gatt-desc.txt

echo "[GATT] ensuring bluetooth stack is up"
systemctl is-active --quiet bluetooth || systemctl restart bluetooth
hciconfig "$IFACE" up || true

echo "[GATT] primary services -> $OUTDIR/gatt-primary.txt"
if ! timeout 15 gatttool -i "$IFACE" -b "$MAC" --primary >"$OUTDIR/gatt-primary.txt"; then
  echo "[!] primary enumeration failed" >>"$OUTDIR/gatt-primary.txt"
fi

echo "[GATT] characteristics -> $OUTDIR/gatt-char.txt"
if ! timeout 20 gatttool -i "$IFACE" -b "$MAC" --characteristics >"$OUTDIR/gatt-char.txt"; then
  echo "[!] characteristics enumeration failed" >>"$OUTDIR/gatt-char.txt"
fi

echo "[GATT] descriptors (full range) -> $OUTDIR/gatt-desc.txt"
if ! timeout 20 gatttool -i "$IFACE" -b "$MAC" --char-desc 0x0001 0xffff >"$OUTDIR/gatt-desc.txt"; then
  echo "[!] descriptor enumeration failed" >>"$OUTDIR/gatt-desc.txt"
fi

echo "[GATT] done; outputs:"
ls -lh "$OUTDIR"/gatt-*.txt
