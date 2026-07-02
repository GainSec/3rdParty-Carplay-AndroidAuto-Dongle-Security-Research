#!/bin/bash
HOST="192.168.1.101"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

echo "[+] Uploading cpctl-static..."
curl -s --data-binary "@${SCRIPT_DIR}/cpctl-static" "http://${HOST}/cgi-bin/upload.cgi?file=cpctl"
echo ""

echo "[+] Uploading web files..."
curl -s --data-binary "@${SCRIPT_DIR}/www/index.html" "http://${HOST}/cgi-bin/upload.cgi?file=www/index.html"
echo ""
curl -s --data-binary "@${SCRIPT_DIR}/www/css/cpctl.css" "http://${HOST}/cgi-bin/upload.cgi?file=www/css/cpctl.css"
echo ""
curl -s --data-binary "@${SCRIPT_DIR}/www/js/cpctl.js" "http://${HOST}/cgi-bin/upload.cgi?file=www/js/cpctl.js"
echo ""

echo "[+] Creating start script..."
printf '#!/bin/sh\ncd /tmp/cpcp\nexec ./cpctl -w ./www 2>&1\n' | curl -s --data-binary @- "http://${HOST}/cgi-bin/upload.cgi?file=run-cpctl.sh"
echo ""

echo "[+] Starting cpctl..."
echo "/tmp/cpcp/run-cpctl.sh" | nc $HOST 4444 -w 3 &
sleep 3

echo "[+] Checking cpctl on port 8888..."
curl -s "http://${HOST}:8888/api/info" && echo "" || echo "[-] Not responding"
