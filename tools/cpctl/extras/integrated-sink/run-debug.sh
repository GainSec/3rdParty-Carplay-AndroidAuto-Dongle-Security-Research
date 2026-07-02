#!/bin/bash
HOST="192.168.1.101"

echo "[+] Running cpctl directly with verbose output..."
cat << 'EOF' | nc $HOST 4444 -w 10
cd /tmp/cpcp
ls -la
./cpctl -w ./www
EOF
