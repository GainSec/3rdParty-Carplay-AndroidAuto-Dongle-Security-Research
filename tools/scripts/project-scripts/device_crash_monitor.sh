#!/bin/sh
#
# device_crash_monitor.sh - Crash detection for btapp
#
# Deploy to device via:
#   cat device_crash_monitor.sh | nc 192.168.1.101 4444
#   # Then on device: cat > /tmp/crash_monitor.sh && chmod +x /tmp/crash_monitor.sh
#
# Run on device:
#   /tmp/crash_monitor.sh
#

LOG="/tmp/crash_monitor.log"
BTAPP_NAME="btapp"

echo "[*] btapp Crash Monitor" | tee $LOG
echo "[*] Started at $(date)" | tee -a $LOG
echo "" | tee -a $LOG

# Get initial PID
BTAPP_PID=$(pgrep -o $BTAPP_NAME)

if [ -z "$BTAPP_PID" ]; then
    echo "[!] btapp not running!" | tee -a $LOG
    exit 1
fi

echo "[*] Monitoring btapp PID: $BTAPP_PID" | tee -a $LOG
echo "[*] Press Ctrl+C to stop" | tee -a $LOG
echo "" | tee -a $LOG

CRASH_COUNT=0

while true; do
    # Check if btapp is still running with same PID
    if ! kill -0 $BTAPP_PID 2>/dev/null; then
        CRASH_TIME=$(date "+%Y-%m-%d %H:%M:%S")
        CRASH_COUNT=$((CRASH_COUNT + 1))

        echo "" | tee -a $LOG
        echo "========================================" | tee -a $LOG
        echo "[!] CRASH DETECTED #$CRASH_COUNT at $CRASH_TIME" | tee -a $LOG
        echo "========================================" | tee -a $LOG

        # Capture dmesg
        echo "" | tee -a $LOG
        echo "[*] Last kernel messages:" | tee -a $LOG
        dmesg | tail -30 | tee -a $LOG

        # Check for new btapp instance
        sleep 1
        NEW_PID=$(pgrep -o $BTAPP_NAME)

        if [ -n "$NEW_PID" ]; then
            echo "" | tee -a $LOG
            echo "[*] btapp restarted as PID: $NEW_PID" | tee -a $LOG
            BTAPP_PID=$NEW_PID
        else
            echo "" | tee -a $LOG
            echo "[!] btapp did NOT restart!" | tee -a $LOG
            echo "[!] Device may need power cycle" | tee -a $LOG
        fi

        echo "" | tee -a $LOG
    fi

    sleep 0.5
done
