/*
 * lylink Client - Socket communication with lylinkapp:8299
 */

#ifndef LYLINK_CLIENT_H
#define LYLINK_CLIENT_H

#include "lylink_protocol.h"
#include <stdbool.h>

/* Client state */
typedef struct {
    int sock;
    bool connected;
    char host[64];
    int port;
} lylink_client_t;

/* Initialize client */
void lylink_init(lylink_client_t *client, const char *host, int port);

/* Connect to lylinkapp */
int lylink_connect(lylink_client_t *client);

/* Disconnect */
void lylink_disconnect(lylink_client_t *client);

/* Check connection */
bool lylink_is_connected(lylink_client_t *client);

/* Send raw packet */
int lylink_send_packet(lylink_client_t *client, uint32_t channel,
                       uint32_t command, const void *payload, uint32_t len);

/* Receive packet (with timeout in ms, 0 = non-blocking) */
int lylink_recv_packet(lylink_client_t *client, lylink_packet_t *header,
                       void *payload, uint32_t max_len, int timeout_ms);

/* High-level API */

/* Touch events */
int lylink_send_touch(lylink_client_t *client, uint16_t x, uint16_t y,
                      lylink_touch_action_t action, uint8_t finger);
int lylink_send_multitouch(lylink_client_t *client, lylink_multitouch_t *mt);

/* Siri */
int lylink_send_siri(lylink_client_t *client, bool start);

/* Media controls */
int lylink_send_media_play(lylink_client_t *client);
int lylink_send_media_pause(lylink_client_t *client);
int lylink_send_media_next(lylink_client_t *client);
int lylink_send_media_prev(lylink_client_t *client);

/* Phone */
int lylink_send_phone_answer(lylink_client_t *client);
int lylink_send_phone_hangup(lylink_client_t *client);

/* Navigation */
int lylink_send_home(lylink_client_t *client);
int lylink_send_back(lylink_client_t *client);

/* Knob */
int lylink_send_knob(lylink_client_t *client, int direction, int clicks);

/* Session control */
int lylink_send_foreground(lylink_client_t *client);
int lylink_send_background(lylink_client_t *client);

#endif /* LYLINK_CLIENT_H */
