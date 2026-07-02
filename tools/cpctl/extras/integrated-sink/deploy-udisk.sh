#!/bin/bash
HOST="192.168.1.101"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

echo "[+] Uploading cpctl to UDISK via modified CGI..."
# Create a CGI that writes to UDISK
cat << 'EOF' | nc $HOST 4444 -w 5
cat > /tmp/ota/www/cgi-bin/udisk.cgi << 'SCRIPT'
#!/bin/sh
echo "Content-Type: text/plain"
echo ""
FILENAME="${QUERY_STRING#file=}"
cat > "/mnt/UDISK/$FILENAME"
chmod +x "/mnt/UDISK/$FILENAME"
echo "OK: /mnt/UDISK/$FILENAME"
SCRIPT
chmod +x /tmp/ota/www/cgi-bin/udisk.cgi
EOF

sleep 1

echo "[+] Uploading cpctl-static-nopie to UDISK..."
curl -s --data-binary "@${SCRIPT_DIR}/cpctl-static-nopie" "http://${HOST}/cgi-bin/udisk.cgi?file=cpctl"
echo ""

echo "[+] Checking..."
cat << 'EOF' | nc $HOST 4444 -w 3
ls -la /mnt/UDISK/cpctl
EOF

echo "[+] Running cpctl from UDISK..."
cat << 'EOF' | nc $HOST 4444 -w 8
cd /mnt/UDISK
./cpctl -w /tmp/cpcp/www > /tmp/cpctl.log 2>&1 &
sleep 3
cat /tmp/cpctl.log
ps | grep -v grep | grep cpctl
EOF

sleep 2
echo ""
echo "[+] Testing..."
curl -s "http://${HOST}:8888/api/info" && echo "" || echo "[-] Not responding"
