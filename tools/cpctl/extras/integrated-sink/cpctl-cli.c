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
