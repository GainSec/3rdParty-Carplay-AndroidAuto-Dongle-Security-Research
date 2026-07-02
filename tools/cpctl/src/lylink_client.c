/*
 * lylink Client Implementation
 */

#include "lylink_client.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <fcntl.h>

void lylink_init(lylink_client_t *client, const char *host, int port)
{
    memset(client, 0, sizeof(*client));
    client->sock = -1;
    client->connected = false;
    strncpy(client->host, host, sizeof(client->host) - 1);
    client->port = port ? port : LYLINK_PORT;
}

int lylink_connect(lylink_client_t *client)
{
    struct sockaddr_in addr;
    int flags, ret;

    if (client->connected) {
        return 0;
    }

    client->sock = socket(AF_INET, SOCK_STREAM, 0);
    if (client->sock < 0) {
        perror("socket");
        return -1;
    }

    /* Set TCP_NODELAY for low latency */
    flags = 1;
    setsockopt(client->sock, IPPROTO_TCP, TCP_NODELAY, &flags, sizeof(flags));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(client->port);
    if (inet_pton(AF_INET, client->host, &addr.sin_addr) <= 0) {
        fprintf(stderr, "Invalid address: %s\n", client->host);
        close(client->sock);
        client->sock = -1;
        return -1;
    }

    ret = connect(client->sock, (struct sockaddr *)&addr, sizeof(addr));
    if (ret < 0) {
        perror("connect");
        close(client->sock);
        client->sock = -1;
        return -1;
    }

    client->connected = true;
    return 0;
}

void lylink_disconnect(lylink_client_t *client)
{
    if (client->sock >= 0) {
        close(client->sock);
        client->sock = -1;
    }
    client->connected = false;
}

bool lylink_is_connected(lylink_client_t *client)
{
    return client->connected;
}

int lylink_send_packet(lylink_client_t *client, uint32_t channel,
                       uint32_t command, const void *payload, uint32_t len)
{
    lylink_packet_t header;
    uint8_t buf[LYLINK_HEADER_SIZE + LYLINK_MAX_PAYLOAD];
    ssize_t ret;

    if (!client->connected) {
        return -1;
    }

    if (len > LYLINK_MAX_PAYLOAD) {
        return -1;
    }

    header.channel = channel;
    header.command = command;
    header.length = len;

    memcpy(buf, &header, LYLINK_HEADER_SIZE);
    if (payload && len > 0) {
        memcpy(buf + LYLINK_HEADER_SIZE, payload, len);
    }

    ret = send(client->sock, buf, LYLINK_HEADER_SIZE + len, 0);
    if (ret < 0) {
        perror("send");
        client->connected = false;
        return -1;
    }

    return 0;
}

int lylink_recv_packet(lylink_client_t *client, lylink_packet_t *header,
                       void *payload, uint32_t max_len, int timeout_ms)
{
    fd_set fds;
    struct timeval tv;
    ssize_t ret;
    uint32_t to_read;

    if (!client->connected) {
        return -1;
    }

    if (timeout_ms > 0) {
        FD_ZERO(&fds);
        FD_SET(client->sock, &fds);
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;

        ret = select(client->sock + 1, &fds, NULL, NULL, &tv);
        if (ret <= 0) {
            return ret; /* Timeout or error */
        }
    }

    /* Read header */
    ret = recv(client->sock, header, LYLINK_HEADER_SIZE, MSG_WAITALL);
    if (ret < (ssize_t)LYLINK_HEADER_SIZE) {
        client->connected = false;
        return -1;
    }

    /* Read payload if any */
    if (header->length > 0 && payload) {
        to_read = header->length < max_len ? header->length : max_len;
        ret = recv(client->sock, payload, to_read, MSG_WAITALL);
        if (ret < (ssize_t)to_read) {
            client->connected = false;
            return -1;
        }
        /* Drain excess if payload too large */
        if (header->length > max_len) {
            uint8_t drain[64];
            uint32_t excess = header->length - max_len;
            while (excess > 0) {
                to_read = excess < sizeof(drain) ? excess : sizeof(drain);
                recv(client->sock, drain, to_read, MSG_WAITALL);
                excess -= to_read;
            }
        }
    }

    return header->length;
}

/* Touch events */
int lylink_send_touch(lylink_client_t *client, uint16_t x, uint16_t y,
                      lylink_touch_action_t action, uint8_t finger)
{
    lylink_touch_t touch;
    touch.x = x;
    touch.y = y;
    touch.action = action;
    touch.finger = finger;
    return lylink_send_packet(client, LYLINK_CHAN_KEY, action,
                              &touch, sizeof(touch));
}

int lylink_send_multitouch(lylink_client_t *client, lylink_multitouch_t *mt)
{
    size_t len = 1 + (mt->count * sizeof(lylink_touch_t));
    return lylink_send_packet(client, LYLINK_CHAN_KEY, LYLINK_TOUCH_DOWN,
                              mt, len);
}

/* Siri */
int lylink_send_siri(lylink_client_t *client, bool start)
{
    return lylink_send_packet(client, LYLINK_CHAN_HID,
                              start ? LYLINK_HID_SIRI_START : LYLINK_HID_SIRI_STOP,
                              NULL, 0);
}

/* Media controls */
int lylink_send_media_play(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_HID,
                              LYLINK_HID_MEDIA_PLAY, NULL, 0);
}

int lylink_send_media_pause(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_HID,
                              LYLINK_HID_MEDIA_PAUSE, NULL, 0);
}

int lylink_send_media_next(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_HID,
                              LYLINK_HID_MEDIA_NEXT, NULL, 0);
}

int lylink_send_media_prev(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_HID,
                              LYLINK_HID_MEDIA_PREV, NULL, 0);
}

/* Phone */
int lylink_send_phone_answer(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_HID,
                              LYLINK_HID_PHONE_ANSWER, NULL, 0);
}

int lylink_send_phone_hangup(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_HID,
                              LYLINK_HID_PHONE_HANGUP, NULL, 0);
}

/* Navigation */
int lylink_send_home(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_HID,
                              LYLINK_HID_HOME, NULL, 0);
}

int lylink_send_back(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_HID,
                              LYLINK_HID_BACK, NULL, 0);
}

/* Knob */
int lylink_send_knob(lylink_client_t *client, int direction, int clicks)
{
    uint32_t cmd = direction > 0 ? LYLINK_HID_KNOB_RIGHT : LYLINK_HID_KNOB_LEFT;
    int i;
    for (i = 0; i < clicks; i++) {
        if (lylink_send_packet(client, LYLINK_CHAN_HID, cmd, NULL, 0) < 0) {
            return -1;
        }
    }
    return 0;
}

/* Session control */
int lylink_send_foreground(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_CMD,
                              LYLINK_CMD_FOREGROUND, NULL, 0);
}

int lylink_send_background(lylink_client_t *client)
{
    return lylink_send_packet(client, LYLINK_CHAN_CMD,
                              LYLINK_CMD_BACKGROUND, NULL, 0);
}
