/*
 * libcp_wrapper.c - CarPlay Library Wrapper Implementation
 * Dynamic loading of libcarplay.so via dlopen/dlsym
 *
 * For authorized security research and educational purposes
 */

#include "libcp_wrapper.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>

/* Debug logging */
#define LIBCP_DEBUG 1

#if LIBCP_DEBUG
#define LOG(fmt, ...) printf("[libcp] " fmt "\n", ##__VA_ARGS__)
#define LOG_ERR(fmt, ...) fprintf(stderr, "[libcp] ERROR: " fmt "\n", ##__VA_ARGS__)
#else
#define LOG(fmt, ...)
#define LOG_ERR(fmt, ...)
#endif

/* Helper macro for loading symbols */
#define LOAD_SYM(cp, name) do { \
    (cp)->name = (name##_fn)dlsym((cp)->lib_handle, #name); \
    if (!(cp)->name) { \
        LOG("Warning: dlsym failed for %s: %s", #name, dlerror()); \
    } else { \
        LOG("Loaded symbol: %s at %p", #name, (void*)(cp)->name); \
    } \
} while(0)

/* Alternative symbol names to try (from RE analysis) */
#define LOAD_SYM_ALT(cp, name, alt) do { \
    (cp)->name = (name##_fn)dlsym((cp)->lib_handle, #name); \
    if (!(cp)->name) { \
        (cp)->name = (name##_fn)dlsym((cp)->lib_handle, alt); \
    } \
    if (!(cp)->name) { \
        LOG("Warning: dlsym failed for %s/%s", #name, alt); \
    } else { \
        LOG("Loaded symbol: %s", (cp)->name ? #name : alt); \
    } \
} while(0)

/*
 * Stub delegate callbacks
 * These provide minimal logging without affecting CarPlay behavior
 */
static void stub_on_session_started(void *ctx)
{
    (void)ctx;
    LOG("Callback: Session started");
}

static void stub_on_session_stopped(void *ctx)
{
    (void)ctx;
    LOG("Callback: Session stopped");
}

static void stub_on_video_frame(void *ctx, void *data, int len)
{
    (void)ctx;
    (void)data;
    /* Don't log every frame - too noisy */
    static int frame_count = 0;
    frame_count++;
    if (frame_count % 100 == 0) {
        LOG("Callback: Video frame %d (len=%d)", frame_count, len);
    }
}

static void stub_on_audio_data(void *ctx, void *data, int len)
{
    (void)ctx;
    (void)data;
    (void)len;
    /* Don't log audio - too noisy */
}

static void stub_on_mode_changed(void *ctx, int mode)
{
    (void)ctx;
    LOG("Callback: Mode changed to %d", mode);
}

static void stub_on_device_connected(void *ctx)
{
    (void)ctx;
    LOG("Callback: Device connected");
}

static void stub_on_device_disconnected(void *ctx)
{
    (void)ctx;
    LOG("Callback: Device disconnected");
}

static void stub_on_error(void *ctx, int code)
{
    (void)ctx;
    LOG_ERR("Callback: Error code %d", code);
}

static void stub_on_phone_call(void *ctx, int state)
{
    const char *state_str;
    FILE *f;

    (void)ctx;

    /* Decode state - based on common CarPlay phone state values */
    switch (state) {
        case 0: state_str = "idle"; break;
        case 1: state_str = "incoming"; break;
        case 2: state_str = "outgoing"; break;
        case 3: state_str = "active"; break;
        case 4: state_str = "held"; break;
        case 5: state_str = "disconnecting"; break;
        default: state_str = "unknown"; break;
    }

    LOG("=== PHONE EVENT === state=%d (%s)", state, state_str);

    /* Log to file for analysis */
    f = fopen("/tmp/cpcp_events.log", "a");
    if (f) {
        time_t now = time(NULL);
        fprintf(f, "[%lu] PHONE state=%d (%s)\n", (unsigned long)now, state, state_str);
        fclose(f);
    }
}

static void stub_on_navigation(void *ctx, void *data)
{
    FILE *f;

    (void)ctx;

    LOG("Callback: Navigation event (data=%p)", data);

    /* Log to file for analysis */
    f = fopen("/tmp/cpcp_events.log", "a");
    if (f) {
        time_t now = time(NULL);
        fprintf(f, "[%lu] NAVIGATION event data=%p\n", (unsigned long)now, data);
        fclose(f);
    }
}

/*
 * Reserved callback slots - may contain notification/message data
 * Log everything to help identify what data comes through
 */
static void stub_reserved_0(void *ctx, void *data, int len)
{
    FILE *f;

    (void)ctx;

    LOG("=== RESERVED CALLBACK 0 === data=%p len=%d", data, len);

    f = fopen("/tmp/cpcp_events.log", "a");
    if (f) {
        time_t now = time(NULL);
        fprintf(f, "[%lu] RESERVED_0 data=%p len=%d\n", (unsigned long)now, data, len);
        fclose(f);
    }
}

static void stub_reserved_1(void *ctx, void *data, int len)
{
    FILE *f;

    (void)ctx;

    LOG("=== RESERVED CALLBACK 1 === data=%p len=%d", data, len);

    f = fopen("/tmp/cpcp_events.log", "a");
    if (f) {
        time_t now = time(NULL);
        fprintf(f, "[%lu] RESERVED_1 data=%p len=%d\n", (unsigned long)now, data, len);
        fclose(f);
    }
}

static void stub_reserved_2(void *ctx, int code)
{
    FILE *f;

    (void)ctx;

    LOG("=== RESERVED CALLBACK 2 === code=%d", code);

    f = fopen("/tmp/cpcp_events.log", "a");
    if (f) {
        time_t now = time(NULL);
        fprintf(f, "[%lu] RESERVED_2 code=%d\n", (unsigned long)now, code);
        fclose(f);
    }
}

static void stub_reserved_3(void *ctx, int code)
{
    FILE *f;

    (void)ctx;

    LOG("=== RESERVED CALLBACK 3 === code=%d", code);

    f = fopen("/tmp/cpcp_events.log", "a");
    if (f) {
        time_t now = time(NULL);
        fprintf(f, "[%lu] RESERVED_3 code=%d\n", (unsigned long)now, code);
        fclose(f);
    }
}

/* Default delegate with stub callbacks */
static CarPlayDelegate_t stub_delegate = {
    .on_session_started    = stub_on_session_started,
    .on_session_stopped    = stub_on_session_stopped,
    .on_video_frame        = stub_on_video_frame,
    .on_audio_data         = stub_on_audio_data,
    .on_mode_changed       = stub_on_mode_changed,
    .on_device_connected   = stub_on_device_connected,
    .on_device_disconnected = stub_on_device_disconnected,
    .on_error              = stub_on_error,
    .on_phone_call         = stub_on_phone_call,
    .on_navigation         = stub_on_navigation,
    .reserved              = {
        (void*)stub_reserved_0,
        (void*)stub_reserved_1,
        (void*)stub_reserved_2,
        (void*)stub_reserved_3,
        NULL, NULL, NULL, NULL
    }
};

/*
 * Global capture state pointer - accessible from callbacks
 * This is set when capture starts and cleared when it stops
 */
static capture_state_t *g_capture = NULL;

/*
 * Helper: hexdump for debug output
 */
static void hexdump(const char *label, const void *data, size_t len)
{
    const unsigned char *p = (const unsigned char *)data;
    size_t i;

    printf("[libcp] %s (%zu bytes):\n", label, len);
    for (i = 0; i < len; i++) {
        if (i % 16 == 0) printf("  %04zx: ", i);
        printf("%02x ", p[i]);
        if (i % 16 == 15 || i == len - 1) {
            /* Print ASCII representation */
            size_t j, start = i - (i % 16);
            if (i % 16 != 15) {
                for (j = i % 16 + 1; j < 16; j++) printf("   ");
            }
            printf(" |");
            for (j = start; j <= i; j++) {
                printf("%c", (p[j] >= 32 && p[j] < 127) ? p[j] : '.');
            }
            printf("|\n");
        }
    }
}

/*
 * Screen capture callback - receives H.264 or raw frames
 * Called by libcarplay when video data is available
 */
static void screen_player_callback(void *ctx, void *data, int len, int flags)
{
    (void)ctx;

    if (!g_capture || !g_capture->screen_capturing) return;

    g_capture->screen_frames++;
    g_capture->screen_bytes += len;

    if (g_capture->screen_file && data && len > 0) {
        fwrite(data, 1, len, g_capture->screen_file);
        fflush(g_capture->screen_file);
    }

    /* Log frame info - first few and then periodically */
    if (g_capture->screen_frames <= 5 || g_capture->screen_frames % 100 == 0) {
        LOG("Screen frame %llu: %d bytes, flags=0x%x",
            (unsigned long long)g_capture->screen_frames, len, flags);

        /* Hexdump first 32 bytes of first few frames to identify format */
        if (g_capture->screen_frames <= 3 && data && len > 0) {
            hexdump("screen_frame_header", data, len > 32 ? 32 : len);
        }
    }
}

/*
 * Audio capture callback - receives PCM or encoded audio
 * Called by libcarplay when audio data is available
 */
static void audio_player_callback(void *ctx, void *data, int len, int format)
{
    (void)ctx;

    if (!g_capture || !g_capture->audio_capturing) return;

    g_capture->audio_samples++;
    g_capture->audio_bytes += len;

    if (g_capture->audio_file && data && len > 0) {
        fwrite(data, 1, len, g_capture->audio_file);
        fflush(g_capture->audio_file);
    }

    /* Log every 100 samples to avoid spam */
    if (g_capture->audio_samples <= 5 || g_capture->audio_samples % 100 == 0) {
        LOG("Audio sample %llu: %d bytes, format=%d",
            (unsigned long long)g_capture->audio_samples, len, format);

        /* Hexdump first few samples to identify format */
        if (g_capture->audio_samples <= 3 && data && len > 0) {
            hexdump("audio_sample_header", data, len > 32 ? 32 : len);
        }
    }
}

/*
 * Initialize the library wrapper
 * Loads libcarplay.so and resolves function symbols
 */
int libcp_init(libcp_t *cp, const char *lib_path)
{
    const char *path;

    if (!cp) {
        return -1;
    }

    memset(cp, 0, sizeof(*cp));
    path = lib_path ? lib_path : LIBCARPLAY_PATH;

    LOG("Loading library: %s", path);

    /* Load the shared library */
    cp->lib_handle = dlopen(path, RTLD_NOW);
    if (!cp->lib_handle) {
        LOG_ERR("dlopen failed: %s", dlerror());
        return -1;
    }

    LOG("Library loaded successfully");

    /* Load all known symbols */
    LOAD_SYM(cp, CreateCarPlay);
    LOAD_SYM(cp, StartCarPlay);
    LOAD_SYM(cp, StopCarPlay);
    LOAD_SYM(cp, DestroyCarPlay);
    LOAD_SYM(cp, SetDelegate);
    LOAD_SYM(cp, SetDeviceId);
    LOAD_SYM(cp, SetBTId);
    LOAD_SYM(cp, SendTouch);
    LOAD_SYM(cp, SendHIDData);
    LOAD_SYM(cp, SendSiriAction);
    LOAD_SYM(cp, SendKnobEvent);
    LOAD_SYM(cp, TakeScreen);
    LOAD_SYM(cp, TakeMainAudio);
    LOAD_SYM(cp, SetNightMode);
    LOAD_SYM(cp, SetVideoConfig);
    LOAD_SYM(cp, SendMediaCommand);
    LOAD_SYM(cp, SendPhoneCommand);
    LOAD_SYM(cp, SendNavCommand);

    /* Load capture/injection symbols */
    LOAD_SYM(cp, SetScreenPlayer);
    LOAD_SYM(cp, SetAudioPlayer);
    LOAD_SYM(cp, UntakeScreen);
    LOAD_SYM(cp, UntakeMainAudio);
    LOAD_SYM(cp, BorrowScreen);
    LOAD_SYM(cp, UnborrowScreen);
    LOAD_SYM(cp, BorrowMainAudio);
    LOAD_SYM(cp, UnborrowMainAudio);
    LOAD_SYM(cp, SetVideoPlayerOutputFormat);
    LOAD_SYM(cp, SetAudioVolume);
    LOAD_SYM(cp, SendForceKeyFrame);
    LOAD_SYM(cp, DuckAudio);
    LOAD_SYM(cp, UnduckAudio);

    /* Check minimum required symbols */
    if (!cp->CreateCarPlay) {
        LOG_ERR("Critical symbol CreateCarPlay not found");
        dlclose(cp->lib_handle);
        cp->lib_handle = NULL;
        return -1;
    }

    cp->initialized = true;
    LOG("Library initialized with %d symbols loaded",
        (cp->CreateCarPlay ? 1 : 0) + (cp->StartCarPlay ? 1 : 0) +
        (cp->StopCarPlay ? 1 : 0) + (cp->SendTouch ? 1 : 0) +
        (cp->SendSiriAction ? 1 : 0) + (cp->SendKnobEvent ? 1 : 0));

    return 0;
}

/*
 * Cleanup and unload library
 */
void libcp_cleanup(libcp_t *cp)
{
    if (!cp) return;

    /* Stop any active captures */
    if (cp->capture.screen_capturing) {
        libcp_stop_screen_capture(cp);
    }
    if (cp->capture.audio_capturing) {
        libcp_stop_audio_capture(cp);
    }

    /* Clear global capture pointer */
    if (g_capture == &cp->capture) {
        g_capture = NULL;
    }

    if (cp->connected) {
        libcp_stop_session(cp);
    }

    if (cp->cp_context && cp->DestroyCarPlay) {
        LOG("Destroying CarPlay context");
        cp->DestroyCarPlay(cp->cp_context);
        cp->cp_context = NULL;
    }

    if (cp->lib_handle) {
        LOG("Unloading library");
        dlclose(cp->lib_handle);
        cp->lib_handle = NULL;
    }

    cp->initialized = false;
    LOG("Cleanup complete");
}

/*
 * Start CarPlay session
 */
int libcp_start_session(libcp_t *cp, const char *device_id, const char *bt_mac)
{
    int ret;

    if (!cp || !cp->initialized) {
        LOG_ERR("Library not initialized");
        return -1;
    }

    if (cp->connected) {
        LOG("Session already active");
        return 0;
    }

    /* Store configuration */
    if (device_id) {
        strncpy(cp->device_id, device_id, sizeof(cp->device_id) - 1);
    } else {
        strcpy(cp->device_id, "cpcp-device");
    }

    if (bt_mac) {
        strncpy(cp->bt_mac, bt_mac, sizeof(cp->bt_mac) - 1);
    } else {
        strcpy(cp->bt_mac, "00:00:00:00:00:00");
    }

    LOG("Starting session with device_id=%s, bt_mac=%s",
        cp->device_id, cp->bt_mac);

    /* Create CarPlay context
     * Note: config parameter format is unknown from RE
     * Starting with NULL, will add fields if crashes indicate requirements */
    cp->cp_context = cp->CreateCarPlay(NULL);
    if (!cp->cp_context) {
        LOG_ERR("CreateCarPlay returned NULL");
        return -1;
    }
    LOG("CarPlay context created: %p", cp->cp_context);

    /* Set delegate for callbacks */
    if (cp->SetDelegate) {
        ret = cp->SetDelegate(cp->cp_context, &stub_delegate);
        LOG("SetDelegate returned %d", ret);
    }

    /* Set device identifiers */
    if (cp->SetDeviceId) {
        ret = cp->SetDeviceId(cp->cp_context, cp->device_id);
        LOG("SetDeviceId returned %d", ret);
    }

    if (cp->SetBTId) {
        ret = cp->SetBTId(cp->cp_context, cp->bt_mac);
        LOG("SetBTId returned %d", ret);
    }

    /* Configure video output */
    if (cp->SetVideoConfig) {
        ret = cp->SetVideoConfig(cp->cp_context, CARPLAY_WIDTH, CARPLAY_HEIGHT, 30);
        LOG("SetVideoConfig returned %d", ret);
    }

    /* Start the CarPlay session */
    if (cp->StartCarPlay) {
        ret = cp->StartCarPlay(cp->cp_context);
        LOG("StartCarPlay returned %d", ret);
        if (ret != 0) {
            LOG_ERR("StartCarPlay failed with %d", ret);
            if (cp->DestroyCarPlay) {
                cp->DestroyCarPlay(cp->cp_context);
            }
            cp->cp_context = NULL;
            return -1;
        }
    }

    /* Take control of screen and audio */
    if (cp->TakeScreen) {
        ret = cp->TakeScreen(cp->cp_context);
        LOG("TakeScreen returned %d", ret);
    }

    if (cp->TakeMainAudio) {
        ret = cp->TakeMainAudio(cp->cp_context);
        LOG("TakeMainAudio returned %d", ret);
    }

    cp->connected = true;
    LOG("Session started successfully");
    return 0;
}

/*
 * Stop CarPlay session
 */
int libcp_stop_session(libcp_t *cp)
{
    int ret = 0;

    if (!cp || !cp->initialized) {
        return -1;
    }

    if (!cp->connected) {
        return 0;
    }

    LOG("Stopping session");

    if (cp->StopCarPlay && cp->cp_context) {
        ret = cp->StopCarPlay(cp->cp_context);
        LOG("StopCarPlay returned %d", ret);
    }

    if (cp->DestroyCarPlay && cp->cp_context) {
        cp->DestroyCarPlay(cp->cp_context);
        LOG("CarPlay context destroyed");
    }

    cp->cp_context = NULL;
    cp->connected = false;

    LOG("Session stopped");
    return ret;
}

/*
 * Check if session is active
 */
bool libcp_is_connected(libcp_t *cp)
{
    return cp && cp->connected;
}

/*
 * Get current timestamp in milliseconds
 */
static uint32_t get_timestamp_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

/*
 * Send touch event
 */
int libcp_send_touch(libcp_t *cp, uint16_t x, uint16_t y,
                     libcp_touch_action_t action, uint8_t finger)
{
    libcp_touch_data_t touch;
    int ret;

    if (!cp || !cp->connected || !cp->SendTouch) {
        return -1;
    }

    /* Clamp coordinates to valid range */
    if (x > CARPLAY_WIDTH) x = CARPLAY_WIDTH;
    if (y > CARPLAY_HEIGHT) y = CARPLAY_HEIGHT;

    /* Fill touch data structure */
    touch.x = x;
    touch.y = y;
    touch.action = (uint8_t)action;
    touch.finger = finger;
    touch.pressure = 500;  /* Medium pressure */
    touch.timestamp = get_timestamp_ms();

    ret = cp->SendTouch(cp->cp_context, &touch);

    LOG("Touch: x=%d y=%d action=%d finger=%d -> %d",
        x, y, action, finger, ret);

    return ret;
}

/*
 * Send tap (down + up)
 */
int libcp_send_tap(libcp_t *cp, uint16_t x, uint16_t y)
{
    int ret;

    ret = libcp_send_touch(cp, x, y, LIBCP_TOUCH_DOWN, 0);
    if (ret < 0) return ret;

    usleep(50000);  /* 50ms delay */

    ret = libcp_send_touch(cp, x, y, LIBCP_TOUCH_UP, 0);
    return ret;
}

/*
 * Send Siri command
 */
int libcp_send_siri(libcp_t *cp, bool start)
{
    if (!cp || !cp->connected) {
        return -1;
    }

    if (cp->SendSiriAction) {
        int action = start ? LIBCP_HID_SIRI_START : LIBCP_HID_SIRI_STOP;
        LOG("Siri: %s", start ? "start" : "stop");
        return cp->SendSiriAction(cp->cp_context, action);
    }

    /* Fallback to HID data if SendSiriAction not available */
    if (cp->SendHIDData) {
        uint8_t hid_data[4];
        hid_data[0] = start ? LIBCP_HID_SIRI_START : LIBCP_HID_SIRI_STOP;
        hid_data[1] = 0;
        hid_data[2] = 0;
        hid_data[3] = 0;
        return cp->SendHIDData(cp->cp_context, hid_data, 4);
    }

    return -1;
}

/*
 * Send knob rotation
 */
int libcp_send_knob(libcp_t *cp, int direction, int clicks)
{
    int i, ret = 0;

    if (!cp || !cp->connected) {
        return -1;
    }

    LOG("Knob: direction=%d clicks=%d", direction, clicks);

    for (i = 0; i < clicks && ret == 0; i++) {
        if (cp->SendKnobEvent) {
            ret = cp->SendKnobEvent(cp->cp_context, direction);
        } else if (cp->SendHIDData) {
            uint8_t hid_data[4];
            hid_data[0] = direction > 0 ? LIBCP_HID_KNOB_RIGHT : LIBCP_HID_KNOB_LEFT;
            hid_data[1] = 0;
            hid_data[2] = 0;
            hid_data[3] = 0;
            ret = cp->SendHIDData(cp->cp_context, hid_data, 4);
        } else {
            return -1;
        }

        if (clicks > 1 && i < clicks - 1) {
            usleep(50000);  /* 50ms between clicks */
        }
    }

    return ret;
}

/*
 * Send home button
 */
int libcp_send_home(libcp_t *cp)
{
    if (!cp || !cp->connected) {
        return -1;
    }

    LOG("Home button");

    if (cp->SendNavCommand) {
        return cp->SendNavCommand(cp->cp_context, LIBCP_HID_HOME);
    }

    if (cp->SendHIDData) {
        uint8_t hid_data[4] = {LIBCP_HID_HOME, 0, 0, 0};
        return cp->SendHIDData(cp->cp_context, hid_data, 4);
    }

    return -1;
}

/*
 * Send back button
 */
int libcp_send_back(libcp_t *cp)
{
    if (!cp || !cp->connected) {
        return -1;
    }

    LOG("Back button");

    if (cp->SendNavCommand) {
        return cp->SendNavCommand(cp->cp_context, LIBCP_HID_BACK);
    }

    if (cp->SendHIDData) {
        uint8_t hid_data[4] = {LIBCP_HID_BACK, 0, 0, 0};
        return cp->SendHIDData(cp->cp_context, hid_data, 4);
    }

    return -1;
}

/*
 * Media controls
 */
int libcp_send_media_play(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;
    LOG("Media: play");

    if (cp->SendMediaCommand) {
        return cp->SendMediaCommand(cp->cp_context, LIBCP_HID_MEDIA_PLAY);
    }
    if (cp->SendHIDData) {
        uint8_t hid_data[4] = {LIBCP_HID_MEDIA_PLAY, 0, 0, 0};
        return cp->SendHIDData(cp->cp_context, hid_data, 4);
    }
    return -1;
}

int libcp_send_media_pause(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;
    LOG("Media: pause");

    if (cp->SendMediaCommand) {
        return cp->SendMediaCommand(cp->cp_context, LIBCP_HID_MEDIA_PAUSE);
    }
    if (cp->SendHIDData) {
        uint8_t hid_data[4] = {LIBCP_HID_MEDIA_PAUSE, 0, 0, 0};
        return cp->SendHIDData(cp->cp_context, hid_data, 4);
    }
    return -1;
}

int libcp_send_media_next(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;
    LOG("Media: next");

    if (cp->SendMediaCommand) {
        return cp->SendMediaCommand(cp->cp_context, LIBCP_HID_MEDIA_NEXT);
    }
    if (cp->SendHIDData) {
        uint8_t hid_data[4] = {LIBCP_HID_MEDIA_NEXT, 0, 0, 0};
        return cp->SendHIDData(cp->cp_context, hid_data, 4);
    }
    return -1;
}

int libcp_send_media_prev(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;
    LOG("Media: prev");

    if (cp->SendMediaCommand) {
        return cp->SendMediaCommand(cp->cp_context, LIBCP_HID_MEDIA_PREV);
    }
    if (cp->SendHIDData) {
        uint8_t hid_data[4] = {LIBCP_HID_MEDIA_PREV, 0, 0, 0};
        return cp->SendHIDData(cp->cp_context, hid_data, 4);
    }
    return -1;
}

/*
 * Phone controls
 */
int libcp_send_phone_answer(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;
    LOG("Phone: answer");

    if (cp->SendPhoneCommand) {
        return cp->SendPhoneCommand(cp->cp_context, LIBCP_HID_PHONE_ANSWER);
    }
    if (cp->SendHIDData) {
        uint8_t hid_data[4] = {LIBCP_HID_PHONE_ANSWER, 0, 0, 0};
        return cp->SendHIDData(cp->cp_context, hid_data, 4);
    }
    return -1;
}

int libcp_send_phone_hangup(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;
    LOG("Phone: hangup");

    if (cp->SendPhoneCommand) {
        return cp->SendPhoneCommand(cp->cp_context, LIBCP_HID_PHONE_HANGUP);
    }
    if (cp->SendHIDData) {
        uint8_t hid_data[4] = {LIBCP_HID_PHONE_HANGUP, 0, 0, 0};
        return cp->SendHIDData(cp->cp_context, hid_data, 4);
    }
    return -1;
}

/*
 * Session control - bring to foreground/background
 * These map to CarPlay session state changes
 */
int libcp_send_foreground(libcp_t *cp)
{
    if (!cp || !cp->initialized) return -1;

    LOG("Session: foreground");

    /* If not connected, start session */
    if (!cp->connected) {
        return libcp_start_session(cp, cp->device_id, cp->bt_mac);
    }

    /* Take screen and audio control */
    if (cp->TakeScreen) {
        cp->TakeScreen(cp->cp_context);
    }
    if (cp->TakeMainAudio) {
        cp->TakeMainAudio(cp->cp_context);
    }

    return 0;
}

int libcp_send_background(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;

    LOG("Session: background");

    /* Don't stop session, just indicate background state */
    /* The actual implementation may need to call a specific API */
    return 0;
}

/*
 * Start screen capture
 * Installs callback and begins writing frames to file
 */
int libcp_start_screen_capture(libcp_t *cp, const char *filename)
{
    int ret;

    if (!cp || !cp->connected) {
        LOG_ERR("Cannot start screen capture: not connected");
        return -1;
    }

    if (cp->capture.screen_capturing) {
        LOG("Screen capture already active");
        return 0;
    }

    /* Set global capture pointer for callback */
    g_capture = &cp->capture;

    /* Open output file if specified */
    if (filename) {
        cp->capture.screen_file = fopen(filename, "wb");
        if (!cp->capture.screen_file) {
            LOG_ERR("Failed to open %s: %s", filename, strerror(errno));
            return -1;
        }
        LOG("Screen capture output: %s", filename);
    }

    /* Install screen player callback */
    if (cp->SetScreenPlayer) {
        ret = cp->SetScreenPlayer(cp->cp_context, screen_player_callback, cp);
        LOG("SetScreenPlayer returned %d", ret);
    } else {
        LOG("SetScreenPlayer not available - frames may come via delegate");
    }

    /* Request keyframe to start clean */
    if (cp->SendForceKeyFrame) {
        ret = cp->SendForceKeyFrame(cp->cp_context);
        LOG("SendForceKeyFrame returned %d", ret);
    }

    /* Make sure we have screen ownership */
    if (cp->TakeScreen) {
        ret = cp->TakeScreen(cp->cp_context);
        LOG("TakeScreen returned %d", ret);
    }

    cp->capture.screen_capturing = true;
    cp->capture.screen_frames = 0;
    cp->capture.screen_bytes = 0;

    LOG("Screen capture started -> %s", filename ? filename : "(memory only)");
    return 0;
}

/*
 * Stop screen capture
 */
int libcp_stop_screen_capture(libcp_t *cp)
{
    if (!cp) return -1;

    if (!cp->capture.screen_capturing) {
        return 0;
    }

    cp->capture.screen_capturing = false;

    if (cp->capture.screen_file) {
        fclose(cp->capture.screen_file);
        cp->capture.screen_file = NULL;
    }

    LOG("Screen capture stopped: %llu frames, %llu bytes",
        (unsigned long long)cp->capture.screen_frames,
        (unsigned long long)cp->capture.screen_bytes);

    return 0;
}

/*
 * Start audio capture
 * Installs callback and begins writing audio to file
 */
int libcp_start_audio_capture(libcp_t *cp, const char *filename)
{
    int ret;

    if (!cp || !cp->connected) {
        LOG_ERR("Cannot start audio capture: not connected");
        return -1;
    }

    if (cp->capture.audio_capturing) {
        LOG("Audio capture already active");
        return 0;
    }

    /* Set global capture pointer for callback */
    g_capture = &cp->capture;

    /* Open output file if specified */
    if (filename) {
        cp->capture.audio_file = fopen(filename, "wb");
        if (!cp->capture.audio_file) {
            LOG_ERR("Failed to open %s: %s", filename, strerror(errno));
            return -1;
        }
        LOG("Audio capture output: %s", filename);
    }

    /* Install audio player callback */
    if (cp->SetAudioPlayer) {
        ret = cp->SetAudioPlayer(cp->cp_context, audio_player_callback, cp);
        LOG("SetAudioPlayer returned %d", ret);
    } else {
        LOG("SetAudioPlayer not available - audio may come via delegate");
    }

    /* Make sure we have audio ownership */
    if (cp->TakeMainAudio) {
        ret = cp->TakeMainAudio(cp->cp_context);
        LOG("TakeMainAudio returned %d", ret);
    }

    cp->capture.audio_capturing = true;
    cp->capture.audio_samples = 0;
    cp->capture.audio_bytes = 0;

    LOG("Audio capture started -> %s", filename ? filename : "(memory only)");
    return 0;
}

/*
 * Stop audio capture
 */
int libcp_stop_audio_capture(libcp_t *cp)
{
    if (!cp) return -1;

    if (!cp->capture.audio_capturing) {
        return 0;
    }

    cp->capture.audio_capturing = false;

    if (cp->capture.audio_file) {
        fclose(cp->capture.audio_file);
        cp->capture.audio_file = NULL;
    }

    LOG("Audio capture stopped: %llu samples, %llu bytes",
        (unsigned long long)cp->capture.audio_samples,
        (unsigned long long)cp->capture.audio_bytes);

    return 0;
}

/*
 * Set audio volume
 */
int libcp_set_volume(libcp_t *cp, int volume)
{
    if (!cp || !cp->connected) return -1;

    LOG("Setting volume to %d", volume);

    if (cp->SetAudioVolume) {
        return cp->SetAudioVolume(cp->cp_context, volume);
    }

    LOG("SetAudioVolume not available");
    return -1;
}

/*
 * Request keyframe
 */
int libcp_request_keyframe(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;

    LOG("Requesting keyframe");

    if (cp->SendForceKeyFrame) {
        return cp->SendForceKeyFrame(cp->cp_context);
    }

    LOG("SendForceKeyFrame not available");
    return -1;
}

/*
 * Duck audio (reduce volume temporarily)
 */
int libcp_duck_audio(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;

    LOG("Ducking audio");

    if (cp->DuckAudio) {
        return cp->DuckAudio(cp->cp_context);
    }

    LOG("DuckAudio not available");
    return -1;
}

/*
 * Unduck audio (restore volume)
 */
int libcp_unduck_audio(libcp_t *cp)
{
    if (!cp || !cp->connected) return -1;

    LOG("Unducking audio");

    if (cp->UnduckAudio) {
        return cp->UnduckAudio(cp->cp_context);
    }

    LOG("UnduckAudio not available");
    return -1;
}
