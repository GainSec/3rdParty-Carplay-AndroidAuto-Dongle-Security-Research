#!/bin/bash
#
# CarPlay USB Sink - Test Script
# Run on Kali box to simulate a car head unit
#
# Usage: ./run-sink.sh [options]
#

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SINK_BIN="$SCRIPT_DIR/carplay-sink"
OUTPUT_DIR="/tmp/carplay_capture_$(date +%Y%m%d_%H%M%S)"
DEVICE_IP="${DEVICE_IP:-192.168.1.101}"
SHIM_PORT=8891

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

log() {
    echo -e "${GREEN}[+]${NC} $1"
}

warn() {
    echo -e "${YELLOW}[!]${NC} $1"
}

error() {
    echo -e "${RED}[!]${NC} $1"
}

# Check for root
check_root() {
    if [ "$EUID" -ne 0 ]; then
        warn "Not running as root. USB access may fail."
        warn "Consider: sudo $0 $@"
        echo ""
    fi
}

# Check if binary exists
check_binary() {
    if [ ! -f "$SINK_BIN" ]; then
        error "carplay-sink not found at $SINK_BIN"
        log "Building..."
        cd "$SCRIPT_DIR" && make sink
    fi
}

# Check libusb
check_libusb() {
    if ! ldconfig -p | grep -q libusb-1.0; then
        error "libusb-1.0 not found"
        log "Install with: sudo apt install libusb-1.0-0"
        exit 1
    fi
}

# Check for dongle
check_dongle() {
    log "Checking for dongle (VID:05ac PID:12a8)..."
    if lsusb | grep -q "05ac:12a8"; then
        log "Dongle found!"
        lsusb | grep "05ac:12a8"
        return 0
    else
        warn "Dongle not found. Connect the MAYTON Pro2 via USB."
        return 1
    fi
}

# Check shim status on dongle
check_shim() {
    log "Checking shim status on dongle..."
    if curl -s --connect-timeout 2 "http://$DEVICE_IP:$SHIM_PORT/api/status" 2>/dev/null; then
        echo ""
        return 0
    else
        warn "Could not reach shim API at $DEVICE_IP:$SHIM_PORT"
        warn "Make sure the shim is running on the dongle"
        return 1
    fi
}

# Run sink in phase 1 mode (detect only)
run_phase1() {
    log "Running Phase 1 (detect and open only)..."
    mkdir -p "$OUTPUT_DIR"
    "$SINK_BIN" -p -v -o "$OUTPUT_DIR" 2>&1 | tee "$OUTPUT_DIR/sink.log"
}

# Run sink with full data capture
run_full() {
    log "Running full capture mode..."
    log "Output directory: $OUTPUT_DIR"
    mkdir -p "$OUTPUT_DIR"
    "$SINK_BIN" -v -o "$OUTPUT_DIR" 2>&1 | tee "$OUTPUT_DIR/sink.log"
}

# Show endpoint info only
show_endpoints() {
    log "Showing USB endpoints..."
    if check_dongle; then
        # Get bus and device number
        BUS_DEV=$(lsusb | grep "05ac:12a8" | head -1 | awk '{print $2 ":" $4}' | tr -d ':')
        BUS=$(echo $BUS_DEV | cut -c1-3)
        DEV=$(echo $BUS_DEV | cut -c4-6)

        log "Device at Bus $BUS Device $DEV"

        # Show verbose USB info
        if [ -f "/sys/bus/usb/devices/$BUS-$DEV/bConfigurationValue" ]; then
            log "Current config: $(cat /sys/bus/usb/devices/$BUS-$DEV/bConfigurationValue 2>/dev/null || echo 'unknown')"
        fi

        # Use lsusb -v for detailed info
        log "Detailed endpoint info:"
        lsusb -v -d 05ac:12a8 2>/dev/null | grep -E "(bNumEndpoints|bEndpointAddress|bmAttributes|wMaxPacketSize|bInterfaceClass|bInterfaceSubClass|bInterfaceProtocol)"
    fi
}

# Show help
show_help() {
    echo "CarPlay USB Sink - Test Script"
    echo ""
    echo "Usage: $0 [command]"
    echo ""
    echo "Commands:"
    echo "  phase1    Run Phase 1 only (detect, open, claim interfaces)"
    echo "  full      Run full capture mode with data recording"
    echo "  check     Check for dongle and shim status"
    echo "  endpoints Show USB endpoint information"
    echo "  build     Build the carplay-sink binary"
    echo "  help      Show this help"
    echo ""
    echo "Environment:"
    echo "  DEVICE_IP    Dongle IP address (default: 192.168.1.101)"
    echo ""
    echo "Examples:"
    echo "  sudo $0 phase1   # Test Phase 1 detection"
    echo "  sudo $0 full     # Full capture mode"
    echo "  $0 check         # Check prerequisites"
}

# Main
main() {
    check_root
    check_libusb

    case "${1:-help}" in
        phase1)
            check_binary
            check_dongle || exit 1
            run_phase1
            ;;
        full)
            check_binary
            check_dongle || exit 1
            run_full
            ;;
        check)
            check_dongle
            echo ""
            check_shim
            ;;
        endpoints)
            show_endpoints
            ;;
        build)
            cd "$SCRIPT_DIR" && make sink
            ;;
        help|--help|-h)
            show_help
            ;;
        *)
            error "Unknown command: $1"
            show_help
            exit 1
            ;;
    esac
}

main "$@"
