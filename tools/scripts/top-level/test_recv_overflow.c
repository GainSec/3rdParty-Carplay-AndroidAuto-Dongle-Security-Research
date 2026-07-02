/*
 * Test harness for btapp recv() overflow
 * Simulates the vulnerable code path at fcn.00085dc8
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

/* Simulate the vulnerable function behavior */
/* recv() is called with size 0xffff into buffer */
#define VULN_RECV_SIZE 0xffff

/* Test with smaller buffer to trigger overflow */
#define TEST_BUFFER_SIZE 256

int test_overflow(int sock) {
    char buffer[TEST_BUFFER_SIZE];  /* Small buffer */
    ssize_t received;
    
    printf("[*] Buffer size: %d\n", TEST_BUFFER_SIZE);
    printf("[*] recv() size: %d (0x%x)\n", VULN_RECV_SIZE, VULN_RECV_SIZE);
    printf("[*] Potential overflow: %d bytes\n", VULN_RECV_SIZE - TEST_BUFFER_SIZE);
    
    /* This simulates the vulnerable recv() call */
    /* recv(sock, buffer, 0xffff, 0) */
    received = recv(sock, buffer, VULN_RECV_SIZE, 0);
    
    printf("[*] Received: %zd bytes\n", received);
    return 0;
}

int main(int argc, char *argv[]) {
    int sock;
    struct sockaddr_in addr;
    int port = 9999;
    
    printf("=== btapp recv() overflow test harness ===\n\n");
    
    /* Create listening socket to receive test data */
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }
    
    int opt = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);
    
    if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        return 1;
    }
    
    listen(sock, 1);
    printf("[*] Listening on port %d\n", port);
    printf("[*] Send > %d bytes to trigger overflow\n\n", TEST_BUFFER_SIZE);
    
    int client = accept(sock, NULL, NULL);
    if (client < 0) {
        perror("accept");
        return 1;
    }
    
    printf("[*] Client connected, calling vulnerable recv()...\n");
    test_overflow(client);
    
    close(client);
    close(sock);
    return 0;
}
