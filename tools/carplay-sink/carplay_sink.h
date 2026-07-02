/*
 * CarPlay USB Sink - Fake Head Unit for Security Research
 *
 * Simulates a car head unit to trigger CarPlay initialization on
 * the MAYTON Pro2 dongle, allowing the shim to intercept API calls.
 *
 * For authorized security research and educational purposes only.
 */

#ifndef CARPLAY_SINK_H
#define CARPLAY_SINK_H

#include <stdint.h>
#include <stdbool.h>
#include <libusb-1.0/libusb.h>

/*
 * Apple USB identifiers (from firmware analysis)
 * The dongle presents as an iPhone when connected
 */
#define APPLE_VID           0x05AC
#define CARPLAY_PID         0x12A8

/*
 * USB Configurations (from cdc-mode.md analysis)
 *
 * Config 1: PTP only
 * Config 2: iPod USB Interface (audio, HID, PTP)
 * Config 3: PTP + Apple Mobile Device (CarPlay vendor)
 * Config 4: PTP + Apple Mobile Device + USB Ethernet (extended CarPlay)
 */
#define CONFIG_PTP          1
#define CONFIG_IPOD         2
#define CONFIG_CARPLAY      3
#define CONFIG_CARPLAY_ETH  4

/* Default CarPlay config to use */
#define DEFAULT_CONFIG      CONFIG_CARPLAY

/*
 * Endpoint types we expect to find
 * Actual addresses discovered at runtime
 */
#define EP_TYPE_BULK_IN     (LIBUSB_ENDPOINT_IN | LIBUSB_TRANSFER_TYPE_BULK)
#define EP_TYPE_BULK_OUT    (LIBUSB_ENDPOINT_OUT | LIBUSB_TRANSFER_TYPE_BULK)
#define EP_TYPE_INT_IN      (LIBUSB_ENDPOINT_IN | LIBUSB_TRANSFER_TYPE_INTERRUPT)
#define EP_TYPE_INT_OUT     (LIBUSB_ENDPOINT_OUT | LIBUSB_TRANSFER_TYPE_INTERRUPT)

/* Transfer buffer sizes */
#define VIDEO_BUFFER_SIZE   (16 * 1024)   /* 16KB for H.264 NAL units */
#define AUDIO_BUFFER_SIZE   (4 * 1024)    /* 4KB for PCM audio */
#define CTRL_BUFFER_SIZE    512           /* Control/command buffer */
#define HID_BUFFER_SIZE     64            /* HID report buffer */

/* Timeouts (ms) */
#define CTRL_TIMEOUT        5000
#define BULK_TIMEOUT        1000
#define POLL_TIMEOUT        100

/* iAP2 protocol constants (minimal implementation) */
#define IAP2_SYNC_BYTE      0xFF
#define IAP2_SOP_BYTE       0x5A          /* Start of Packet */
#define IAP2_LINK_VERSION   1

/*
 * Endpoint info structure
 */
typedef struct {
    uint8_t address;
    uint8_t type;           /* LIBUSB_TRANSFER_TYPE_* */
    uint16_t max_packet;
    bool found;
} endpoint_info_t;

/*
 * Interface info structure
 */
typedef struct {
    uint8_t number;
    uint8_t alt_setting;
    uint8_t num_endpoints;
    endpoint_info_t endpoints[8];
    char description[64];
} interface_info_t;

/*
 * CarPlay sink context
 */
typedef struct {
    /* libusb handles */
    libusb_context *ctx;
    libusb_device_handle *handle;

    /* Device info */
    uint8_t bus;
    uint8_t dev_addr;
    uint8_t config;

    /* Discovered endpoints */
    endpoint_info_t ep_video_in;    /* H.264 video stream */
    endpoint_info_t ep_audio_in;    /* PCM audio stream */
    endpoint_info_t ep_ctrl_in;     /* Control/status */
    endpoint_info_t ep_ctrl_out;    /* Commands/HID */

    /* Interface info */
    interface_info_t interfaces[8];
    int num_interfaces;
    int claimed_interfaces;

    /* Transfer handles for async I/O */
    struct libusb_transfer *video_transfer;
    struct libusb_transfer *audio_transfer;
    struct libusb_transfer *ctrl_transfer;

    /* Buffers */
    uint8_t *video_buffer;
    uint8_t *audio_buffer;
    uint8_t *ctrl_buffer;

    /* Output files */
    FILE *video_file;
    FILE *audio_file;
    FILE *log_file;

    /* State */
    bool running;
    bool connected;
    bool iap2_init;

    /* Statistics */
    uint64_t video_bytes;
    uint64_t audio_bytes;
    uint64_t ctrl_packets;
    uint64_t errors;
} carplay_sink_t;

/*
 * HID touch report structure (from lylink_protocol.h)
 */
#pragma pack(push, 1)
typedef struct {
    uint8_t report_id;
    uint8_t contact_count;
    uint16_t x;
    uint16_t y;
    uint8_t tip_switch;     /* 1=down, 0=up */
    uint8_t contact_id;
} touch_report_t;
#pragma pack(pop)

/*
 * iAP2 link packet header (minimal)
 */
#pragma pack(push, 1)
typedef struct {
    uint8_t sop;            /* 0x5A */
    uint16_t length;        /* Big-endian */
    uint8_t control;
    uint8_t seq;
    uint8_t ack;
    uint8_t session_id;
    uint8_t checksum;
} iap2_link_header_t;
#pragma pack(pop)

/*
 * Function declarations
 */

/* Initialization and cleanup */
int sink_init(carplay_sink_t *sink);
void sink_cleanup(carplay_sink_t *sink);

/* USB operations */
int sink_find_device(carplay_sink_t *sink);
int sink_open_device(carplay_sink_t *sink);
int sink_set_config(carplay_sink_t *sink, int config);
int sink_claim_interfaces(carplay_sink_t *sink);
int sink_discover_endpoints(carplay_sink_t *sink);

/* iAP2 protocol (minimal) */
int sink_iap2_init(carplay_sink_t *sink);
int sink_iap2_sync(carplay_sink_t *sink);

/* Data transfer */
int sink_start_transfers(carplay_sink_t *sink);
void sink_stop_transfers(carplay_sink_t *sink);
int sink_poll(carplay_sink_t *sink, int timeout_ms);

/* HID/Touch input */
int sink_send_touch(carplay_sink_t *sink, uint16_t x, uint16_t y, bool down);
int sink_send_hid(carplay_sink_t *sink, const uint8_t *data, size_t len);

/* Utility */
void sink_print_device_info(carplay_sink_t *sink);
void sink_print_endpoints(carplay_sink_t *sink);
void sink_log(carplay_sink_t *sink, const char *fmt, ...);

#endif /* CARPLAY_SINK_H */
