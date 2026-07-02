/*
 * lylink Protocol Definitions
 * Reverse-engineered from liblylinkserver.so, liblylinkclient.so
 * For authorized security research and educational purposes
 */

#ifndef LYLINK_PROTOCOL_H
#define LYLINK_PROTOCOL_H

#include <stdint.h>

#define LYLINK_PORT 8299

/* Channel IDs */
typedef enum {
    LYLINK_CHAN_CMD = 0,    /* Command channel */
    LYLINK_CHAN_VID = 1,    /* Video */
    LYLINK_CHAN_AUO = 2,    /* Audio */
    LYLINK_CHAN_REC = 3,    /* Recording */
    LYLINK_CHAN_KEY = 4,    /* Input (touch/key/mouse) */
    LYLINK_CHAN_HID = 5,    /* HID (Siri, telephony, consumer) */
} lylink_channel_t;

/* Command IDs (channel 0) */
typedef enum {
    LYLINK_CMD_CONNECTING    = 1,
    LYLINK_CMD_CONNECTED     = 2,
    LYLINK_CMD_DISCONNECTING = 3,
    LYLINK_CMD_DISCONNECTED  = 4,
    LYLINK_CMD_FOREGROUND    = 5,
    LYLINK_CMD_BACKGROUND    = 6,
    LYLINK_CMD_PHONECALL     = 7,
    LYLINK_CMD_PHONEHANG     = 8,
    LYLINK_CMD_CALLSTATE     = 9,
    LYLINK_CMD_HICARPIN      = 10,
    LYLINK_CMD_WIFIMSG       = 11,
    LYLINK_CMD_VERSION       = 12,
} lylink_cmd_t;

/* Touch actions (channel 4) */
typedef enum {
    LYLINK_TOUCH_DOWN    = 0,
    LYLINK_TOUCH_UP      = 1,
    LYLINK_TOUCH_MOVE    = 2,
} lylink_touch_action_t;

/* HID actions (channel 5) - Siri, telephony, consumer */
typedef enum {
    LYLINK_HID_SIRI_START   = 1,
    LYLINK_HID_SIRI_STOP    = 2,
    LYLINK_HID_PHONE_ANSWER = 3,
    LYLINK_HID_PHONE_HANGUP = 4,
    LYLINK_HID_MEDIA_PLAY   = 5,
    LYLINK_HID_MEDIA_PAUSE  = 6,
    LYLINK_HID_MEDIA_NEXT   = 7,
    LYLINK_HID_MEDIA_PREV   = 8,
    LYLINK_HID_KNOB_LEFT    = 9,
    LYLINK_HID_KNOB_RIGHT   = 10,
    LYLINK_HID_KNOB_PRESS   = 11,
    LYLINK_HID_HOME         = 12,
    LYLINK_HID_BACK         = 13,
} lylink_hid_action_t;

/*
 * Packet format v4 (most likely based on RE):
 * All fields are little-endian uint32_t
 */
#pragma pack(push, 1)
typedef struct {
    uint32_t channel;   /* Channel ID */
    uint32_t command;   /* Command/action ID */
    uint32_t length;    /* Payload length */
    /* uint8_t payload[] follows */
} lylink_packet_t;

/* Touch event payload */
typedef struct {
    uint16_t x;
    uint16_t y;
    uint8_t  action;    /* lylink_touch_action_t */
    uint8_t  finger;    /* Finger ID for multi-touch */
} lylink_touch_t;

/* Multi-touch payload (up to 5 fingers) */
typedef struct {
    uint8_t  count;
    lylink_touch_t touches[5];
} lylink_multitouch_t;

/* Volume payload */
typedef struct {
    uint8_t level;      /* 0-100 */
} lylink_volume_t;

#pragma pack(pop)

#define LYLINK_HEADER_SIZE sizeof(lylink_packet_t)
#define LYLINK_MAX_PAYLOAD 256

/* CarPlay display dimensions (from RE - may vary by device config) */
#define CARPLAY_WIDTH  800
#define CARPLAY_HEIGHT 480

#endif /* LYLINK_PROTOCOL_H */
