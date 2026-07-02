/* Simple lylink test - no HTTP server */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "lylink_client.h"

int main(int argc, char *argv[]) {
    const char *host = argc > 1 ? argv[1] : "127.0.0.1";
    int port = argc > 2 ? atoi(argv[2]) : 8299;

    lylink_client_t client;
    lylink_init(&client, host, port);

    printf("[*] Connecting to lylinkapp at %s:%d...\n", host, port);

    if (lylink_connect(&client) < 0) {
        printf("[-] Connection failed\n");
        return 1;
    }

    printf("[+] Connected!\n");

    /* Send a simple command */
    printf("[*] Sending home button...\n");
    if (lylink_send_home(&client) == 0) {
        printf("[+] Home sent successfully\n");
    } else {
        printf("[-] Failed to send home\n");
    }

    sleep(1);

    printf("[*] Sending media play...\n");
    if (lylink_send_media_play(&client) == 0) {
        printf("[+] Play sent successfully\n");
    } else {
        printf("[-] Failed to send play\n");
    }

    lylink_disconnect(&client);
    printf("[+] Disconnected\n");

    return 0;
}
