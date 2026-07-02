#!/bin/bash
#
# AutoPro CarPlay Control - Offline Deployment
# Run from WSL: ./deploy.sh
#
# Modes:
#   1. WSL Proxy    - cpctl runs locally on WSL, connects to dongle:8299
#   2. Device cpctl - cpctl runs on dongle itself
#   3. Shim Capture - LD_PRELOAD shim for screen/audio capture
#

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
DONGLE_IP="${DONGLE_IP:-192.168.1.101}"
SHELL_PORT="4444"
LYLINK_PORT="8299"

# Binaries
CPCTL_WSL="$SCRIPT_DIR/binaries/wsl/cpctl-linux64-static"
CPCTL_ARM="$SCRIPT_DIR/binaries/dongle/cpctl-static-nopie"
CPCP_ARM="$SCRIPT_DIR/binaries/dongle/cpcp-dynamic"
SHIM_SO="$SCRIPT_DIR/shim/carplay_shim.so"
WWW_DIR="$SCRIPT_DIR/www"
CPCP_WWW_DIR="$SCRIPT_DIR/www-cpcp"

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
NC='\033[0m'

log_info()  { echo -e "${GREEN}[+]${NC} $1"; }
log_warn()  { echo -e "${YELLOW}[!]${NC} $1"; }
log_error() { echo -e "${RED}[-]${NC} $1"; }

check_connectivity() {
    log_info "Checking connectivity to $DONGLE_IP..."

    # Check if dongle is reachable at all
    if ! ping -c 1 -W 2 "$DONGLE_IP" > /dev/null 2>&1; then
        log_error "Cannot ping $DONGLE_IP"
        log_warn "Ensure Windows is connected to MAYTON_Pro2-3C48 hotspot"
        log_warn "Password: 88888888"
        return 1
    fi

    # Check lylinkapp port
    if nc -z -w 3 "$DONGLE_IP" "$LYLINK_PORT" 2>/dev/null; then
        log_info "lylinkapp reachable on $DONGLE_IP:$LYLINK_PORT"
    else
        log_warn "lylinkapp not responding on :$LYLINK_PORT (may need restart)"
    fi

    # Check shell port
    if nc -z -w 3 "$DONGLE_IP" "$SHELL_PORT" 2>/dev/null; then
        log_info "Shell accessible on $DONGLE_IP:$SHELL_PORT"
    else
        log_warn "Shell not accessible on :$SHELL_PORT (upload features unavailable)"
    fi

    return 0
}

setup_upload_cgi() {
    log_info "Setting up upload CGI on dongle..."

    # Create the upload CGI script on the device
    cat << 'UPLOADCGI' | nc -w 3 "$DONGLE_IP" "$SHELL_PORT" > /dev/null 2>&1
mkdir -p /tmp/cpctl
cat > /tmp/ota/www/cgi-bin/upload.cgi << 'SCRIPT'
#!/bin/sh
echo "Content-Type: text/plain"
echo ""
FILENAME="${QUERY_STRING#file=}"
mkdir -p /tmp/cpctl
cat > "/tmp/cpctl/$FILENAME"
chmod +x "/tmp/cpctl/$FILENAME"
echo "OK: /tmp/cpctl/$FILENAME"
SCRIPT
chmod +x /tmp/ota/www/cgi-bin/upload.cgi
UPLOADCGI

    if [ $? -eq 0 ]; then
        log_info "Upload CGI ready"
        return 0
    else
        log_error "Failed to setup upload CGI"
        return 1
    fi
}

upload_file() {
    local src="$1"
    local dest="$2"

    if [[ ! -f "$src" ]]; then
        log_error "Source file not found: $src"
        return 1
    fi

    local size=$(stat -c%s "$src" 2>/dev/null || stat -f%z "$src" 2>/dev/null)
    log_info "Uploading $(basename "$src") ($size bytes)..."

    local result=$(curl -s --connect-timeout 5 --data-binary "@$src" \
        "http://$DONGLE_IP/cgi-bin/upload.cgi?file=$dest")

    if [[ "$result" == OK:* ]]; then
        log_info "Upload successful: $result"
        return 0
    else
        log_error "Upload failed: $result"
        return 1
    fi
}

run_on_dongle() {
    local cmd="$1"
    echo "$cmd" | nc -w 3 "$DONGLE_IP" "$SHELL_PORT" 2>/dev/null
}

# ============================================================================
# Mode 1: WSL Proxy
# ============================================================================
mode_wsl_proxy() {
    log_info "Starting cpctl in WSL proxy mode..."

    if [[ ! -f "$CPCTL_WSL" ]]; then
        log_error "WSL binary not found: $CPCTL_WSL"
        return 1
    fi

    if [[ ! -x "$CPCTL_WSL" ]]; then
        log_info "Making binary executable..."
        chmod +x "$CPCTL_WSL"
    fi

    echo ""
    log_info "Web UI will be at: ${CYAN}http://localhost:8888${NC}"
    log_info "API endpoint: ${CYAN}http://localhost:8888/api/info${NC}"
    log_info "Press Ctrl+C to stop"
    echo ""

    # cpctl looks for ./www in current directory (no -w option)
    cd "$SCRIPT_DIR"
    "$CPCTL_WSL" -t "$DONGLE_IP"
}

# ============================================================================
# Mode 2: Device cpctl
# ============================================================================
mode_device_cpctl() {
    log_info "Deploying cpctl to dongle..."

    if [[ ! -f "$CPCTL_ARM" ]]; then
        log_error "ARM binary not found: $CPCTL_ARM"
        return 1
    fi

    # Setup upload endpoint
    if ! setup_upload_cgi; then
        log_error "Cannot setup upload - shell port $SHELL_PORT not accessible"
        return 1
    fi

    # Upload binary
    if ! upload_file "$CPCTL_ARM" "cpctl"; then
        return 1
    fi

    # Kill any existing cpctl and start new one
    log_info "Starting cpctl on device..."
    run_on_dongle "killall cpctl 2>/dev/null; sleep 1"
    run_on_dongle "/tmp/cpctl/cpctl -p 8888 &"

    sleep 2

    # Verify it's running
    if nc -z -w 2 "$DONGLE_IP" 8888 2>/dev/null; then
        echo ""
        log_info "cpctl running on dongle"
        log_info "Web UI: ${CYAN}http://$DONGLE_IP:8888${NC}"
        log_info "API: ${CYAN}http://$DONGLE_IP:8888/api/info${NC}"
    else
        log_warn "cpctl may not have started - check manually"
    fi
}

# ============================================================================
# Mode 3: Shim Capture
# ============================================================================
mode_shim() {
    log_info "Deploying shim for capture mode..."

    if [[ ! -f "$SHIM_SO" ]]; then
        log_error "Shim not found: $SHIM_SO"
        echo ""
        log_warn "The shim must be built on Kali with musl 1.1.24 toolchain."
        log_warn "See docs/README.md for build instructions."
        echo ""
        return 1
    fi

    # Setup upload endpoint
    if ! setup_upload_cgi; then
        log_error "Cannot setup upload - shell port $SHELL_PORT not accessible"
        return 1
    fi

    # Upload shim as libcarplay.so (gets loaded via LD_LIBRARY_PATH)
    if ! upload_file "$SHIM_SO" "libcarplay.so"; then
        return 1
    fi

    log_info "Restarting lylinkapp with shim..."

    # Kill lylinkapp and restart with LD_LIBRARY_PATH pointing to our shim
    run_on_dongle "killall lylinkapp 2>/dev/null"
    sleep 1
    run_on_dongle "cd /mnt/customer/app && LD_LIBRARY_PATH=/tmp/cpctl:/mnt/customer/app ./lylinkapp &"

    sleep 3

    # Check if shim API is responding
    local status=$(curl -s --connect-timeout 3 "http://$DONGLE_IP:8891/api/status" 2>/dev/null)

    if [[ -n "$status" ]]; then
        echo ""
        log_info "Shim active!"
        log_info "Shim API: ${CYAN}http://$DONGLE_IP:8891${NC}"
        log_info "Status: $status"
    else
        log_warn "Shim may not have loaded - lylinkapp might be using original library"
        log_warn "Check: curl http://$DONGLE_IP:8891/api/status"
    fi
}

# ============================================================================
# Mode 4: cpcp (Full CarPlay Control)
# ============================================================================
mode_cpcp() {
    log_info "Deploying cpcp (full CarPlay control) to dongle..."

    if [[ ! -f "$CPCP_ARM" ]]; then
        log_error "cpcp binary not found: $CPCP_ARM"
        echo ""
        log_warn "cpcp must be built on Kali with musl 1.1.24 toolchain:"
        log_warn "  cd /home/nigel/autopro/cpcp-carplay-sink-20260120"
        log_warn "  make cross-dynamic"
        log_warn "Then copy cpcp-dynamic to binaries/dongle/"
        echo ""
        return 1
    fi

    # Setup upload endpoint
    if ! setup_upload_cgi; then
        log_error "Cannot setup upload - shell port $SHELL_PORT not accessible"
        return 1
    fi

    # Upload cpcp binary
    if ! upload_file "$CPCP_ARM" "cpcp"; then
        return 1
    fi

    # Upload www assets for cpcp if they exist
    if [[ -d "$CPCP_WWW_DIR" ]]; then
        log_info "Uploading cpcp web assets..."
        # Create www directory structure on device
        run_on_dongle "mkdir -p /tmp/cpctl/www/css /tmp/cpctl/www/js"

        # Upload each file
        for f in "$CPCP_WWW_DIR"/*.html; do
            [[ -f "$f" ]] && upload_file "$f" "www/$(basename "$f")"
        done
        for f in "$CPCP_WWW_DIR"/css/*.css; do
            [[ -f "$f" ]] && upload_file "$f" "www/css/$(basename "$f")"
        done
        for f in "$CPCP_WWW_DIR"/js/*.js; do
            [[ -f "$f" ]] && upload_file "$f" "www/js/$(basename "$f")"
        done
    fi

    # Stop lylinkapp (cpcp takes over libcarplay.so directly)
    log_info "Stopping lylinkapp (cpcp will control CarPlay directly)..."
    run_on_dongle "killall lylinkapp cpcp 2>/dev/null"
    sleep 1

    # Start cpcp
    log_info "Starting cpcp on device..."
    run_on_dongle "cd /tmp/cpctl && LD_LIBRARY_PATH=/mnt/customer/app ./cpcp -l /mnt/customer/app/libcarplay.so -p 8890 &"

    sleep 3

    # Verify it's running
    if nc -z -w 2 "$DONGLE_IP" 8890 2>/dev/null; then
        echo ""
        log_info "cpcp running on dongle"
        log_info "Web UI: ${CYAN}http://$DONGLE_IP:8890${NC}"
        log_info "API: ${CYAN}http://$DONGLE_IP:8890/api/info${NC}"
        echo ""
        log_warn "NOTE: lylinkapp is stopped. cpcp controls CarPlay directly."
        log_warn "Use 'restore' mode to return to normal operation."
    else
        log_warn "cpcp may not have started - check manually"
        log_warn "Try: curl http://$DONGLE_IP:8890/api/info"
    fi
}

# ============================================================================
# Mode 5: Restore
# ============================================================================
mode_restore() {
    log_info "Restoring normal lylinkapp operation..."

    # Kill everything
    run_on_dongle "killall cpctl cpcp lylinkapp 2>/dev/null"
    sleep 1

    # Restart lylinkapp normally with proper library path
    run_on_dongle "cd /mnt/customer/app && LD_LIBRARY_PATH=/mnt/customer/app ./lylinkapp &"

    sleep 2

    if nc -z -w 2 "$DONGLE_IP" "$LYLINK_PORT" 2>/dev/null; then
        log_info "lylinkapp restored and running on :$LYLINK_PORT"
    else
        log_warn "lylinkapp may not have restarted properly"
    fi
}

# ============================================================================
# Mode 6: Status
# ============================================================================
mode_status() {
    echo ""
    echo "Service Status for $DONGLE_IP"
    echo "================================"

    echo -n "  Ping:            "
    if ping -c 1 -W 1 "$DONGLE_IP" > /dev/null 2>&1; then
        echo -e "${GREEN}OK${NC}"
    else
        echo -e "${RED}UNREACHABLE${NC}"
    fi

    echo -n "  Shell (:$SHELL_PORT):     "
    if nc -z -w 1 "$DONGLE_IP" "$SHELL_PORT" 2>/dev/null; then
        echo -e "${GREEN}UP${NC}"
    else
        echo -e "${YELLOW}DOWN${NC}"
    fi

    echo -n "  lylinkapp (:$LYLINK_PORT):   "
    if nc -z -w 1 "$DONGLE_IP" "$LYLINK_PORT" 2>/dev/null; then
        echo -e "${GREEN}UP${NC}"
    else
        echo -e "${RED}DOWN${NC}"
    fi

    echo -n "  cpctl (:8888):     "
    if nc -z -w 1 "$DONGLE_IP" 8888 2>/dev/null; then
        echo -e "${GREEN}UP${NC}"
    else
        echo -e "${YELLOW}DOWN${NC}"
    fi

    echo -n "  cpcp (:8890):      "
    if nc -z -w 1 "$DONGLE_IP" 8890 2>/dev/null; then
        echo -e "${GREEN}UP${NC}"
        local info=$(curl -s --connect-timeout 2 "http://$DONGLE_IP:8890/api/info" 2>/dev/null)
        if [[ -n "$info" ]]; then
            echo "                     $info"
        fi
    else
        echo -e "${YELLOW}DOWN${NC}"
    fi

    echo -n "  Shim (:8891):      "
    if nc -z -w 1 "$DONGLE_IP" 8891 2>/dev/null; then
        echo -e "${GREEN}UP${NC}"
        local status=$(curl -s --connect-timeout 2 "http://$DONGLE_IP:8891/api/status" 2>/dev/null)
        if [[ -n "$status" ]]; then
            echo "                     $status"
        fi
    else
        echo -e "${YELLOW}DOWN${NC}"
    fi

    echo ""
}

# ============================================================================
# Menu
# ============================================================================
show_menu() {
    echo ""
    echo -e "${CYAN}╔═══════════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${CYAN}║           AutoPro CarPlay Control - Offline Deploy                ║${NC}"
    echo -e "${CYAN}╠═══════════════════════════════════════════════════════════════════╣${NC}"
    echo -e "${CYAN}║${NC}  Target: $DONGLE_IP                                               ${CYAN}║${NC}"
    echo -e "${CYAN}╠═══════════════════════════════════════════════════════════════════╣${NC}"
    echo -e "${CYAN}║${NC}  ${GREEN}1${NC}. WSL Proxy       Run cpctl locally (via lylinkapp)          ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}                     Web UI: http://localhost:8888                 ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}                                                                   ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  ${GREEN}2${NC}. Device cpctl    Upload cpctl to dongle (via lylinkapp)     ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}                     Web UI: http://$DONGLE_IP:8888              ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}                                                                   ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  ${GREEN}3${NC}. Shim Capture    LD_PRELOAD shim for capture/injection      ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}                     API: http://$DONGLE_IP:8891                 ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}                                                                   ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  ${GREEN}4${NC}. cpcp (Full)     Direct libcarplay.so control (REPLACES     ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}                     lylinkapp) - http://$DONGLE_IP:8890         ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}                                                                   ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  ${YELLOW}5${NC}. Restore         Restart normal lylinkapp                   ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  ${YELLOW}6${NC}. Status          Check running services                     ${CYAN}║${NC}"
    echo -e "${CYAN}║${NC}  ${RED}0${NC}. Exit                                                        ${CYAN}║${NC}"
    echo -e "${CYAN}╚═══════════════════════════════════════════════════════════════════╝${NC}"
    echo ""
}

show_help() {
    echo "Usage: $0 [OPTIONS] [MODE]"
    echo ""
    echo "Options:"
    echo "  -t, --target IP    Set dongle IP (default: 192.168.1.101)"
    echo "  -h, --help         Show this help"
    echo ""
    echo "Modes (can be passed directly):"
    echo "  proxy              Mode 1: WSL proxy (cpctl via lylinkapp)"
    echo "  device             Mode 2: Device cpctl (upload to dongle)"
    echo "  shim               Mode 3: Shim capture (LD_PRELOAD)"
    echo "  cpcp               Mode 4: Full cpcp (replaces lylinkapp)"
    echo "  restore            Mode 5: Restore normal lylinkapp"
    echo "  status             Mode 6: Check service status"
    echo ""
    echo "Environment:"
    echo "  DONGLE_IP          Override target IP"
    echo ""
    echo "Examples:"
    echo "  $0                 Interactive menu"
    echo "  $0 proxy           Start WSL proxy mode"
    echo "  $0 cpcp            Deploy full cpcp suite"
    echo "  $0 -t 10.0.0.1 status"
    echo ""
}

# ============================================================================
# Main
# ============================================================================
main() {
    local direct_mode=""

    # Parse arguments
    while [[ $# -gt 0 ]]; do
        case "$1" in
            -t|--target)
                DONGLE_IP="$2"
                shift 2
                ;;
            -h|--help)
                show_help
                exit 0
                ;;
            proxy|1)
                direct_mode="proxy"
                shift
                ;;
            device|2)
                direct_mode="device"
                shift
                ;;
            shim|3)
                direct_mode="shim"
                shift
                ;;
            cpcp|4)
                direct_mode="cpcp"
                shift
                ;;
            restore|5)
                direct_mode="restore"
                shift
                ;;
            status|6)
                direct_mode="status"
                shift
                ;;
            *)
                log_error "Unknown option: $1"
                show_help
                exit 1
                ;;
        esac
    done

    # Direct mode execution
    if [[ -n "$direct_mode" ]]; then
        case "$direct_mode" in
            proxy)   check_connectivity && mode_wsl_proxy ;;
            device)  check_connectivity && mode_device_cpctl ;;
            shim)    check_connectivity && mode_shim ;;
            cpcp)    check_connectivity && mode_cpcp ;;
            restore) check_connectivity && mode_restore ;;
            status)  mode_status ;;
        esac
        exit $?
    fi

    # Interactive menu
    if ! check_connectivity; then
        echo ""
        read -p "Continue anyway? [y/N] " answer
        if [[ ! "$answer" =~ ^[Yy] ]]; then
            exit 1
        fi
    fi

    while true; do
        show_menu
        read -p "Select mode [0-6]: " choice

        case "$choice" in
            1) mode_wsl_proxy; break ;;
            2) mode_device_cpctl ;;
            3) mode_shim ;;
            4) mode_cpcp ;;
            5) mode_restore ;;
            6) mode_status ;;
            0|q|Q)
                log_info "Goodbye"
                exit 0
                ;;
            *)
                log_warn "Invalid choice: $choice"
                ;;
        esac
    done
}

main "$@"
