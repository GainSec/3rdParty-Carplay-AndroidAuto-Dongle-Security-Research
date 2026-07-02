#!/bin/bash
# build-swu.sh - Build SWU package for cpcp deployment
# Usage: ./build-swu.sh [binary_path] [output_name]
#
# This creates an SWU package that can be uploaded to the device via:
#   curl -X POST -F "file=@cpcp-deploy.swu" "http://192.168.1.101/cgi-bin/index.cgi?id=upload"

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
CPCP_DIR="$(dirname "$SCRIPT_DIR")"
DIST_DIR="${CPCP_DIR}/dist"

BINARY="${1:-${DIST_DIR}/cpcp}"
OUTPUT="${2:-${DIST_DIR}/cpcp-deploy.swu}"
TEMP_DIR=$(mktemp -d)

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
NC='\033[0m'

log() { echo -e "${GREEN}[+]${NC} $1"; }
error() { echo -e "${RED}[-]${NC} $1"; exit 1; }

cleanup() {
    rm -rf "${TEMP_DIR}"
}
trap cleanup EXIT

# Check binary exists
[ ! -f "${BINARY}" ] && error "Binary not found: ${BINARY}"

# Check it's an ARM binary
file "${BINARY}" | grep -q "ARM" || error "Binary doesn't appear to be ARM: $(file "${BINARY}")"

log "Building SWU package for cpcp deployment..."
log "Binary: ${BINARY} ($(ls -lh "${BINARY}" | awk '{print $5}'))"
log "Output: ${OUTPUT}"

# Create sw-description
cat > "${TEMP_DIR}/sw-description" << 'EOF'
software = {
    version = "2.0.0";
    ly_project_name = "ly2601";

    stable = {
        upgrade_recovery = {
            scripts: (
                {
                    filename = "deploy-cpcp.sh";
                    type = "shellscript";
                }
            );
        };
    };
};
EOF

# Base64 encode the binary
log "Encoding binary as base64..."
B64_BINARY=$(base64 < "${BINARY}")

# Base64 encode web files if they exist
B64_INDEX=""
B64_CSS=""
B64_JS=""

if [ -f "${CPCP_DIR}/www/index.html" ]; then
    B64_INDEX=$(base64 < "${CPCP_DIR}/www/index.html")
    log "Including www/index.html"
fi
if [ -f "${CPCP_DIR}/www/css/cpcp.css" ]; then
    B64_CSS=$(base64 < "${CPCP_DIR}/www/css/cpcp.css")
    log "Including www/css/cpcp.css"
fi
if [ -f "${CPCP_DIR}/www/js/cpcp.js" ]; then
    B64_JS=$(base64 < "${CPCP_DIR}/www/js/cpcp.js")
    log "Including www/js/cpcp.js"
fi

# Create deploy script with embedded binary
cat > "${TEMP_DIR}/deploy-cpcp.sh" << 'SCRIPT_START'
#!/bin/sh
# cpcp deployment script - runs during SWU update
# Extracts embedded base64 binary and starts cpcp

DEPLOY_DIR="/tmp/cpcp"
LOG="/tmp/cpcp-deploy.log"

log() {
    echo "[$(date)] $1" >> "$LOG"
    echo "$1"
}

log "=== cpcp deployment starting ==="

# Create directories
mkdir -p "${DEPLOY_DIR}/www/css"
mkdir -p "${DEPLOY_DIR}/www/js"

# Decode and extract binary
log "Extracting cpcp binary..."
cat << 'BINARY_EOF' | base64 -d > "${DEPLOY_DIR}/cpcp"
SCRIPT_START

# Append base64 binary
echo "${B64_BINARY}" >> "${TEMP_DIR}/deploy-cpcp.sh"

cat >> "${TEMP_DIR}/deploy-cpcp.sh" << 'SCRIPT_MID1'
BINARY_EOF

chmod +x "${DEPLOY_DIR}/cpcp"
log "Binary extracted: $(ls -l ${DEPLOY_DIR}/cpcp)"

SCRIPT_MID1

# Add web files if available
if [ -n "${B64_INDEX}" ]; then
    cat >> "${TEMP_DIR}/deploy-cpcp.sh" << 'SCRIPT_INDEX'
# Extract index.html
cat << 'INDEX_EOF' | base64 -d > "${DEPLOY_DIR}/www/index.html"
SCRIPT_INDEX
    echo "${B64_INDEX}" >> "${TEMP_DIR}/deploy-cpcp.sh"
    echo "INDEX_EOF" >> "${TEMP_DIR}/deploy-cpcp.sh"
fi

if [ -n "${B64_CSS}" ]; then
    cat >> "${TEMP_DIR}/deploy-cpcp.sh" << 'SCRIPT_CSS'
# Extract cpcp.css
cat << 'CSS_EOF' | base64 -d > "${DEPLOY_DIR}/www/css/cpcp.css"
SCRIPT_CSS
    echo "${B64_CSS}" >> "${TEMP_DIR}/deploy-cpcp.sh"
    echo "CSS_EOF" >> "${TEMP_DIR}/deploy-cpcp.sh"
fi

if [ -n "${B64_JS}" ]; then
    cat >> "${TEMP_DIR}/deploy-cpcp.sh" << 'SCRIPT_JS'
# Extract cpcp.js
cat << 'JS_EOF' | base64 -d > "${DEPLOY_DIR}/www/js/cpcp.js"
SCRIPT_JS
    echo "${B64_JS}" >> "${TEMP_DIR}/deploy-cpcp.sh"
    echo "JS_EOF" >> "${TEMP_DIR}/deploy-cpcp.sh"
fi

# Add final script section
cat >> "${TEMP_DIR}/deploy-cpcp.sh" << 'SCRIPT_END'

log "Web files extracted"

# Kill lylinkapp to release CarPlay resources
log "Stopping lylinkapp..."
killall lylinkapp 2>/dev/null || true
sleep 2

# Start cpcp
log "Starting cpcp..."
cd "${DEPLOY_DIR}"
./cpcp -w ./www > /tmp/cpcp.log 2>&1 &
CPCP_PID=$!
sleep 1

# Verify it started
if kill -0 $CPCP_PID 2>/dev/null; then
    log "cpcp started successfully (PID: $CPCP_PID)"
    log "Access at http://192.168.1.101:8890"
else
    log "ERROR: cpcp failed to start, check /tmp/cpcp.log"
fi

log "=== cpcp deployment complete ==="
SCRIPT_END

chmod +x "${TEMP_DIR}/deploy-cpcp.sh"

# Build CPIO archive (newc format)
log "Creating CPIO archive..."
cd "${TEMP_DIR}"
echo -e "sw-description\ndeploy-cpcp.sh" | cpio -o -H newc > "${TEMP_DIR}/archive.cpio" 2>/dev/null

# Add magic header and create final SWU
log "Adding SWU magic header..."
mkdir -p "$(dirname "${OUTPUT}")"
printf '\xaa\x55\xa5\x5a' > "${OUTPUT}"
cat "${TEMP_DIR}/archive.cpio" >> "${OUTPUT}"

log "SWU package created: ${OUTPUT}"
log "Size: $(ls -lh "${OUTPUT}" | awk '{print $5}')"
log ""
log "Deploy with:"
log "  curl -X POST -F \"file=@${OUTPUT}\" \"http://192.168.1.101/cgi-bin/index.cgi?id=upload\""
