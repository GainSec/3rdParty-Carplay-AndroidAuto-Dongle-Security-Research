#!/bin/bash
#
# cpctl-deploy.sh - Deploy and run CarPlay control CLI
#
# Usage: ./cpctl-deploy.sh [dongle_ip]
#
# This script:
# 1. Builds the lylink CLI tool (if needed)
# 2. Sets up the upload CGI on the dongle (for file transfers)
# 3. Verifies connectivity to lylinkapp
# 4. Launches interactive CLI mode
#

set -e

# Configuration
DONGLE_IP="${1:-192.168.1.101}"
LYLINK_PORT="8299"
SHELL_PORT="4444"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
CLI_BIN="$SCRIPT_DIR/cpctl-cli"
CLI_SRC="$SCRIPT_DIR/cpctl-cli.c"

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

log_info() { echo -e "${GREEN}[+]${NC} $1"; }
log_warn() { echo -e "${YELLOW}[!]${NC} $1"; }
log_error() { echo -e "${RED}[-]${NC} $1"; }

# Check if we can reach the dongle
check_connectivity() {
    log_info "Checking connectivity to $DONGLE_IP..."

    if ! nc -z -w 3 "$DONGLE_IP" "$LYLINK_PORT" 2>/dev/null; then
        log_error "Cannot reach lylinkapp on $DONGLE_IP:$LYLINK_PORT"
        log_warn "Make sure:"
        log_warn "  1. Windows is connected to MAYTON_Pro2 WiFi hotspot"
        log_warn "  2. Dongle is powered on"
        log_warn "  3. lylinkapp is running (check with: echo ps | nc $DONGLE_IP $SHELL_PORT)"
        return 1
    fi

    log_info "lylinkapp is accessible on port $LYLINK_PORT"
    return 0
}

# Setup upload CGI on dongle (for future file transfers)
setup_upload_cgi() {
    log_info "Setting up upload CGI on dongle..."

    cat << 'EOF' | nc -w 5 "$DONGLE_IP" "$SHELL_PORT" > /dev/null 2>&1
cat > /tmp/ota/www/cgi-bin/upload.cgi << 'SCRIPT'
#!/bin/sh
echo "Content-Type: text/plain"
echo ""
FILENAME="${QUERY_STRING#file=}"
DEST="/tmp/cpctl/$FILENAME"
mkdir -p "$(dirname "$DEST")"
cat > "$DEST"
chmod +x "$DEST"
echo "OK: $DEST"
SCRIPT
chmod +x /tmp/ota/www/cgi-bin/upload.cgi
mkdir -p /tmp/cpctl
EOF

    # Verify CGI works
    if curl -s "http://$DONGLE_IP/cgi-bin/upload.cgi?file=test" <<< "test" | grep -q "OK"; then
        log_info "Upload CGI ready"
        return 0
    else
        log_warn "Upload CGI setup may have failed (non-critical)"
        return 0
    fi
}

# Build CLI tool if needed
build_cli() {
    if [[ -f "$CLI_BIN" ]] && [[ -x "$CLI_BIN" ]]; then
        log_info "CLI tool already exists: $CLI_BIN"
        return 0
    fi

    log_info "Building CLI tool..."

    # Check if source exists
    if [[ ! -f "$CLI_SRC" ]]; then
        log_error "CLI source not found: $CLI_SRC"
        log_info "Creating CLI source..."
        create_cli_source
    fi

    # Try to compile
    if command -v gcc &> /dev/null; then
        gcc -Wall -O2 -I "$SCRIPT_DIR/src" -o "$CLI_BIN" "$CLI_SRC" "$SCRIPT_DIR/src/lylink_client.c" 2>/dev/null
        if [[ $? -eq 0 ]]; then
            log_info "CLI tool built successfully"
            return 0
        fi
    fi

    log_error "Failed to build CLI tool"
    log_warn "Try building manually or use Docker"
    return 1
}

# Create the CLI source file
create_cli_source() {
    cat > "$CLI_SRC" << 'CLISRC'
/*
 * cpctl-cli - CarPlay Control CLI
 * Interactive command-line interface for controlling CarPlay via lylinkapp
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include "lylink_client.h"

static lylink_client_t client;
static volatile int running = 1;

void sigint_handler(int sig) {
    (void)sig;
    running = 0;
    printf("\nExiting...\n");
}

void print_help(void) {
    printf("\n");
    printf("CarPlay Control CLI Commands:\n");
    printf("────────────────────────────────────────────────────\n");
    printf("  Navigation:\n");
    printf("    home          - Press home button\n");
    printf("    back          - Press back button\n");
    printf("\n");
    printf("  Media:\n");
    printf("    play          - Play/resume media\n");
    printf("    pause         - Pause media\n");
    printf("    next          - Next track\n");
    printf("    prev          - Previous track\n");
    printf("\n");
    printf("  Siri:\n");
    printf("    siri          - Activate Siri\n");
    printf("    siri-stop     - Deactivate Siri\n");
    printf("\n");
    printf("  Phone:\n");
    printf("    answer        - Answer incoming call\n");
    printf("    hangup        - Hang up call\n");
    printf("\n");
    printf("  Knob:\n");
    printf("    left [n]      - Rotate knob left (n times, default 1)\n");
    printf("    right [n]     - Rotate knob right (n times, default 1)\n");
    printf("    click         - Press knob\n");
    printf("\n");
    printf("  Touch:\n");
    printf("    tap X Y       - Tap at coordinates (0-800, 0-480)\n");
    printf("    swipe X1 Y1 X2 Y2 - Swipe from (X1,Y1) to (X2,Y2)\n");
    printf("\n");
    printf("  Session:\n");
    printf("    fg            - Bring CarPlay to foreground\n");
    printf("    bg            - Send CarPlay to background\n");
    printf("\n");
    printf("  Other:\n");
    printf("    status        - Show connection status\n");
    printf("    reconnect     - Reconnect to lylinkapp\n");
    printf("    help          - Show this help\n");
    printf("    quit/exit     - Exit CLI\n");
    printf("────────────────────────────────────────────────────\n");
    printf("\n");
}

int do_tap(int x, int y) {
    if (lylink_send_touch(&client, x, y, LYLINK_TOUCH_DOWN, 0) < 0) return -1;
    usleep(50000);
    return lylink_send_touch(&client, x, y, LYLINK_TOUCH_UP, 0);
}

int do_swipe(int x1, int y1, int x2, int y2) {
    int steps = 10;
    int dx = (x2 - x1) / steps;
    int dy = (y2 - y1) / steps;

    if (lylink_send_touch(&client, x1, y1, LYLINK_TOUCH_DOWN, 0) < 0) return -1;

    for (int i = 1; i <= steps; i++) {
        usleep(20000);
        if (lylink_send_touch(&client, x1 + dx*i, y1 + dy*i, LYLINK_TOUCH_MOVE, 0) < 0) return -1;
    }

    usleep(20000);
    return lylink_send_touch(&client, x2, y2, LYLINK_TOUCH_UP, 0);
}

int process_command(char *line) {
    char cmd[64] = {0};
    int arg1 = 0, arg2 = 0, arg3 = 0, arg4 = 0;
    int ret = 0;

    if (sscanf(line, "%63s %d %d %d %d", cmd, &arg1, &arg2, &arg3, &arg4) < 1) {
        return 0;
    }

    // Navigation
    if (strcmp(cmd, "home") == 0) {
        ret = lylink_send_home(&client);
    } else if (strcmp(cmd, "back") == 0) {
        ret = lylink_send_back(&client);
    }
    // Media
    else if (strcmp(cmd, "play") == 0) {
        ret = lylink_send_media_play(&client);
    } else if (strcmp(cmd, "pause") == 0) {
        ret = lylink_send_media_pause(&client);
    } else if (strcmp(cmd, "next") == 0) {
        ret = lylink_send_media_next(&client);
    } else if (strcmp(cmd, "prev") == 0) {
        ret = lylink_send_media_prev(&client);
    }
    // Siri
    else if (strcmp(cmd, "siri") == 0) {
        ret = lylink_send_siri(&client, 1);
    } else if (strcmp(cmd, "siri-stop") == 0) {
        ret = lylink_send_siri(&client, 0);
    }
    // Phone
    else if (strcmp(cmd, "answer") == 0) {
        ret = lylink_send_phone_answer(&client);
    } else if (strcmp(cmd, "hangup") == 0) {
        ret = lylink_send_phone_hangup(&client);
    }
    // Knob
    else if (strcmp(cmd, "left") == 0) {
        int n = arg1 > 0 ? arg1 : 1;
        ret = lylink_send_knob(&client, -1, n);
    } else if (strcmp(cmd, "right") == 0) {
        int n = arg1 > 0 ? arg1 : 1;
        ret = lylink_send_knob(&client, 1, n);
    } else if (strcmp(cmd, "click") == 0) {
        ret = lylink_send_packet(&client, LYLINK_CHAN_HID, LYLINK_HID_KNOB_PRESS, NULL, 0);
    }
    // Touch
    else if (strcmp(cmd, "tap") == 0) {
        if (arg1 >= 0 && arg1 <= 800 && arg2 >= 0 && arg2 <= 480) {
            ret = do_tap(arg1, arg2);
        } else {
            printf("Invalid coordinates. Use: tap X Y (0-800, 0-480)\n");
            return 0;
        }
    } else if (strcmp(cmd, "swipe") == 0) {
        ret = do_swipe(arg1, arg2, arg3, arg4);
    }
    // Session
    else if (strcmp(cmd, "fg") == 0) {
        ret = lylink_send_foreground(&client);
    } else if (strcmp(cmd, "bg") == 0) {
        ret = lylink_send_background(&client);
    }
    // Utility
    else if (strcmp(cmd, "status") == 0) {
        printf("Connected: %s\n", lylink_is_connected(&client) ? "yes" : "no");
        printf("Host: %s:%d\n", client.host, client.port);
        return 0;
    } else if (strcmp(cmd, "reconnect") == 0) {
        lylink_disconnect(&client);
        ret = lylink_connect(&client);
        if (ret == 0) printf("Reconnected\n");
    } else if (strcmp(cmd, "help") == 0 || strcmp(cmd, "?") == 0) {
        print_help();
        return 0;
    } else if (strcmp(cmd, "quit") == 0 || strcmp(cmd, "exit") == 0 || strcmp(cmd, "q") == 0) {
        running = 0;
        return 0;
    } else if (strlen(cmd) > 0) {
        printf("Unknown command: %s (type 'help' for commands)\n", cmd);
        return 0;
    } else {
        return 0;
    }

    if (ret < 0) {
        printf("Command failed (connection lost?)\n");
    } else {
        printf("OK\n");
    }

    return ret;
}

int main(int argc, char *argv[]) {
    const char *host = "192.168.1.101";
    int port = 8299;
    char line[256];

    // Parse args
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-t") == 0 && i+1 < argc) {
            host = argv[++i];
        } else if (strcmp(argv[i], "-p") == 0 && i+1 < argc) {
            port = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [-t host] [-p port]\n", argv[0]);
            printf("  -t host  lylinkapp host (default: 192.168.1.101)\n");
            printf("  -p port  lylinkapp port (default: 8299)\n");
            return 0;
        }
    }

    signal(SIGINT, sigint_handler);

    printf("CarPlay Control CLI\n");
    printf("Connecting to %s:%d...\n", host, port);

    lylink_init(&client, host, port);

    if (lylink_connect(&client) < 0) {
        fprintf(stderr, "Failed to connect to lylinkapp\n");
        return 1;
    }

    printf("Connected! Type 'help' for commands.\n\n");

    while (running) {
        printf("cpctl> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            break;
        }

        // Remove newline
        line[strcspn(line, "\n")] = 0;

        process_command(line);
    }

    lylink_disconnect(&client);
    return 0;
}
CLISRC
    log_info "CLI source created: $CLI_SRC"
}

# Run the CLI
run_cli() {
    log_info "Starting CarPlay Control CLI..."
    echo ""

    "$CLI_BIN" -t "$DONGLE_IP" -p "$LYLINK_PORT"
}

# Main
main() {
    echo ""
    echo "╔═══════════════════════════════════════════════════════╗"
    echo "║         CarPlay Control Deployment Script             ║"
    echo "╚═══════════════════════════════════════════════════════╝"
    echo ""

    # Step 1: Check connectivity
    if ! check_connectivity; then
        exit 1
    fi

    # Step 2: Setup upload CGI (optional, for future use)
    setup_upload_cgi

    # Step 3: Build CLI if needed
    if ! build_cli; then
        log_error "Cannot proceed without CLI tool"
        exit 1
    fi

    # Step 4: Run CLI
    run_cli
}

main "$@"
