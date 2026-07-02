#!/bin/bash
HOST="192.168.1.101"

echo "[+] Testing cpctl on different port (9999)..."
cat << 'EOF' | nc $HOST 4444 -w 10
cd /mnt/UDISK
./cpctl -p 8299 2>&1
EOF
