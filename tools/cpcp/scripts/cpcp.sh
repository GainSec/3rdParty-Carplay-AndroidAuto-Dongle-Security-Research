#!/bin/sh
# cpcp - CarPlay Direct Control Service startup script
# Deploy to /mnt/UDISK/cpcp/ on target device
#
# IMPORTANT: This service replaces lylinkapp!
# Only one process can own the CarPlay session at a time.

CPCP_DIR="${CPCP_DIR:-/mnt/UDISK/cpcp}"
CPCP_BIN="$CPCP_DIR/cpcp"
CPCP_PID="/tmp/cpcp.pid"
CPCP_LOG="/tmp/cpcp.log"

# libcarplay.so location (extracted from firmware)
LIBCARPLAY_PATH="/tmp/spinor/app/libcarplay.so"

# Device configuration
BT_MAC="${BT_MAC:-14:85:54:03:1F:B7}"
DEVICE_ID="${DEVICE_ID:-cpcp-device}"

# HTTP port
PORT="${PORT:-8890}"

stop_lylinkapp() {
    if pgrep -x "lylinkapp" > /dev/null 2>&1; then
        echo "Stopping lylinkapp (required for cpcp)..."
        killall lylinkapp 2>/dev/null
        sleep 1
        # Force kill if still running
        killall -9 lylinkapp 2>/dev/null
        sleep 1
    fi
}

start() {
    if [ -f "$CPCP_PID" ]; then
        pid=$(cat "$CPCP_PID")
        if kill -0 "$pid" 2>/dev/null; then
            echo "cpcp already running (PID $pid)"
            return 1
        fi
        rm -f "$CPCP_PID"
    fi

    if [ ! -x "$CPCP_BIN" ]; then
        echo "Error: $CPCP_BIN not found or not executable"
        return 1
    fi

    if [ ! -f "$LIBCARPLAY_PATH" ]; then
        echo "Error: $LIBCARPLAY_PATH not found"
        echo "Make sure the firmware is properly extracted"
        return 1
    fi

    # Stop lylinkapp first - CRITICAL!
    stop_lylinkapp

    echo "Starting cpcp..."
    echo "  Library: $LIBCARPLAY_PATH"
    echo "  BT MAC:  $BT_MAC"
    echo "  Device:  $DEVICE_ID"
    echo "  Port:    $PORT"

    cd "$CPCP_DIR"
    "$CPCP_BIN" \
        -l "$LIBCARPLAY_PATH" \
        -b "$BT_MAC" \
        -d "$DEVICE_ID" \
        -p "$PORT" \
        > "$CPCP_LOG" 2>&1 &

    echo $! > "$CPCP_PID"
    sleep 1

    # Verify it started
    if [ -f "$CPCP_PID" ]; then
        pid=$(cat "$CPCP_PID")
        if kill -0 "$pid" 2>/dev/null; then
            echo "cpcp started (PID $pid)"
            echo ""
            echo "Web interface:"
            # Try to get IP address
            ip=$(ip addr show wlan0 2>/dev/null | grep 'inet ' | awk '{print $2}' | cut -d/ -f1)
            if [ -z "$ip" ]; then
                ip=$(ip addr show eth0 2>/dev/null | grep 'inet ' | awk '{print $2}' | cut -d/ -f1)
            fi
            if [ -n "$ip" ]; then
                echo "  http://$ip:$PORT"
            else
                echo "  http://<device-ip>:$PORT"
            fi
            return 0
        fi
    fi

    echo "Error: cpcp failed to start"
    echo "Check log: cat $CPCP_LOG"
    return 1
}

stop() {
    if [ -f "$CPCP_PID" ]; then
        pid=$(cat "$CPCP_PID")
        echo "Stopping cpcp (PID $pid)..."
        kill "$pid" 2>/dev/null
        sleep 1
        kill -9 "$pid" 2>/dev/null
        rm -f "$CPCP_PID"
        echo "cpcp stopped"
    else
        echo "cpcp not running"
        # Try to find and kill anyway
        pkill -f "$CPCP_BIN" 2>/dev/null
    fi
}

restart() {
    stop
    sleep 2
    start
}

status() {
    if [ -f "$CPCP_PID" ]; then
        pid=$(cat "$CPCP_PID")
        if kill -0 "$pid" 2>/dev/null; then
            echo "cpcp is running (PID $pid)"

            # Check if lylinkapp is also running (conflict!)
            if pgrep -x "lylinkapp" > /dev/null 2>&1; then
                echo "WARNING: lylinkapp is also running! This may cause conflicts."
            fi

            return 0
        fi
    fi
    echo "cpcp is not running"

    # Show lylinkapp status
    if pgrep -x "lylinkapp" > /dev/null 2>&1; then
        echo "lylinkapp is running (normal CarPlay mode)"
    fi

    return 1
}

log() {
    if [ -f "$CPCP_LOG" ]; then
        tail -100 "$CPCP_LOG"
    else
        echo "No log file found"
    fi
}

follow() {
    if [ -f "$CPCP_LOG" ]; then
        tail -f "$CPCP_LOG"
    else
        echo "No log file found"
    fi
}

# Restore normal operation (start lylinkapp again)
restore() {
    stop
    echo "Starting lylinkapp (normal mode)..."
    if [ -x "/tmp/spinor/app/lylinkapp" ]; then
        /tmp/spinor/app/lylinkapp &
        sleep 1
        if pgrep -x "lylinkapp" > /dev/null 2>&1; then
            echo "lylinkapp started (normal CarPlay restored)"
        else
            echo "Warning: lylinkapp may have failed to start"
        fi
    else
        echo "Error: /tmp/spinor/app/lylinkapp not found"
    fi
}

case "$1" in
    start)
        start
        ;;
    stop)
        stop
        ;;
    restart)
        restart
        ;;
    status)
        status
        ;;
    log)
        log
        ;;
    follow)
        follow
        ;;
    restore)
        restore
        ;;
    *)
        echo "cpcp - CarPlay Direct Control Service"
        echo ""
        echo "Usage: $0 {start|stop|restart|status|log|follow|restore}"
        echo ""
        echo "Commands:"
        echo "  start    Start cpcp (stops lylinkapp automatically)"
        echo "  stop     Stop cpcp"
        echo "  restart  Restart cpcp"
        echo "  status   Show running status"
        echo "  log      Show recent log entries"
        echo "  follow   Follow log in real-time"
        echo "  restore  Stop cpcp and restart lylinkapp"
        echo ""
        echo "Environment variables:"
        echo "  BT_MAC      Bluetooth MAC (default: $BT_MAC)"
        echo "  DEVICE_ID   Device ID (default: $DEVICE_ID)"
        echo "  PORT        HTTP port (default: $PORT)"
        exit 1
        ;;
esac
