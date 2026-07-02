#!/bin/bash
# Run cpctl from WSL, connecting to dongle's lylinkapp

CPCTL="<WSL_AUTOPRO_DIR>/cpctl/cpctl-linux64-static"
WWW="<WSL_AUTOPRO_DIR>/cpctl/www"
DONGLE="192.168.1.101"

chmod +x "$CPCTL"

echo "[+] Starting cpctl on WSL, connecting to $DONGLE:8299..."
"$CPCTL" -t "$DONGLE" -w "$WWW" &
CPCTL_PID=$!

sleep 3

echo "[+] Testing local web interface..."
curl -s http://localhost:8888/api/info && echo "" || echo "[-] Not responding"

echo "[+] cpctl running as PID $CPCTL_PID"
echo "[+] Web UI: http://localhost:8888"
echo "[+] Press Ctrl+C to stop"

wait $CPCTL_PID
