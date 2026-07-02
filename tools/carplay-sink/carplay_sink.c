/*
 * CarPlay USB Sink - Fake Head Unit for Security Research
 *
 * Simulates a car head unit to trigger CarPlay initialization on
 * the MAYTON Pro2 dongle. Runs on Kali box as USB host.
 *
 * Usage: sudo ./carplay-sink [options]
 *   -c <config>   USB config to use (3=CarPlay, 4=CarPlay+Eth)
 *   -o <dir>      Output directory for captured data
 *   -v            Verbose output
 *   -p            Phase 1 only (detect and open, no transfers)
 *   -h            Show help
 *
 * For authorized security research and educational purposes only.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <getopt.h>
#include <pthread.h>

#include "carplay_sink.h"

/* Global sink for signal handler */
static carplay_sink_t *g_sink = NULL;
static volatile bool g_running = true;

/* Configuration */
static int opt_config = DEFAULT_CONFIG;
static char opt_outdir[256] = "./carplay_capture";
static bool opt_verbose = false;
static bool opt_phase1_only = false;

/*
 * Logging utility
 */
void sink_log(carplay_sink_t *sink, const char *fmt, ...) {
    va_list args;
    char timestamp[32];
    struct timeval tv;
    struct tm *tm;

    gettimeofday(&tv, NULL);
    tm = localtime(&tv.tv_sec);
    snprintf(timestamp, sizeof(timestamp), "%02d:%02d:%02d.%03ld",
             tm->tm_hour, tm->tm_min, tm->tm_sec, tv.tv_usec / 1000);

    fprintf(stdout, "[%s] ", timestamp);
    va_start(args, fmt);
    vfprintf(stdout, fmt, args);
    va_end(args);
    fprintf(stdout, "\n");
    fflush(stdout);

    if (sink && sink->log_file) {
        fprintf(sink->log_file, "[%s] ", timestamp);
        va_start(args, fmt);
        vfprintf(sink->log_file, fmt, args);
        va_end(args);
        fprintf(sink->log_file, "\n");
        fflush(sink->log_file);
    }
}

/*
 * Signal handler for clean shutdown
 */
static void signal_handler(int sig) {
    (void)sig;
    sink_log(g_sink, "Signal received, stopping...");
    g_running = false;
    if (g_sink) {
        g_sink->running = false;
    }
}

/*
 * Initialize sink context
 */
int sink_init(carplay_sink_t *sink) {
    int ret;

    memset(sink, 0, sizeof(*sink));

    /* Initialize libusb */
    ret = libusb_init(&sink->ctx);
    if (ret < 0) {
        sink_log(sink, "ERROR: libusb_init failed: %s",
                 libusb_strerror(ret));
        return -1;
    }

    /* Set debug level based on verbosity */
    if (opt_verbose) {
        libusb_set_option(sink->ctx, LIBUSB_OPTION_LOG_LEVEL,
                          LIBUSB_LOG_LEVEL_DEBUG);
    } else {
        libusb_set_option(sink->ctx, LIBUSB_OPTION_LOG_LEVEL,
                          LIBUSB_LOG_LEVEL_WARNING);
    }

    /* Allocate buffers */
    sink->video_buffer = malloc(VIDEO_BUFFER_SIZE);
    sink->audio_buffer = malloc(AUDIO_BUFFER_SIZE);
    sink->ctrl_buffer = malloc(CTRL_BUFFER_SIZE);

    if (!sink->video_buffer || !sink->audio_buffer || !sink->ctrl_buffer) {
        sink_log(sink, "ERROR: Buffer allocation failed");
        sink_cleanup(sink);
        return -1;
    }

    sink->running = true;
    return 0;
}

/*
 * Cleanup sink context
 */
void sink_cleanup(carplay_sink_t *sink) {
    if (!sink) return;

    sink->running = false;

    /* Stop transfers */
    sink_stop_transfers(sink);

    /* Release interfaces */
    if (sink->handle) {
        for (int i = 0; i < sink->num_interfaces; i++) {
            if (sink->claimed_interfaces & (1 << i)) {
                libusb_release_interface(sink->handle, i);
            }
        }

        /* Re-attach kernel driver if needed */
        for (int i = 0; i < sink->num_interfaces; i++) {
            libusb_attach_kernel_driver(sink->handle, i);
        }

        libusb_close(sink->handle);
        sink->handle = NULL;
    }

    /* Close files */
    if (sink->video_file) {
        fclose(sink->video_file);
        sink->video_file = NULL;
    }
    if (sink->audio_file) {
        fclose(sink->audio_file);
        sink->audio_file = NULL;
    }
    if (sink->log_file) {
        fclose(sink->log_file);
        sink->log_file = NULL;
    }

    /* Free buffers */
    free(sink->video_buffer);
    free(sink->audio_buffer);
    free(sink->ctrl_buffer);
    sink->video_buffer = NULL;
    sink->audio_buffer = NULL;
    sink->ctrl_buffer = NULL;

    /* Exit libusb */
    if (sink->ctx) {
        libusb_exit(sink->ctx);
        sink->ctx = NULL;
    }
}

/*
 * Find dongle device by VID:PID
 */
int sink_find_device(carplay_sink_t *sink) {
    libusb_device **list;
    libusb_device *found = NULL;
    ssize_t cnt;
    int i;

    sink_log(sink, "Searching for device VID:0x%04X PID:0x%04X...",
             APPLE_VID, CARPLAY_PID);

    cnt = libusb_get_device_list(sink->ctx, &list);
    if (cnt < 0) {
        sink_log(sink, "ERROR: libusb_get_device_list failed: %s",
                 libusb_strerror((int)cnt));
        return -1;
    }

    for (i = 0; i < cnt; i++) {
        struct libusb_device_descriptor desc;

        if (libusb_get_device_descriptor(list[i], &desc) < 0)
            continue;

        if (opt_verbose) {
            sink_log(sink, "  Found device %04X:%04X on bus %d addr %d",
                     desc.idVendor, desc.idProduct,
                     libusb_get_bus_number(list[i]),
                     libusb_get_device_address(list[i]));
        }

        if (desc.idVendor == APPLE_VID && desc.idProduct == CARPLAY_PID) {
            found = list[i];
            sink->bus = libusb_get_bus_number(found);
            sink->dev_addr = libusb_get_device_address(found);
            break;
        }
    }

    if (found) {
        sink_log(sink, "Found dongle at bus %d addr %d",
                 sink->bus, sink->dev_addr);
    } else {
        sink_log(sink, "Device not found. Connect dongle to USB.");
    }

    libusb_free_device_list(list, 1);
    return found ? 0 : -1;
}

/*
 * Open device and get handle
 */
int sink_open_device(carplay_sink_t *sink) {
    int ret;

    sink_log(sink, "Opening device...");

    sink->handle = libusb_open_device_with_vid_pid(sink->ctx,
                                                    APPLE_VID, CARPLAY_PID);
    if (!sink->handle) {
        sink_log(sink, "ERROR: libusb_open_device_with_vid_pid failed");
        sink_log(sink, "  Try: sudo or configure udev rules");
        return -1;
    }

    /* Detach kernel drivers if attached */
    for (int i = 0; i < 8; i++) {
        ret = libusb_kernel_driver_active(sink->handle, i);
        if (ret == 1) {
            sink_log(sink, "Detaching kernel driver from interface %d", i);
            ret = libusb_detach_kernel_driver(sink->handle, i);
            if (ret < 0 && ret != LIBUSB_ERROR_NOT_FOUND) {
                sink_log(sink, "WARNING: Failed to detach driver: %s",
                         libusb_strerror(ret));
            }
        }
    }

    sink_log(sink, "Device opened successfully");
    sink->connected = true;
    return 0;
}

/*
 * Set USB configuration
 */
int sink_set_config(carplay_sink_t *sink, int config) {
    int ret, current_config;

    sink_log(sink, "Setting USB configuration %d...", config);

    /* Check current configuration */
    ret = libusb_get_configuration(sink->handle, &current_config);
    if (ret < 0) {
        sink_log(sink, "ERROR: libusb_get_configuration failed: %s",
                 libusb_strerror(ret));
        return -1;
    }

    sink_log(sink, "Current configuration: %d", current_config);

    if (current_config == config) {
        sink_log(sink, "Already in configuration %d", config);
        sink->config = config;
        return 0;
    }

    /* Set new configuration */
    ret = libusb_set_configuration(sink->handle, config);
    if (ret < 0) {
        sink_log(sink, "ERROR: libusb_set_configuration failed: %s",
                 libusb_strerror(ret));
        /* May fail if interfaces are claimed - try anyway */
        if (ret == LIBUSB_ERROR_BUSY) {
            sink_log(sink, "Device busy - will try claiming interfaces anyway");
            sink->config = current_config;
            return 0;
        }
        return -1;
    }

    sink->config = config;
    sink_log(sink, "Configuration set to %d", config);
    return 0;
}

/*
 * Discover endpoints from current configuration
 */
int sink_discover_endpoints(carplay_sink_t *sink) {
    libusb_device *dev;
    struct libusb_config_descriptor *config;
    int ret;

    sink_log(sink, "Discovering endpoints for config %d...", sink->config);

    dev = libusb_get_device(sink->handle);
    ret = libusb_get_config_descriptor_by_value(dev, sink->config, &config);
    if (ret < 0) {
        sink_log(sink, "ERROR: libusb_get_config_descriptor failed: %s",
                 libusb_strerror(ret));
        return -1;
    }

    sink_log(sink, "Configuration %d: %d interface(s)",
             config->bConfigurationValue, config->bNumInterfaces);

    sink->num_interfaces = config->bNumInterfaces;

    for (int i = 0; i < config->bNumInterfaces; i++) {
        const struct libusb_interface *iface = &config->interface[i];

        sink_log(sink, "Interface %d: %d alt setting(s)",
                 i, iface->num_altsetting);

        /* Use first alt setting for now */
        if (iface->num_altsetting > 0) {
            const struct libusb_interface_descriptor *alt = &iface->altsetting[0];

            sink->interfaces[i].number = alt->bInterfaceNumber;
            sink->interfaces[i].alt_setting = alt->bAlternateSetting;
            sink->interfaces[i].num_endpoints = alt->bNumEndpoints;

            snprintf(sink->interfaces[i].description,
                     sizeof(sink->interfaces[i].description),
                     "Class:%02X SubClass:%02X Proto:%02X",
                     alt->bInterfaceClass,
                     alt->bInterfaceSubClass,
                     alt->bInterfaceProtocol);

            sink_log(sink, "  Alt 0: %s, %d endpoint(s)",
                     sink->interfaces[i].description,
                     alt->bNumEndpoints);

            for (int e = 0; e < alt->bNumEndpoints && e < 8; e++) {
                const struct libusb_endpoint_descriptor *ep = &alt->endpoint[e];

                sink->interfaces[i].endpoints[e].address = ep->bEndpointAddress;
                sink->interfaces[i].endpoints[e].type =
                    ep->bmAttributes & LIBUSB_TRANSFER_TYPE_MASK;
                sink->interfaces[i].endpoints[e].max_packet =
                    ep->wMaxPacketSize;
                sink->interfaces[i].endpoints[e].found = true;

                const char *dir = (ep->bEndpointAddress & LIBUSB_ENDPOINT_IN)
                                  ? "IN" : "OUT";
                const char *type_str;
                switch (ep->bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) {
                    case LIBUSB_TRANSFER_TYPE_BULK:
                        type_str = "BULK";
                        break;
                    case LIBUSB_TRANSFER_TYPE_INTERRUPT:
                        type_str = "INT";
                        break;
                    case LIBUSB_TRANSFER_TYPE_ISOCHRONOUS:
                        type_str = "ISO";
                        break;
                    default:
                        type_str = "CTRL";
                }

                sink_log(sink, "    EP 0x%02X: %s %s, max %d bytes",
                         ep->bEndpointAddress, type_str, dir,
                         ep->wMaxPacketSize);

                /* Categorize endpoints (heuristic based on type) */
                if ((ep->bEndpointAddress & LIBUSB_ENDPOINT_IN) &&
                    (ep->bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) == LIBUSB_TRANSFER_TYPE_BULK) {
                    /* Bulk IN - likely video or audio */
                    if (ep->wMaxPacketSize >= 512 && !sink->ep_video_in.found) {
                        sink->ep_video_in = sink->interfaces[i].endpoints[e];
                        sink_log(sink, "      -> Assigned as VIDEO IN");
                    } else if (!sink->ep_audio_in.found) {
                        sink->ep_audio_in = sink->interfaces[i].endpoints[e];
                        sink_log(sink, "      -> Assigned as AUDIO IN");
                    }
                } else if (!(ep->bEndpointAddress & LIBUSB_ENDPOINT_IN) &&
                           (ep->bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) == LIBUSB_TRANSFER_TYPE_BULK) {
                    /* Bulk OUT - control/HID */
                    if (!sink->ep_ctrl_out.found) {
                        sink->ep_ctrl_out = sink->interfaces[i].endpoints[e];
                        sink_log(sink, "      -> Assigned as CTRL OUT");
                    }
                } else if ((ep->bEndpointAddress & LIBUSB_ENDPOINT_IN) &&
                           (ep->bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) == LIBUSB_TRANSFER_TYPE_INTERRUPT) {
                    /* Interrupt IN - status/notifications */
                    if (!sink->ep_ctrl_in.found) {
                        sink->ep_ctrl_in = sink->interfaces[i].endpoints[e];
                        sink_log(sink, "      -> Assigned as CTRL IN");
                    }
                }
            }
        }
    }

    libusb_free_config_descriptor(config);

    sink_log(sink, "Endpoint discovery complete");
    sink_print_endpoints(sink);

    return 0;
}

/*
 * Claim all interfaces in current configuration
 */
int sink_claim_interfaces(carplay_sink_t *sink) {
    int ret;

    sink_log(sink, "Claiming %d interface(s)...", sink->num_interfaces);

    for (int i = 0; i < sink->num_interfaces; i++) {
        ret = libusb_claim_interface(sink->handle, i);
        if (ret < 0) {
            sink_log(sink, "WARNING: Failed to claim interface %d: %s",
                     i, libusb_strerror(ret));
            /* Continue trying other interfaces */
        } else {
            sink->claimed_interfaces |= (1 << i);
            sink_log(sink, "Claimed interface %d", i);

            /* Set alt setting if needed */
            if (sink->interfaces[i].alt_setting > 0) {
                ret = libusb_set_interface_alt_setting(sink->handle, i,
                                                        sink->interfaces[i].alt_setting);
                if (ret < 0) {
                    sink_log(sink, "WARNING: Failed to set alt %d on interface %d: %s",
                             sink->interfaces[i].alt_setting, i,
                             libusb_strerror(ret));
                }
            }
        }
    }

    if (sink->claimed_interfaces == 0) {
        sink_log(sink, "ERROR: No interfaces claimed");
        return -1;
    }

    sink_log(sink, "Claimed interfaces: 0x%02X", sink->claimed_interfaces);
    return 0;
}

/*
 * Print device info
 */
void sink_print_device_info(carplay_sink_t *sink) {
    libusb_device *dev;
    struct libusb_device_descriptor desc;

    dev = libusb_get_device(sink->handle);
    if (libusb_get_device_descriptor(dev, &desc) < 0)
        return;

    sink_log(sink, "Device Information:");
    sink_log(sink, "  VID:PID      : %04X:%04X", desc.idVendor, desc.idProduct);
    sink_log(sink, "  Bus:Addr     : %d:%d", sink->bus, sink->dev_addr);
    sink_log(sink, "  USB Version  : %d.%02d",
             desc.bcdUSB >> 8, desc.bcdUSB & 0xFF);
    sink_log(sink, "  Device Ver   : %d.%02d",
             desc.bcdDevice >> 8, desc.bcdDevice & 0xFF);
    sink_log(sink, "  Configs      : %d", desc.bNumConfigurations);
    sink_log(sink, "  Active Config: %d", sink->config);
}

/*
 * Print discovered endpoints
 */
void sink_print_endpoints(carplay_sink_t *sink) {
    sink_log(sink, "Assigned Endpoints:");

    if (sink->ep_video_in.found) {
        sink_log(sink, "  VIDEO IN : 0x%02X (max %d)",
                 sink->ep_video_in.address, sink->ep_video_in.max_packet);
    } else {
        sink_log(sink, "  VIDEO IN : (not found)");
    }

    if (sink->ep_audio_in.found) {
        sink_log(sink, "  AUDIO IN : 0x%02X (max %d)",
                 sink->ep_audio_in.address, sink->ep_audio_in.max_packet);
    } else {
        sink_log(sink, "  AUDIO IN : (not found)");
    }

    if (sink->ep_ctrl_in.found) {
        sink_log(sink, "  CTRL IN  : 0x%02X (max %d)",
                 sink->ep_ctrl_in.address, sink->ep_ctrl_in.max_packet);
    } else {
        sink_log(sink, "  CTRL IN  : (not found)");
    }

    if (sink->ep_ctrl_out.found) {
        sink_log(sink, "  CTRL OUT : 0x%02X (max %d)",
                 sink->ep_ctrl_out.address, sink->ep_ctrl_out.max_packet);
    } else {
        sink_log(sink, "  CTRL OUT : (not found)");
    }
}

/*
 * Initialize minimal iAP2 handshake
 * This is a best-effort implementation - may not work without MFi auth
 */
int sink_iap2_init(carplay_sink_t *sink) {
    int ret, transferred;
    uint8_t sync_packet[3];

    sink_log(sink, "Attempting iAP2 initialization...");

    /* Try sending link sync pattern */
    sync_packet[0] = IAP2_SYNC_BYTE;
    sync_packet[1] = IAP2_SYNC_BYTE;
    sync_packet[2] = IAP2_SOP_BYTE;

    if (!sink->ep_ctrl_out.found) {
        sink_log(sink, "No control OUT endpoint - skipping iAP2 init");
        return 0;  /* Not fatal - may work without */
    }

    ret = libusb_bulk_transfer(sink->handle,
                               sink->ep_ctrl_out.address,
                               sync_packet, sizeof(sync_packet),
                               &transferred, CTRL_TIMEOUT);

    if (ret < 0) {
        sink_log(sink, "iAP2 sync failed: %s (may not be critical)",
                 libusb_strerror(ret));
        return 0;  /* Continue anyway */
    }

    sink_log(sink, "iAP2 sync sent (%d bytes)", transferred);
    sink->iap2_init = true;

    return 0;
}

/*
 * Callback for video transfer completion
 */
static void video_transfer_cb(struct libusb_transfer *transfer) {
    carplay_sink_t *sink = (carplay_sink_t *)transfer->user_data;

    if (transfer->status == LIBUSB_TRANSFER_COMPLETED) {
        if (transfer->actual_length > 0) {
            sink->video_bytes += transfer->actual_length;

            if (sink->video_file) {
                fwrite(transfer->buffer, 1, transfer->actual_length,
                       sink->video_file);
            }

            if (opt_verbose) {
                sink_log(sink, "VIDEO: %d bytes (total: %llu)",
                         transfer->actual_length,
                         (unsigned long long)sink->video_bytes);
            }
        }

        /* Re-submit transfer */
        if (sink->running) {
            libusb_submit_transfer(transfer);
        }
    } else if (transfer->status == LIBUSB_TRANSFER_CANCELLED) {
        /* Normal during shutdown */
    } else {
        sink->errors++;
        sink_log(sink, "VIDEO transfer error: %d", transfer->status);

        /* Re-submit on error (may recover) */
        if (sink->running) {
            usleep(10000);  /* Brief delay before retry */
            libusb_submit_transfer(transfer);
        }
    }
}

/*
 * Callback for audio transfer completion
 */
static void audio_transfer_cb(struct libusb_transfer *transfer) {
    carplay_sink_t *sink = (carplay_sink_t *)transfer->user_data;

    if (transfer->status == LIBUSB_TRANSFER_COMPLETED) {
        if (transfer->actual_length > 0) {
            sink->audio_bytes += transfer->actual_length;

            if (sink->audio_file) {
                fwrite(transfer->buffer, 1, transfer->actual_length,
                       sink->audio_file);
            }

            if (opt_verbose) {
                sink_log(sink, "AUDIO: %d bytes (total: %llu)",
                         transfer->actual_length,
                         (unsigned long long)sink->audio_bytes);
            }
        }

        if (sink->running) {
            libusb_submit_transfer(transfer);
        }
    } else if (transfer->status != LIBUSB_TRANSFER_CANCELLED) {
        sink->errors++;
        if (sink->running) {
            usleep(10000);
            libusb_submit_transfer(transfer);
        }
    }
}

/*
 * Callback for control transfer completion
 */
static void ctrl_transfer_cb(struct libusb_transfer *transfer) {
    carplay_sink_t *sink = (carplay_sink_t *)transfer->user_data;

    if (transfer->status == LIBUSB_TRANSFER_COMPLETED) {
        if (transfer->actual_length > 0) {
            sink->ctrl_packets++;

            if (opt_verbose) {
                sink_log(sink, "CTRL: %d bytes", transfer->actual_length);

                /* Hex dump first 32 bytes */
                char hex[128];
                int len = transfer->actual_length > 32 ? 32 : transfer->actual_length;
                for (int i = 0; i < len; i++) {
                    sprintf(hex + i*3, "%02X ", transfer->buffer[i]);
                }
                sink_log(sink, "  Data: %s", hex);
            }
        }

        if (sink->running) {
            libusb_submit_transfer(transfer);
        }
    } else if (transfer->status != LIBUSB_TRANSFER_CANCELLED) {
        sink->errors++;
        if (sink->running) {
            usleep(10000);
            libusb_submit_transfer(transfer);
        }
    }
}

/*
 * Start async transfers for all discovered endpoints
 */
int sink_start_transfers(carplay_sink_t *sink) {
    int ret;

    sink_log(sink, "Starting async transfers...");

    /* Open output files */
    mkdir(opt_outdir, 0755);

    char path[512];
    snprintf(path, sizeof(path), "%s/video.h264", opt_outdir);
    sink->video_file = fopen(path, "wb");

    snprintf(path, sizeof(path), "%s/audio.pcm", opt_outdir);
    sink->audio_file = fopen(path, "wb");

    snprintf(path, sizeof(path), "%s/capture.log", opt_outdir);
    sink->log_file = fopen(path, "a");

    /* Set up video transfer if endpoint found */
    if (sink->ep_video_in.found) {
        sink->video_transfer = libusb_alloc_transfer(0);
        if (!sink->video_transfer) {
            sink_log(sink, "ERROR: Failed to allocate video transfer");
            return -1;
        }

        libusb_fill_bulk_transfer(sink->video_transfer,
                                  sink->handle,
                                  sink->ep_video_in.address,
                                  sink->video_buffer,
                                  VIDEO_BUFFER_SIZE,
                                  video_transfer_cb,
                                  sink,
                                  BULK_TIMEOUT);

        ret = libusb_submit_transfer(sink->video_transfer);
        if (ret < 0) {
            sink_log(sink, "WARNING: Failed to submit video transfer: %s",
                     libusb_strerror(ret));
        } else {
            sink_log(sink, "Video transfer started on EP 0x%02X",
                     sink->ep_video_in.address);
        }
    }

    /* Set up audio transfer if endpoint found */
    if (sink->ep_audio_in.found) {
        sink->audio_transfer = libusb_alloc_transfer(0);
        if (!sink->audio_transfer) {
            sink_log(sink, "ERROR: Failed to allocate audio transfer");
            return -1;
        }

        libusb_fill_bulk_transfer(sink->audio_transfer,
                                  sink->handle,
                                  sink->ep_audio_in.address,
                                  sink->audio_buffer,
                                  AUDIO_BUFFER_SIZE,
                                  audio_transfer_cb,
                                  sink,
                                  BULK_TIMEOUT);

        ret = libusb_submit_transfer(sink->audio_transfer);
        if (ret < 0) {
            sink_log(sink, "WARNING: Failed to submit audio transfer: %s",
                     libusb_strerror(ret));
        } else {
            sink_log(sink, "Audio transfer started on EP 0x%02X",
                     sink->ep_audio_in.address);
        }
    }

    /* Set up control/status transfer if endpoint found */
    if (sink->ep_ctrl_in.found) {
        sink->ctrl_transfer = libusb_alloc_transfer(0);
        if (!sink->ctrl_transfer) {
            sink_log(sink, "ERROR: Failed to allocate ctrl transfer");
            return -1;
        }

        /* Use interrupt transfer for interrupt endpoints */
        if (sink->ep_ctrl_in.type == LIBUSB_TRANSFER_TYPE_INTERRUPT) {
            libusb_fill_interrupt_transfer(sink->ctrl_transfer,
                                           sink->handle,
                                           sink->ep_ctrl_in.address,
                                           sink->ctrl_buffer,
                                           CTRL_BUFFER_SIZE,
                                           ctrl_transfer_cb,
                                           sink,
                                           BULK_TIMEOUT);
        } else {
            libusb_fill_bulk_transfer(sink->ctrl_transfer,
                                      sink->handle,
                                      sink->ep_ctrl_in.address,
                                      sink->ctrl_buffer,
                                      CTRL_BUFFER_SIZE,
                                      ctrl_transfer_cb,
                                      sink,
                                      BULK_TIMEOUT);
        }

        ret = libusb_submit_transfer(sink->ctrl_transfer);
        if (ret < 0) {
            sink_log(sink, "WARNING: Failed to submit ctrl transfer: %s",
                     libusb_strerror(ret));
        } else {
            sink_log(sink, "Control transfer started on EP 0x%02X",
                     sink->ep_ctrl_in.address);
        }
    }

    sink_log(sink, "Transfers started. Waiting for data...");
    return 0;
}

/*
 * Stop all async transfers
 */
void sink_stop_transfers(carplay_sink_t *sink) {
    sink_log(sink, "Stopping transfers...");

    if (sink->video_transfer) {
        libusb_cancel_transfer(sink->video_transfer);
        libusb_free_transfer(sink->video_transfer);
        sink->video_transfer = NULL;
    }

    if (sink->audio_transfer) {
        libusb_cancel_transfer(sink->audio_transfer);
        libusb_free_transfer(sink->audio_transfer);
        sink->audio_transfer = NULL;
    }

    if (sink->ctrl_transfer) {
        libusb_cancel_transfer(sink->ctrl_transfer);
        libusb_free_transfer(sink->ctrl_transfer);
        sink->ctrl_transfer = NULL;
    }
}

/*
 * Poll for events (process async transfers)
 */
int sink_poll(carplay_sink_t *sink, int timeout_ms) {
    struct timeval tv;
    int ret;

    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    ret = libusb_handle_events_timeout(sink->ctx, &tv);
    if (ret < 0 && ret != LIBUSB_ERROR_TIMEOUT) {
        sink_log(sink, "ERROR: libusb_handle_events: %s",
                 libusb_strerror(ret));
        return -1;
    }

    return 0;
}

/*
 * Send touch event to dongle
 */
int sink_send_touch(carplay_sink_t *sink, uint16_t x, uint16_t y, bool down) {
    touch_report_t report;
    int transferred;
    int ret;

    if (!sink->ep_ctrl_out.found) {
        sink_log(sink, "No control OUT endpoint for touch");
        return -1;
    }

    memset(&report, 0, sizeof(report));
    report.report_id = 1;
    report.contact_count = 1;
    report.x = x;
    report.y = y;
    report.tip_switch = down ? 1 : 0;
    report.contact_id = 0;

    ret = libusb_bulk_transfer(sink->handle,
                               sink->ep_ctrl_out.address,
                               (uint8_t *)&report, sizeof(report),
                               &transferred, CTRL_TIMEOUT);

    if (ret < 0) {
        sink_log(sink, "Touch send failed: %s", libusb_strerror(ret));
        return -1;
    }

    if (opt_verbose) {
        sink_log(sink, "Touch: (%d, %d) %s", x, y, down ? "DOWN" : "UP");
    }

    return 0;
}

/*
 * Send raw HID data
 */
int sink_send_hid(carplay_sink_t *sink, const uint8_t *data, size_t len) {
    int transferred;
    int ret;

    if (!sink->ep_ctrl_out.found) {
        return -1;
    }

    ret = libusb_bulk_transfer(sink->handle,
                               sink->ep_ctrl_out.address,
                               (uint8_t *)data, len,
                               &transferred, CTRL_TIMEOUT);

    return (ret < 0) ? -1 : transferred;
}

/*
 * Print usage
 */
static void print_usage(const char *prog) {
    printf("CarPlay USB Sink - Fake Head Unit\n");
    printf("For authorized security research only.\n\n");
    printf("Usage: sudo %s [options]\n\n", prog);
    printf("Options:\n");
    printf("  -c <config>   USB config (3=CarPlay, 4=CarPlay+Eth) [default: 3]\n");
    printf("  -o <dir>      Output directory [default: ./carplay_capture]\n");
    printf("  -v            Verbose output\n");
    printf("  -p            Phase 1 only (detect/open, no transfers)\n");
    printf("  -h            Show this help\n");
    printf("\nExample:\n");
    printf("  sudo %s -c 3 -o /tmp/capture -v\n", prog);
    printf("\nConnect dongle via USB, then run this program.\n");
    printf("Check shim logs on dongle: cat /tmp/carplay_shim.log\n");
}

/*
 * Print statistics
 */
static void print_stats(carplay_sink_t *sink) {
    sink_log(sink, "=== Statistics ===");
    sink_log(sink, "Video bytes  : %llu", (unsigned long long)sink->video_bytes);
    sink_log(sink, "Audio bytes  : %llu", (unsigned long long)sink->audio_bytes);
    sink_log(sink, "Ctrl packets : %llu", (unsigned long long)sink->ctrl_packets);
    sink_log(sink, "Errors       : %llu", (unsigned long long)sink->errors);
    sink_log(sink, "Output dir   : %s", opt_outdir);
}

/*
 * Main entry point
 */
int main(int argc, char *argv[]) {
    carplay_sink_t sink;
    int opt;
    int ret = 0;

    /* Parse options */
    while ((opt = getopt(argc, argv, "c:o:vph")) != -1) {
        switch (opt) {
            case 'c':
                opt_config = atoi(optarg);
                if (opt_config < 1 || opt_config > 4) {
                    fprintf(stderr, "Invalid config: %d (use 1-4)\n", opt_config);
                    return 1;
                }
                break;
            case 'o':
                strncpy(opt_outdir, optarg, sizeof(opt_outdir) - 1);
                break;
            case 'v':
                opt_verbose = true;
                break;
            case 'p':
                opt_phase1_only = true;
                break;
            case 'h':
            default:
                print_usage(argv[0]);
                return (opt == 'h') ? 0 : 1;
        }
    }

    printf("CarPlay USB Sink v1.0\n");
    printf("Config: %d, Output: %s, Verbose: %s, Phase1: %s\n",
           opt_config, opt_outdir,
           opt_verbose ? "yes" : "no",
           opt_phase1_only ? "yes" : "no");
    printf("----------------------------------------\n");

    /* Check for root */
    if (geteuid() != 0) {
        fprintf(stderr, "WARNING: Not running as root. USB access may fail.\n");
        fprintf(stderr, "Try: sudo %s\n\n", argv[0]);
    }

    /* Install signal handlers */
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    /* Initialize sink */
    if (sink_init(&sink) < 0) {
        return 1;
    }
    g_sink = &sink;

    /* Phase 1: Find and open device */
    if (sink_find_device(&sink) < 0) {
        ret = 1;
        goto cleanup;
    }

    if (sink_open_device(&sink) < 0) {
        ret = 1;
        goto cleanup;
    }

    sink_print_device_info(&sink);

    /* Set configuration */
    if (sink_set_config(&sink, opt_config) < 0) {
        ret = 1;
        goto cleanup;
    }

    /* Phase 2: Discover endpoints */
    if (sink_discover_endpoints(&sink) < 0) {
        ret = 1;
        goto cleanup;
    }

    /* Claim interfaces */
    if (sink_claim_interfaces(&sink) < 0) {
        ret = 1;
        goto cleanup;
    }

    sink_log(&sink, "Phase 1 complete - device opened and interfaces claimed");
    sink_log(&sink, "Check dongle shim: curl http://192.168.1.101:8891/api/status");

    if (opt_phase1_only) {
        sink_log(&sink, "Phase 1 only mode - waiting 30 seconds...");
        sleep(30);
        goto cleanup;
    }

    /* Try iAP2 init (may fail, not fatal) */
    sink_iap2_init(&sink);

    /* Phase 3: Start data transfers */
    if (sink_start_transfers(&sink) < 0) {
        ret = 1;
        goto cleanup;
    }

    sink_log(&sink, "Running... Press Ctrl+C to stop.");

    /* Main loop */
    while (g_running && sink.running) {
        if (sink_poll(&sink, POLL_TIMEOUT) < 0) {
            break;
        }

        /* Print periodic status */
        static time_t last_status = 0;
        time_t now = time(NULL);
        if (now - last_status >= 10) {
            sink_log(&sink, "Status: V=%lluB A=%lluB C=%llu E=%llu",
                     (unsigned long long)sink.video_bytes,
                     (unsigned long long)sink.audio_bytes,
                     (unsigned long long)sink.ctrl_packets,
                     (unsigned long long)sink.errors);
            last_status = now;
        }
    }

cleanup:
    print_stats(&sink);
    sink_cleanup(&sink);
    g_sink = NULL;

    return ret;
}
