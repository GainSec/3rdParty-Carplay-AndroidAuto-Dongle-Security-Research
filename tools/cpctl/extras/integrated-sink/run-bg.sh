#!/bin/bash
HOST="192.168.1.101"

echo "[+] Running cpctl in background with nohup..."
cat << 'EOF' | nc $HOST 4444 -w 5
cd /tmp/cpcp
nohup ./cpctl -w ./www > /tmp/cpctl.log 2>&1 &
sleep 2
cat /tmp/cpctl.log
ps | grep cpctl
EOF

sleep 3
echo ""
echo "[+] Checking port 8888..."
curl -s "http://${HOST}:8888/api/info" && echo "" || echo "[-] Not responding"
