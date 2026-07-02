#!/bin/sh
# cpctl - CarPlay Web Control Service startup script
# Deploy to /mnt/UDISK/cpctl/ on target device

CPCTL_DIR="${CPCTL_DIR:-/mnt/UDISK/cpctl}"
CPCTL_BIN="$CPCTL_DIR/cpctl"
CPCTL_PID="/tmp/cpctl.pid"
CPCTL_LOG="/tmp/cpctl.log"

# lylinkapp runs on localhost:8299
LYLINK_HOST="127.0.0.1"
LYLINK_PORT="8299"

start() {
    if [ -f "$CPCTL_PID" ]; then
        pid=$(cat "$CPCTL_PID")
        if kill -0 "$pid" 2>/dev/null; then
            echo "cpctl already running (PID $pid)"
            return 1
        fi
        rm -f "$CPCTL_PID"
    fi

    if [ ! -x "$CPCTL_BIN" ]; then
        echo "Error: $CPCTL_BIN not found or not executable"
        return 1
    fi

    echo "Starting cpctl..."
    cd "$CPCTL_DIR"
    "$CPCTL_BIN" -t "$LYLINK_HOST" -p "$LYLINK_PORT" > "$CPCTL_LOG" 2>&1 &
    echo $! > "$CPCTL_PID"
    echo "cpctl started (PID $(cat $CPCTL_PID))"
    echo "Web interface: http://$(ip addr show wlan0 2>/dev/null | grep 'inet ' | awk '{print $2}' | cut -d/ -f1):8888"
}

stop() {
    if [ -f "$CPCTL_PID" ]; then
        pid=$(cat "$CPCTL_PID")
        echo "Stopping cpctl (PID $pid)..."
        kill "$pid" 2>/dev/null
        rm -f "$CPCTL_PID"
        echo "cpctl stopped"
    else
        echo "cpctl not running"
    fi
}

restart() {
    stop
    sleep 1
    start
}

status() {
    if [ -f "$CPCTL_PID" ]; then
        pid=$(cat "$CPCTL_PID")
        if kill -0 "$pid" 2>/dev/null; then
            echo "cpctl is running (PID $pid)"
            return 0
        fi
    fi
    echo "cpctl is not running"
    return 1
}

log() {
    if [ -f "$CPCTL_LOG" ]; then
        tail -50 "$CPCTL_LOG"
    else
        echo "No log file"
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
    *)
        echo "Usage: $0 {start|stop|restart|status|log}"
        exit 1
        ;;
esac
