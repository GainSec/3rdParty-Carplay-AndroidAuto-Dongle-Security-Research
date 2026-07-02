#!/bin/bash
CPCTL="<WSL_AUTOPRO_DIR>/cpctl/cpctl-bullseye"
WWW="<WSL_AUTOPRO_DIR>/cpctl/www"
DONGLE="192.168.1.101"

chmod +x "$CPCTL"

echo "[+] Starting cpctl (Bullseye build) connecting to $DONGLE..."
"$CPCTL" -t "$DONGLE" -w "$WWW" &
sleep 3

echo "[+] Testing..."
curl -s http://localhost:8888/api/info && echo "" || echo "[-] Failed"
