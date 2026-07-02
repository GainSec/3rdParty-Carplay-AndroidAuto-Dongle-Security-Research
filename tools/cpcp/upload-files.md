# MAYTON Pro2 - File Upload Method

How to transfer binary files to the dongle.

## Overview

**Problem:** The dongle lacks SSH, SCP, wget, curl, and nc. Heredocs through the bind shell only work for text files.

**Solution:** Create a custom CGI script on the device that receives HTTP POST data and saves it to disk.

## How It Works

The dongle runs BusyBox httpd with this configuration:

| Component | Path | Description |
|-----------|------|-------------|
| Document Root | `/tmp/ota/www/` | Static files served here |
| CGI Directory | `/tmp/ota/www/cgi-bin/` | Scripts executed on request |
| Web Server Port | `80` | Standard HTTP |

When you access `http://192.168.1.101/cgi-bin/upload.cgi`, httpd:

1. Maps the URL to `/tmp/ota/www/cgi-bin/upload.cgi`
2. Sees it's executable in cgi-bin directory
3. Runs it as a CGI script
4. Passes POST body to stdin, query string as `$QUERY_STRING`

---

## Step 1: Create upload.cgi

> **Note:** upload.cgi lives in `/tmp/` (tmpfs) so it must be recreated after each reboot.

From Kali (connected to dongle hotspot MAYTON_Pro2-3C48, password: 88888888):

```bash
cat << "EOF" | nc 192.168.1.101 4444 -w 3
cat > /tmp/ota/www/cgi-bin/upload.cgi << "SCRIPT"
#!/bin/sh
echo "Content-Type: text/plain"
echo ""
FILENAME="${QUERY_STRING#file=}"
if [ -z "$FILENAME" ]; then
    echo "ERROR: no file param"
    exit 1
fi
mkdir -p "$(dirname "/tmp/cpcp/$FILENAME")"
cat > "/tmp/cpcp/$FILENAME"
chmod +x "/tmp/cpcp/$FILENAME"
echo "OK: $FILENAME"
SCRIPT
chmod +x /tmp/ota/www/cgi-bin/upload.cgi
EOF
```

### Verify upload.cgi was created:

```bash
echo "cat /tmp/ota/www/cgi-bin/upload.cgi" | nc 192.168.1.101 4444 -w 2
```

### List existing CGI scripts:

```bash
echo "ls -la /tmp/ota/www/cgi-bin/" | nc 192.168.1.101 4444 -w 2
```

---

## Step 2: Upload Binary Files

Once upload.cgi exists, use curl to POST binary data:

```bash
# Upload cpcp binary
curl -s --data-binary @/home/nigel/autopro/cpcp/cpcp \
  "http://192.168.1.101/cgi-bin/upload.cgi?file=cpcp"

# Upload web files
curl -s --data-binary @/home/nigel/autopro/cpcp/www/index.html \
  "http://192.168.1.101/cgi-bin/upload.cgi?file=www/index.html"

curl -s --data-binary @/home/nigel/autopro/cpcp/www/css/cpcp.css \
  "http://192.168.1.101/cgi-bin/upload.cgi?file=www/css/cpcp.css"

curl -s --data-binary @/home/nigel/autopro/cpcp/www/js/cpcp.js \
  "http://192.168.1.101/cgi-bin/upload.cgi?file=www/js/cpcp.js"
```

### Verify files were uploaded:

```bash
echo "ls -la /tmp/cpcp/" | nc 192.168.1.101 4444 -w 2
echo "ls -la /tmp/cpcp/www/" | nc 192.168.1.101 4444 -w 2
```

---

## Step 3: Run cpcp

```bash
echo "killall lylinkapp 2>/dev/null; cd /tmp/cpcp && ./cpcp -w ./www &" | nc 192.168.1.101 4444 -w 2
```

### Verify it's running:

```bash
# Check process
echo "ps | grep cpcp" | nc 192.168.1.101 4444 -w 2

# Test API
curl http://192.168.1.101:8890/api/info

# Access web UI
# Open browser to: http://192.168.1.101:8890
```

---

## Alternative: Persistent Storage

**Persistent partition:** `/mnt/UDISK` (jffs2, ~832KB free, survives reboots)

To save to persistent storage instead of /tmp, modify upload.cgi to use `/mnt/UDISK/cpcp/`:

```bash
cat << "EOF" | nc 192.168.1.101 4444 -w 3
cat > /tmp/ota/www/cgi-bin/upload.cgi << "SCRIPT"
#!/bin/sh
echo "Content-Type: text/plain"
echo ""
FILENAME="${QUERY_STRING#file=}"
if [ -z "$FILENAME" ]; then
    echo "ERROR: no file param"
    exit 1
fi
mkdir -p "$(dirname "/mnt/UDISK/cpcp/$FILENAME")"
cat > "/mnt/UDISK/cpcp/$FILENAME"
chmod +x "/mnt/UDISK/cpcp/$FILENAME"
echo "OK: $FILENAME"
SCRIPT
chmod +x /tmp/ota/www/cgi-bin/upload.cgi
EOF
```

> **Warning:** /mnt/UDISK only has ~832KB free. The cpcp binary is ~170KB so it fits, but be mindful of space.

---

## Complete Deployment Script

Run this from Kali to deploy cpcp in one go:

```bash
#!/bin/bash
# deploy-cpcp.sh - Deploy cpcp to MAYTON Pro2

HOST="192.168.1.101"
CPCP_DIR="/home/nigel/autopro/cpcp"

echo "[+] Creating upload.cgi..."
cat << "EOF" | nc $HOST 4444 -w 3
cat > /tmp/ota/www/cgi-bin/upload.cgi << "SCRIPT"
#!/bin/sh
echo "Content-Type: text/plain"
echo ""
FILENAME="${QUERY_STRING#file=}"
mkdir -p "$(dirname "/tmp/cpcp/$FILENAME")"
cat > "/tmp/cpcp/$FILENAME"
chmod +x "/tmp/cpcp/$FILENAME"
echo "OK: $FILENAME"
SCRIPT
chmod +x /tmp/ota/www/cgi-bin/upload.cgi
EOF

sleep 1

echo "[+] Uploading cpcp binary..."
curl -s --data-binary @${CPCP_DIR}/cpcp "http://${HOST}/cgi-bin/upload.cgi?file=cpcp"

echo "[+] Uploading web files..."
curl -s --data-binary @${CPCP_DIR}/www/index.html "http://${HOST}/cgi-bin/upload.cgi?file=www/index.html"
curl -s --data-binary @${CPCP_DIR}/www/css/cpcp.css "http://${HOST}/cgi-bin/upload.cgi?file=www/css/cpcp.css"
curl -s --data-binary @${CPCP_DIR}/www/js/cpcp.js "http://${HOST}/cgi-bin/upload.cgi?file=www/js/cpcp.js"

echo "[+] Starting cpcp..."
echo "killall lylinkapp 2>/dev/null; cd /tmp/cpcp && ./cpcp -w ./www &" | nc $HOST 4444 -w 2

sleep 2
echo "[+] Verifying..."
curl -s http://${HOST}:8890/api/info

echo "[+] Done! Access http://${HOST}:8890"
```

---

## Troubleshooting

| Issue | Solution |
|-------|----------|
| `nc: connection refused` | Not connected to dongle hotspot, or bind shell not running |
| `curl: (7) Failed to connect` | httpd not running or wrong IP |
| `404 Not Found` | upload.cgi doesn't exist - recreate it |
| `ERROR: no file param` | Missing `?file=filename` in URL |
| `Permission denied` | upload.cgi not executable - run chmod +x |
| Binary doesn't run | Check architecture with `file cpcp` - must be ARM32 |

---

## History

This method was originally devised to transfer the cpctl binary (900KB) to the dongle. The device lacks standard transfer tools (SSH, wget, nc), so a custom CGI script was created via the bind shell to receive HTTP POST uploads.

Session: January 18, 2026 - cpctl deployment
