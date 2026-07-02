#!/bin/bash
# carplay-shim-deploy.sh - Deploy carplay-shim and cpctl-expanded to dongle
#
# Run from winbox WSL: ./carplay-shim-deploy.sh [shim|cpctl|all]
#
# Prerequisites:
# - Connect to MAYTON hotspot (MAYTON_Pro2-xxxx)
# - Dongle at 192.168.1.101
#

set -e

DONGLE_IP="192.168.1.101"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

log() { echo -e "${GREEN}[+]${NC} $1"; }
warn() { echo -e "${YELLOW}[!]${NC} $1"; }
err() { echo -e "${RED}[-]${NC} $1"; exit 1; }

check_connection() {
    log "Checking connection to dongle..."
    if ! ping -c 1 -W 2 $DONGLE_IP >/dev/null 2>&1; then
        err "Cannot reach dongle at $DONGLE_IP. Are you connected to MAYTON hotspot?"
    fi
    log "Dongle reachable"
}

deploy_shim() {
    log "Deploying carplay-shim..."

    # Upload shim library
    scp "$SCRIPT_DIR/shim/libcarplay.so" root@$DONGLE_IP:/tmp/

    log "Shim deployed to /tmp/libcarplay.so"
    log "To activate, run on dongle:"
    echo "  killall lylinkapp"
    echo "  cd /mnt/customer/app"
    echo "  LD_LIBRARY_PATH=/tmp:/mnt/customer/app ./lylinkapp &"
}

deploy_cpctl() {
    log "Deploying cpctl-expanded..."

    # Create directory and upload
    ssh root@$DONGLE_IP "mkdir -p /tmp/cpctl/www/css /tmp/cpctl/www/js"
    scp "$SCRIPT_DIR/cpctl/cpctl" root@$DONGLE_IP:/tmp/cpctl/
    scp "$SCRIPT_DIR/cpctl/www/index.html" root@$DONGLE_IP:/tmp/cpctl/www/
    scp "$SCRIPT_DIR/cpctl/www/css/"*.css root@$DONGLE_IP:/tmp/cpctl/www/css/
    scp "$SCRIPT_DIR/cpctl/www/js/"*.js root@$DONGLE_IP:/tmp/cpctl/www/js/
    ssh root@$DONGLE_IP "chmod +x /tmp/cpctl/cpctl"

    log "cpctl deployed to /tmp/cpctl/"
    log "To start, run on dongle:"
    echo "  cd /tmp/cpctl && ./cpctl &"
    log "Access web UI at http://$DONGLE_IP:8888/"
}

restart_with_shim() {
    log "Restarting lylinkapp with shim..."
    ssh root@$DONGLE_IP "killall lylinkapp 2>/dev/null || true; sleep 1; cd /mnt/customer/app && LD_LIBRARY_PATH=/tmp:/mnt/customer/app ./lylinkapp &"
    log "lylinkapp restarted with shim"
}

start_cpctl() {
    log "Starting cpctl..."
    ssh root@$DONGLE_IP "killall cpctl 2>/dev/null || true; sleep 1; cd /tmp/cpctl && ./cpctl &"
    log "cpctl started on port 8888"
}

get_logs() {
    log "Fetching shim logs..."
    ssh root@$DONGLE_IP "cat /tmp/carplay_shim.log 2>/dev/null || echo 'No logs yet'"
}

get_config() {
    log "Fetching CreateCarPlay config..."
    scp root@$DONGLE_IP:/tmp/carplay_config.bin /tmp/ 2>/dev/null && xxd /tmp/carplay_config.bin || echo "No config yet"
}

usage() {
    echo "Usage: $0 [command]"
    echo ""
    echo "Commands:"
    echo "  shim      - Deploy carplay-shim (libcarplay.so)"
    echo "  cpctl     - Deploy cpctl-expanded"
    echo "  all       - Deploy both"
    echo "  restart   - Restart lylinkapp with shim"
    echo "  start     - Start cpctl service"
    echo "  logs      - Fetch shim logs"
    echo "  config    - Fetch CreateCarPlay config hexdump"
    echo ""
    echo "Typical workflow:"
    echo "  1. $0 all"
    echo "  2. $0 restart"
    echo "  3. $0 start"
    echo "  4. Connect iPhone"
    echo "  5. $0 logs && $0 config"
}

case "${1:-help}" in
    shim)
        check_connection
        deploy_shim
        ;;
    cpctl)
        check_connection
        deploy_cpctl
        ;;
    all)
        check_connection
        deploy_shim
        deploy_cpctl
        ;;
    restart)
        check_connection
        restart_with_shim
        ;;
    start)
        check_connection
        start_cpctl
        ;;
    logs)
        check_connection
        get_logs
        ;;
    config)
        check_connection
        get_config
        ;;
    *)
        usage
        ;;
esac
