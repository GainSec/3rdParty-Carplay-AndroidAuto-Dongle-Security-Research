#!/usr/bin/env bash
set -euo pipefail

# Connect to known RFCOMM channels (CarPlay, Android Auto, HFP) and capture BT traffic.
# Run on Kali as root. Outputs go to /home/nigel/autopro:
#   - bt-carplay.pcapng (btmon capture)
#   - btmon.log
#   - rfcomm-*.log (per channel attempt)

OUTDIR=/home/nigel/autopro
MAC=${MAC:-14:85:54:03:1F:B7}
IFACE=${IFACE:-hci0}
CHANNELS=(${CHANNELS:-1 2 7})

mkdir -p "$OUTDIR"
rm -f "$OUTDIR"/bt-carplay.pcapng "$OUTDIR"/btmon.log "$OUTDIR"/rfcomm-*.log

echo "[RFCOMM] start btmon capture -> $OUTDIR/bt-carplay.pcapng"
stdbuf -oL -eL btmon -i "$IFACE" -w "$OUTDIR/bt-carplay.pcapng" >"$OUTDIR/btmon.log" 2>&1 &
BT=$!
sleep 2

for ch in "${CHANNELS[@]}"; do
  echo "[RFCOMM] channel $ch -> $OUTDIR/rfcomm-$ch.log"
  timeout 20 rfcomm connect "$IFACE" "$ch" "$MAC" "$ch" \
    >"$OUTDIR/rfcomm-$ch.log" 2>&1 || true
done

echo "[RFCOMM] stopping btmon"
kill "$BT" 2>/dev/null || true
sleep 1

echo "[RFCOMM] outputs:"
ls -lh "$OUTDIR"/bt-carplay.pcapng "$OUTDIR"/btmon.log "$OUTDIR"/rfcomm-*.log 2>/dev/null || true
