#!/bin/bash
# deploy-nc.sh - Deploy cpcp via bind shell (port 4444)
# Usage: ./deploy-nc.sh [binary] [host]
#
# Works WITHOUT base64 on device - uses printf hex escapes
# Device needs: printf, cat, chmod (all standard busybox)

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
CPCP_DIR="$(dirname "$SCRIPT_DIR")"

BINARY="${1:-${CPCP_DIR}/cpcp}"
HOST="${2:-192.168.1.101}"
PORT=4444

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

log() { echo -e "${GREEN}[+]${NC} $1"; }
warn() { echo -e "${YELLOW}[!]${NC} $1"; }
error() { echo -e "${RED}[-]${NC} $1"; exit 1; }

[ ! -f "${BINARY}" ] && error "Binary not found: ${BINARY}"

BINARY_SIZE=$(stat -f%z "${BINARY}" 2>/dev/null || stat -c%s "${BINARY}" 2>/dev/null)
log "Deploying cpcp to ${HOST} via bind shell..."
log "Binary: ${BINARY} (${BINARY_SIZE} bytes)"

# Check if we can connect
log "Testing connection to ${HOST}:${PORT}..."
if ! nc -z -w2 "${HOST}" "${PORT}" 2>/dev/null; then
    error "Cannot connect to ${HOST}:${PORT} - is the device on and bind shell running?"
fi
log "Connected!"

# Convert binary to printf-compatible hex escape format
# This creates: printf '\x7f\x45\x4c\x46...' > file
log "Converting binary to hex (this may take a moment)..."

# Function to convert file to printf hex commands (chunked for shell limits)
convert_to_printf_chunks() {
    local file="$1"
    local outfile="$2"
    local chunk_size=500  # bytes per printf command

    local total_size=$(stat -f%z "${file}" 2>/dev/null || stat -c%s "${file}" 2>/dev/null)
    local offset=0

    echo "cat /dev/null > ${outfile}"

    while [ $offset -lt $total_size ]; do
        local hex=$(dd if="${file}" bs=1 skip=$offset count=$chunk_size 2>/dev/null | xxd -p | tr -d '\n' | sed 's/\(..\)/\\x\1/g')
        echo "printf '${hex}' >> ${outfile}"
        offset=$((offset + chunk_size))
    done
}

# Create temp file with all commands
CMDFILE=$(mktemp)
trap "rm -f ${CMDFILE}" EXIT

{
    echo "echo '=== cpcp deployment starting ==='"
    echo "mkdir -p /tmp/cpcp/www/css /tmp/cpcp/www/js"

    # Transfer binary
    log "Generating binary transfer commands..." >&2
    convert_to_printf_chunks "${BINARY}" "/tmp/cpcp/cpcp"

    echo "chmod +x /tmp/cpcp/cpcp"
    echo "ls -la /tmp/cpcp/cpcp"

    # Transfer web files (these are small, can do in one shot)
    for webfile in "www/index.html" "www/css/cpcp.css" "www/js/cpcp.js"; do
        local_file="${CPCP_DIR}/${webfile}"
        if [ -f "${local_file}" ]; then
            log "Adding ${webfile}..." >&2
            hex=$(xxd -p "${local_file}" | tr -d '\n' | sed 's/\(..\)/\\x\1/g')
            echo "printf '${hex}' > /tmp/cpcp/${webfile}"
        fi
    done

    echo "echo '=== Files transferred ==='"
    echo "ls -la /tmp/cpcp/"
    echo "ls -la /tmp/cpcp/www/"
    echo "md5sum /tmp/cpcp/cpcp"

} > "${CMDFILE}"

# Count commands for progress
NUM_CMDS=$(wc -l < "${CMDFILE}")
log "Sending ${NUM_CMDS} commands..."

# Send commands through bind shell
warn "This will take a while for large binaries..."
cat "${CMDFILE}" | nc "${HOST}" "${PORT}"

log "Transfer complete!"
log ""
log "To start cpcp, connect and run:"
log "  nc ${HOST} ${PORT}"
log "  killall lylinkapp 2>/dev/null; cd /tmp/cpcp && ./cpcp -w ./www &"
log ""
log "Then access: http://${HOST}:8890"
