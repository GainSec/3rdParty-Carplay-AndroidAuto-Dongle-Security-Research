#!/bin/sh
#
# device_dmesg_watch.sh - Watch kernel messages for crashes
#
# Run on device:
#   /tmp/dmesg_watch.sh
#

echo "[*] dmesg Watcher - looking for crashes"
echo "[*] Started at $(date)"
echo ""

# Use dmesg -w if available, otherwise poll
if dmesg -w >/dev/null 2>&1; then
    echo "[*] Using dmesg -w (streaming mode)"
    dmesg -w | while read line; do
        case "$line" in
            *segfault*|*SEGV*|*fault*|*Oops*|*panic*|*killed*|*btapp*)
                echo "[!] $(date '+%H:%M:%S') $line"
                ;;
        esac
    done
else
    echo "[*] Using polling mode (dmesg -w not available)"
    LAST_LINE=""
    while true; do
        CURRENT=$(dmesg | tail -1)
        if [ "$CURRENT" != "$LAST_LINE" ]; then
            NEW_LINES=$(dmesg | tail -20)
            echo "$NEW_LINES" | grep -iE 'segfault|SEGV|fault|Oops|panic|killed|btapp' | while read line; do
                echo "[!] $(date '+%H:%M:%S') $line"
            done
            LAST_LINE="$CURRENT"
        fi
        sleep 1
    done
fi
