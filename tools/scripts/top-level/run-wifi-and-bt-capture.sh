#!/usr/bin/env bash
set -euo pipefail

# Short BT + Wi-Fi capture after pairing.
# Run this on the Kali host. Outputs go to /home/nigel/autopro:
#   - bt-carplay.pcapng (btmon)
#   - btmon.log
#   - wifi-carplay-01.* (airodump-ng)

OUTDIR=/home/nigel/autopro
MAC=14:85:54:03:1F:B7

echo "[CAP] cleanup old captures"
pkill btmon 2>/dev/null || true
rm -f /tmp/bt-carplay.pcapng /tmp/btmon.log /tmp/bt-scan.txt /tmp/wifi-carplay-01.* /tmp/wifi-carplay-*.cap /tmp/wifi-carplay-*.pcap /tmp/wifi-carplay-*.csv /tmp/wifi-carplay-*.log.csv /tmp/wifi-carplay-*.netxml /tmp/wifi-carplay-*.kismet.* /tmp/airodump.log
mkdir -p "$OUTDIR"
rm -f "$OUTDIR"/bt-carplay.pcapng "$OUTDIR"/btmon.log "$OUTDIR"/bt-scan.txt "$OUTDIR"/wifi-carplay-01.* "$OUTDIR"/wifi-carplay-*.cap "$OUTDIR"/wifi-carplay-*.pcap "$OUTDIR"/wifi-carplay-*.csv "$OUTDIR"/wifi-carplay-*.log.csv "$OUTDIR"/wifi-carplay-*.netxml "$OUTDIR"/wifi-carplay-*.kismet.*
cd "$OUTDIR"

cleanup() {
  kill "$BT" 2>/dev/null || true
  pkill airodump-ng 2>/dev/null || true
}
trap cleanup EXIT INT TERM

echo "[CAP] start btmon"
stdbuf -oL -eL btmon -i hci0 -w "$OUTDIR/bt-carplay.pcapng" >"$OUTDIR/btmon.log" 2>&1 &
BT=$!
sleep 2
if ! pgrep -x btmon >/dev/null; then
  echo "[CAP] btmon failed to start"; exit 1
fi

echo "[CAP] bluetooth status:"
bluetoothctl info "$MAC" | grep -E 'Paired|Trusted|Connected' || true

echo "[CAP] Wi-Fi monitor (30s)"
timeout 30 airodump-ng -w "$OUTDIR/wifi-carplay" --band abg wlan0 >/dev/null 2>&1 || true

echo "[CAP] stop btmon"
kill "$BT" 2>/dev/null || true
sleep 1

echo "[CAP] capture files:"
ls -lh "$OUTDIR"/bt-carplay.pcapng "$OUTDIR"/btmon.log "$OUTDIR"/wifi-carplay-01.* 2>/dev/null || true
