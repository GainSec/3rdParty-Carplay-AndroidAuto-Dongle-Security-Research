#!/bin/bash
HOST="192.168.1.101"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

echo "[+] Uploading cpctl-static-nopie..."
curl -s --data-binary "@${SCRIPT_DIR}/cpctl-static-nopie" "http://${HOST}/cgi-bin/upload.cgi?file=cpctl"
echo ""

echo "[+] Running cpctl..."
cat << 'EOF' | nc $HOST 4444 -w 8
cd /tmp/cpcp
./cpctl -w ./www > /tmp/cpctl.log 2>&1 &
sleep 3
cat /tmp/cpctl.log
ps | grep -v grep | grep cpctl
netstat -tlnp | grep 8888
EOF

sleep 2
echo ""
echo "[+] Testing port 8888..."
curl -s "http://${HOST}:8888/api/info" && echo "" || echo "[-] Not responding"
