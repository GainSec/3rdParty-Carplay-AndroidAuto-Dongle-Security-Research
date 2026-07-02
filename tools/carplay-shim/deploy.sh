#!/bin/bash
# deploy.sh - Deploy carplay-shim to MAYTON Pro2 dongle via winbox
#
# Usage: ./deploy.sh [build|deploy|restart|logs|all]
#
# This script:
# 1. Builds on Kali (cross-compilation)
# 2. Deploys via winbox WSL
# 3. Restarts lylinkapp with shim
#

set -e

KALI_HOST="kali"
KALI_PATH="/home/nigel/autopro/carplay-shim"
WINBOX_PATH="autopro-offline"
DONGLE_IP="192.168.1.101"
SHIM_FILE="libcarplay.so"

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

log() { echo -e "${GREEN}[+]${NC} $1"; }
warn() { echo -e "${YELLOW}[!]${NC} $1"; }
err() { echo -e "${RED}[-]${NC} $1"; }

build() {
    log "Building on Kali..."
    ssh $KALI_HOST "cd $KALI_PATH && make clean && make"
    log "Build complete"
}

deploy() {
    log "Copying shim from Kali to local..."
    scp $KALI_HOST:$KALI_PATH/$SHIM_FILE /tmp/$SHIM_FILE

    log "Deploying via winbox..."
    # This assumes winbox deploy.sh handles the actual dongle deployment
    warn "Manual step: Upload /tmp/$SHIM_FILE to dongle via winbox"
    warn "Run on winbox WSL: cd ~/$WINBOX_PATH && ./deploy.sh shim"
}

restart_lylinkapp() {
    log "Restarting lylinkapp with shim..."
    ssh $KALI_HOST "ssh root@$DONGLE_IP 'killall lylinkapp 2>/dev/null || true; sleep 1; cd /mnt/customer/app && LD_LIBRARY_PATH=/tmp:/mnt/customer/app ./lylinkapp &'"
    log "lylinkapp restarted with LD_LIBRARY_PATH=/tmp:/mnt/customer/app"
}

get_logs() {
    log "Fetching shim logs from dongle..."
    ssh $KALI_HOST "ssh root@$DONGLE_IP 'cat /tmp/carplay_shim.log 2>/dev/null || echo \"No logs yet\"'"
}

get_config() {
    log "Fetching CreateCarPlay config dump..."
    ssh $KALI_HOST "scp root@$DONGLE_IP:/tmp/carplay_config.bin /tmp/carplay_config.bin 2>/dev/null && xxd /tmp/carplay_config.bin || echo 'No config dump yet'"
}

get_delegate() {
    log "Fetching delegate struct dump..."
    ssh $KALI_HOST "scp root@$DONGLE_IP:/tmp/carplay_delegate.bin /tmp/carplay_delegate.bin 2>/dev/null && xxd /tmp/carplay_delegate.bin || echo 'No delegate dump yet'"
}

status() {
    log "Checking shim status..."
    ssh $KALI_HOST "ssh root@$DONGLE_IP 'curl -s http://127.0.0.1:8891/api/status 2>/dev/null || echo \"Shim not running\"'"
}

usage() {
    echo "Usage: $0 [command]"
    echo ""
    echo "Commands:"
    echo "  build      - Build shim on Kali"
    echo "  deploy     - Deploy shim to dongle via winbox"
    echo "  restart    - Restart lylinkapp with shim enabled"
    echo "  logs       - Fetch /tmp/carplay_shim.log"
    echo "  config     - Fetch /tmp/carplay_config.bin hexdump"
    echo "  delegate   - Fetch /tmp/carplay_delegate.bin hexdump"
    echo "  status     - Check shim HTTP status"
    echo "  all        - Build, deploy, restart"
    echo ""
    echo "Typical workflow:"
    echo "  1. $0 build"
    echo "  2. $0 deploy (then manually upload via winbox)"
    echo "  3. $0 restart"
    echo "  4. Connect iPhone"
    echo "  5. $0 logs && $0 config"
}

case "${1:-help}" in
    build)
        build
        ;;
    deploy)
        deploy
        ;;
    restart)
        restart_lylinkapp
        ;;
    logs)
        get_logs
        ;;
    config)
        get_config
        ;;
    delegate)
        get_delegate
        ;;
    status)
        status
        ;;
    all)
        build
        deploy
        restart_lylinkapp
        ;;
    *)
        usage
        ;;
esac
