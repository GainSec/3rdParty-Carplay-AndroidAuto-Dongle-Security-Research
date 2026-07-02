/*
 * carplay_shim.c - Enhanced RE-Focused Wrapper for libcarplay.so
 *
 * Purpose: Comprehensive logging shim to capture ALL libcarplay.so API activity
 * for reverse engineering the CreateCarPlay() config format.
 *
 * Features:
 * - Logs ALL 44+ API function calls with full parameters
 * - Intercepts ALL 18 delegate callbacks with logging
 * - Hexdumps ALL binary data (config, touch, HID, iAP, etc.)
 * - Outputs to /tmp/carplay_shim.log for offline analysis
 * - Saves CreateCarPlay config to /tmp/carplay_config.bin
 *
 * Deploy as /tmp/libcarplay.so, then run:
 *   LD_LIBRARY_PATH=/tmp:/mnt/customer/app lylinkapp
 *
 * For authorized security research and educational purposes
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <time.h>
#include <ctype.h>

/* ============================================================
 * Configuration
 * ============================================================ */

#define REAL_LIBCARPLAY     "/mnt/customer/app/libcarplay.so"
#define SHIM_LOG_FILE       "/tmp/carplay_shim.log"
#define SHIM_CONFIG_FILE    "/tmp/carplay_config.bin"
#define SHIM_DELEGATE_FILE  "/tmp/carplay_delegate.bin"
#define SHIM_SCREEN_FILE    "/tmp/carplay_screen.h264"
#define SHIM_AUDIO_FILE     "/tmp/carplay_audio.pcm"
#define SHIM_HTTP_PORT      8891

/* Config dump size - dump more to capture full structure */
#define CONFIG_DUMP_SIZE    512
#define DELEGATE_SIZE       144  /* 18 callbacks * 8 bytes */

/* ============================================================
 * Types matching libcarplay.so
 * ============================================================ */

typedef void (*ScreenPlayerCallback_fn)(void *ctx, void *data, int len, int flags);
typedef void (*AudioPlayerCallback_fn)(void *ctx, void *data, int len, int format);

/*
 * Delegate callback structure - 18 function pointers (144 bytes on 32-bit)
 * Based on RE analysis of SetDelegate usage
 */
typedef struct {
    void (*on_session_started)(void *ctx);              /* 0x00 */
    void (*on_session_stopped)(void *ctx);              /* 0x04 */
    void (*on_device_connected)(void *ctx, void *dev);  /* 0x08 */
    void (*on_device_disconnected)(void *ctx);          /* 0x0C */
    void (*on_screen_data)(void *ctx, void *data, int len, int flags);  /* 0x10 */
    void (*on_audio_data)(void *ctx, void *data, int len, int fmt);     /* 0x14 */
    void (*on_siri_state)(void *ctx, int state);        /* 0x18 */
    void (*on_phone_state)(void *ctx, int state);       /* 0x1C */
    void (*on_bt_request)(void *ctx, void *req);        /* 0x20 */
    void (*on_iap_message)(void *ctx, void *msg, int len);  /* 0x24 */
    void (*on_mode_change)(void *ctx, int mode);        /* 0x28 */
    void (*on_night_mode)(void *ctx, int mode);         /* 0x2C */
    void (*on_media_info)(void *ctx, void *info);       /* 0x30 */
    void (*on_volume_change)(void *ctx, int vol);       /* 0x34 */
    void (*on_video_format)(void *ctx, int w, int h, int fps);  /* 0x38 */
    void (*on_audio_format)(void *ctx, int rate, int ch, int bits); /* 0x3C */
    void (*on_error)(void *ctx, int code, const char *msg); /* 0x40 */
    void (*on_log)(void *ctx, int level, const char *msg);  /* 0x44 */
} CarPlayDelegate_t;

/* ============================================================
 * Global State
 * ============================================================ */

static void *g_real_lib = NULL;
static FILE *g_logfile = NULL;
static FILE *g_screen_file = NULL;
static FILE *g_audio_file = NULL;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Original callbacks saved */
static ScreenPlayerCallback_fn g_orig_screen_cb = NULL;
static void *g_orig_screen_ctx = NULL;
static AudioPlayerCallback_fn g_orig_audio_cb = NULL;
static void *g_orig_audio_ctx = NULL;

/* Delegate interception */
static CarPlayDelegate_t g_shim_delegate;
static CarPlayDelegate_t *g_orig_delegate = NULL;
static void *g_delegate_ctx = NULL;

/* CarPlay context captured from calls */
static void *g_carplay_ctx = NULL;

/* Capture state */
static bool g_capture_screen = false;
static bool g_capture_audio = false;
static uint64_t g_screen_frames = 0;
static uint64_t g_audio_samples = 0;
static uint64_t g_touch_events = 0;
static uint64_t g_hid_events = 0;

/* HTTP server */
static int g_http_socket = -1;
static pthread_t g_http_thread;
static bool g_http_running = false;

/* Real function pointers - ALL 44+ functions */
static void* (*real_CreateCarPlay)(void *config) = NULL;
static int (*real_StartCarPlay)(void *ctx) = NULL;
static int (*real_StopCarPlay)(void *ctx) = NULL;
static int (*real_DestroyCarPlay)(void *ctx) = NULL;
static int (*real_SetDelegate)(void *ctx, void *delegate) = NULL;
static int (*real_SetDeviceId)(void *ctx, const char *id) = NULL;
static int (*real_SetBTId)(void *ctx, const char *id) = NULL;
static int (*real_SendTouch)(void *ctx, void *touch) = NULL;
static int (*real_SendHIDData)(void *ctx, void *hid) = NULL;
static int (*real_SendSiriAction)(void *ctx, int action) = NULL;
static int (*real_SendKnobEvent)(void *ctx, int delta) = NULL;
static int (*real_TakeScreen)(void *ctx) = NULL;
static int (*real_UntakeScreen)(void *ctx) = NULL;
static int (*real_TakeMainAudio)(void *ctx) = NULL;
static int (*real_UntakeMainAudio)(void *ctx) = NULL;
static int (*real_SetNightMode)(void *ctx, int mode) = NULL;
static int (*real_SetScreenPlayer)(void *ctx, ScreenPlayerCallback_fn cb, void *user_ctx) = NULL;
static int (*real_SetAudioPlayer)(void *ctx, AudioPlayerCallback_fn cb, void *user_ctx) = NULL;
static int (*real_SetVideoPlayerOutputFormat)(void *ctx, int fmt) = NULL;
static int (*real_SetAudioVolume)(void *ctx, int vol) = NULL;
static int (*real_SendForceKeyFrame)(void *ctx) = NULL;
static int (*real_DuckAudio)(void *ctx) = NULL;
static int (*real_UnduckAudio)(void *ctx) = NULL;
static int (*real_BorrowScreen)(void *ctx) = NULL;
static int (*real_UnborrowScreen)(void *ctx) = NULL;
static int (*real_BorrowMainAudio)(void *ctx) = NULL;
static int (*real_UnborrowMainAudio)(void *ctx) = NULL;
static int (*real_RequestUI)(void *ctx, int ui) = NULL;
static int (*real_UpdateHUSamplerate)(void *ctx, int rate) = NULL;
static int (*real_SetCPLogPrintFunc)(void *func) = NULL;
static int (*real_SetCarPlayKeyChainPath)(const char *path) = NULL;
static int (*real_SetFilterRcpName)(const char *name) = NULL;
static int (*real_ChangeModes)(void *ctx, int mode) = NULL;
static int (*real_SendChangeModeRawdata)(void *ctx, void *data, int len) = NULL;
static int (*real_ForceSetMusicSamplerate)(void *ctx, int rate) = NULL;
static int (*real_SendiAPMessage)(void *ctx, void *msg, int len) = NULL;
static int (*real_SetInfoFile)(const char *path) = NULL;
static int (*real_SetCPI2CAddr)(int addr) = NULL;
static int (*real_SetControllerEventDelegate)(void *ctx, void *delegate) = NULL;
static int (*real_DisconnectActivedDevice)(void *ctx) = NULL;
static int (*real_SetOemIconBuf)(void *ctx, void *buf, int len) = NULL;

/* Additional functions discovered */
static int (*real_SetAudioFormat)(void *ctx, int rate, int channels, int bits) = NULL;
static int (*real_SetVideoFormat)(void *ctx, int width, int height, int fps) = NULL;
static int (*real_GetCarPlayVersion)(void) = NULL;
static int (*real_SetBluetoothAddress)(void *ctx, const char *addr) = NULL;
static int (*real_SendMediaCommand)(void *ctx, int cmd) = NULL;
static int (*real_SendPhoneCommand)(void *ctx, int cmd) = NULL;

/* ============================================================
 * Logging with Hexdump
 * ============================================================ */

static void shim_log(const char *fmt, ...) {
    if (!g_logfile) {
        g_logfile = fopen(SHIM_LOG_FILE, "a");
        if (!g_logfile) return;
        setbuf(g_logfile, NULL);
    }

    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    fprintf(g_logfile, "[%02d:%02d:%02d] ", tm->tm_hour, tm->tm_min, tm->tm_sec);

    va_list args;
    va_start(args, fmt);
    vfprintf(g_logfile, fmt, args);
    va_end(args);

    fprintf(g_logfile, "\n");
}

/*
 * hexdump - Dump binary data in hex + ASCII format
 * Critical for analyzing config structures and protocol data
 */
static void hexdump(const char *label, const void *data, size_t len) {
    if (!g_logfile || !data || len == 0) return;

    const uint8_t *p = (const uint8_t *)data;
    size_t i, j;

    shim_log("HEXDUMP [%s] %zu bytes @ %p:", label, len, data);

    for (i = 0; i < len; i += 16) {
        char hex[50] = {0};
        char ascii[17] = {0};
        int pos = 0;

        for (j = 0; j < 16 && (i + j) < len; j++) {
            pos += sprintf(hex + pos, "%02x ", p[i + j]);
            ascii[j] = isprint(p[i + j]) ? p[i + j] : '.';
        }
        ascii[j] = '\0';

        /* Pad hex if less than 16 bytes */
        for (; j < 16; j++) {
            pos += sprintf(hex + pos, "   ");
        }

        fprintf(g_logfile, "  %04zx: %s |%s|\n", i, hex, ascii);
    }
}

/*
 * Save binary data to file for offline analysis
 */
static void save_binary(const char *filename, const void *data, size_t len) {
    FILE *f = fopen(filename, "wb");
    if (f) {
        fwrite(data, 1, len, f);
        fclose(f);
        shim_log("Saved %zu bytes to %s", len, filename);
    } else {
        shim_log("ERROR: Failed to save to %s: %s", filename, strerror(errno));
    }
}

/* ============================================================
 * Load Real Library
 * ============================================================ */

static void load_real_library(void) {
    if (g_real_lib) return;

    shim_log("Loading real library: %s", REAL_LIBCARPLAY);
    g_real_lib = dlopen(REAL_LIBCARPLAY, RTLD_NOW | RTLD_LOCAL);
    if (!g_real_lib) {
        shim_log("ERROR: Failed to load real library: %s", dlerror());
        return;
    }

    /* Resolve all symbols */
    #define RESOLVE(name) real_##name = dlsym(g_real_lib, #name); \
        shim_log("  " #name " = %p", real_##name)

    RESOLVE(CreateCarPlay);
    RESOLVE(StartCarPlay);
    RESOLVE(StopCarPlay);
    RESOLVE(DestroyCarPlay);
    RESOLVE(SetDelegate);
    RESOLVE(SetDeviceId);
    RESOLVE(SetBTId);
    RESOLVE(SendTouch);
    RESOLVE(SendHIDData);
    RESOLVE(SendSiriAction);
    RESOLVE(SendKnobEvent);
    RESOLVE(TakeScreen);
    RESOLVE(UntakeScreen);
    RESOLVE(TakeMainAudio);
    RESOLVE(UntakeMainAudio);
    RESOLVE(SetNightMode);
    RESOLVE(SetScreenPlayer);
    RESOLVE(SetAudioPlayer);
    RESOLVE(SetVideoPlayerOutputFormat);
    RESOLVE(SetAudioVolume);
    RESOLVE(SendForceKeyFrame);
    RESOLVE(DuckAudio);
    RESOLVE(UnduckAudio);
    RESOLVE(BorrowScreen);
    RESOLVE(UnborrowScreen);
    RESOLVE(BorrowMainAudio);
    RESOLVE(UnborrowMainAudio);
    RESOLVE(RequestUI);
    RESOLVE(UpdateHUSamplerate);
    RESOLVE(SetCPLogPrintFunc);
    RESOLVE(SetCarPlayKeyChainPath);
    RESOLVE(SetFilterRcpName);
    RESOLVE(ChangeModes);
    RESOLVE(SendChangeModeRawdata);
    RESOLVE(ForceSetMusicSamplerate);
    RESOLVE(SendiAPMessage);
    RESOLVE(SetInfoFile);
    RESOLVE(SetCPI2CAddr);
    RESOLVE(SetControllerEventDelegate);
    RESOLVE(DisconnectActivedDevice);
    RESOLVE(SetOemIconBuf);

    /* Additional functions */
    RESOLVE(SetAudioFormat);
    RESOLVE(SetVideoFormat);
    RESOLVE(GetCarPlayVersion);
    RESOLVE(SetBluetoothAddress);
    RESOLVE(SendMediaCommand);
    RESOLVE(SendPhoneCommand);

    #undef RESOLVE
    shim_log("Real library loaded successfully");
}

/* ============================================================
 * Delegate Callback Wrappers
 * These intercept all delegate callbacks, log them, then forward
 * ============================================================ */

static void shim_on_session_started(void *ctx) {
    shim_log("DELEGATE[0]: on_session_started(ctx=%p)", ctx);
    if (g_orig_delegate && g_orig_delegate->on_session_started)
        g_orig_delegate->on_session_started(ctx);
}

static void shim_on_session_stopped(void *ctx) {
    shim_log("DELEGATE[1]: on_session_stopped(ctx=%p)", ctx);
    if (g_orig_delegate && g_orig_delegate->on_session_stopped)
        g_orig_delegate->on_session_stopped(ctx);
}

static void shim_on_device_connected(void *ctx, void *dev) {
    shim_log("DELEGATE[2]: on_device_connected(ctx=%p, dev=%p)", ctx, dev);
    if (dev) hexdump("device_info", dev, 64);
    if (g_orig_delegate && g_orig_delegate->on_device_connected)
        g_orig_delegate->on_device_connected(ctx, dev);
}

static void shim_on_device_disconnected(void *ctx) {
    shim_log("DELEGATE[3]: on_device_disconnected(ctx=%p)", ctx);
    if (g_orig_delegate && g_orig_delegate->on_device_disconnected)
        g_orig_delegate->on_device_disconnected(ctx);
}

static void shim_on_screen_data(void *ctx, void *data, int len, int flags) {
    /* High frequency - only log periodically */
    static uint64_t count = 0;
    count++;
    if (count % 60 == 0) {
        shim_log("DELEGATE[4]: on_screen_data(ctx=%p, len=%d, flags=0x%x) [#%llu]",
                 ctx, len, flags, (unsigned long long)count);
    }
    if (g_orig_delegate && g_orig_delegate->on_screen_data)
        g_orig_delegate->on_screen_data(ctx, data, len, flags);
}

static void shim_on_audio_data(void *ctx, void *data, int len, int fmt) {
    /* High frequency - only log periodically */
    static uint64_t count = 0;
    count++;
    if (count % 100 == 0) {
        shim_log("DELEGATE[5]: on_audio_data(ctx=%p, len=%d, fmt=%d) [#%llu]",
                 ctx, len, fmt, (unsigned long long)count);
    }
    if (g_orig_delegate && g_orig_delegate->on_audio_data)
        g_orig_delegate->on_audio_data(ctx, data, len, fmt);
}

static void shim_on_siri_state(void *ctx, int state) {
    shim_log("DELEGATE[6]: on_siri_state(ctx=%p, state=%d)", ctx, state);
    if (g_orig_delegate && g_orig_delegate->on_siri_state)
        g_orig_delegate->on_siri_state(ctx, state);
}

static void shim_on_phone_state(void *ctx, int state) {
    shim_log("DELEGATE[7]: on_phone_state(ctx=%p, state=%d)", ctx, state);
    if (g_orig_delegate && g_orig_delegate->on_phone_state)
        g_orig_delegate->on_phone_state(ctx, state);
}

static void shim_on_bt_request(void *ctx, void *req) {
    shim_log("DELEGATE[8]: on_bt_request(ctx=%p, req=%p)", ctx, req);
    if (req) hexdump("bt_request", req, 32);
    if (g_orig_delegate && g_orig_delegate->on_bt_request)
        g_orig_delegate->on_bt_request(ctx, req);
}

static void shim_on_iap_message(void *ctx, void *msg, int len) {
    shim_log("DELEGATE[9]: on_iap_message(ctx=%p, msg=%p, len=%d)", ctx, msg, len);
    if (msg && len > 0) hexdump("iap_message_recv", msg, len > 256 ? 256 : len);
    if (g_orig_delegate && g_orig_delegate->on_iap_message)
        g_orig_delegate->on_iap_message(ctx, msg, len);
}

static void shim_on_mode_change(void *ctx, int mode) {
    shim_log("DELEGATE[10]: on_mode_change(ctx=%p, mode=%d)", ctx, mode);
    if (g_orig_delegate && g_orig_delegate->on_mode_change)
        g_orig_delegate->on_mode_change(ctx, mode);
}

static void shim_on_night_mode(void *ctx, int mode) {
    shim_log("DELEGATE[11]: on_night_mode(ctx=%p, mode=%d)", ctx, mode);
    if (g_orig_delegate && g_orig_delegate->on_night_mode)
        g_orig_delegate->on_night_mode(ctx, mode);
}

static void shim_on_media_info(void *ctx, void *info) {
    shim_log("DELEGATE[12]: on_media_info(ctx=%p, info=%p)", ctx, info);
    if (info) hexdump("media_info", info, 64);
    if (g_orig_delegate && g_orig_delegate->on_media_info)
        g_orig_delegate->on_media_info(ctx, info);
}

static void shim_on_volume_change(void *ctx, int vol) {
    shim_log("DELEGATE[13]: on_volume_change(ctx=%p, vol=%d)", ctx, vol);
    if (g_orig_delegate && g_orig_delegate->on_volume_change)
        g_orig_delegate->on_volume_change(ctx, vol);
}

static void shim_on_video_format(void *ctx, int w, int h, int fps) {
    shim_log("DELEGATE[14]: on_video_format(ctx=%p, w=%d, h=%d, fps=%d)", ctx, w, h, fps);
    if (g_orig_delegate && g_orig_delegate->on_video_format)
        g_orig_delegate->on_video_format(ctx, w, h, fps);
}

static void shim_on_audio_format(void *ctx, int rate, int ch, int bits) {
    shim_log("DELEGATE[15]: on_audio_format(ctx=%p, rate=%d, ch=%d, bits=%d)", ctx, rate, ch, bits);
    if (g_orig_delegate && g_orig_delegate->on_audio_format)
        g_orig_delegate->on_audio_format(ctx, rate, ch, bits);
}

static void shim_on_error(void *ctx, int code, const char *msg) {
    shim_log("DELEGATE[16]: on_error(ctx=%p, code=%d, msg=%s)", ctx, code, msg ? msg : "(null)");
    if (g_orig_delegate && g_orig_delegate->on_error)
        g_orig_delegate->on_error(ctx, code, msg);
}

static void shim_on_log(void *ctx, int level, const char *msg) {
    shim_log("DELEGATE[17]: on_log(ctx=%p, level=%d, msg=%s)", ctx, level, msg ? msg : "(null)");
    if (g_orig_delegate && g_orig_delegate->on_log)
        g_orig_delegate->on_log(ctx, level, msg);
}

static void install_delegate_wrappers(void) {
    g_shim_delegate.on_session_started = shim_on_session_started;
    g_shim_delegate.on_session_stopped = shim_on_session_stopped;
    g_shim_delegate.on_device_connected = shim_on_device_connected;
    g_shim_delegate.on_device_disconnected = shim_on_device_disconnected;
    g_shim_delegate.on_screen_data = shim_on_screen_data;
    g_shim_delegate.on_audio_data = shim_on_audio_data;
    g_shim_delegate.on_siri_state = shim_on_siri_state;
    g_shim_delegate.on_phone_state = shim_on_phone_state;
    g_shim_delegate.on_bt_request = shim_on_bt_request;
    g_shim_delegate.on_iap_message = shim_on_iap_message;
    g_shim_delegate.on_mode_change = shim_on_mode_change;
    g_shim_delegate.on_night_mode = shim_on_night_mode;
    g_shim_delegate.on_media_info = shim_on_media_info;
    g_shim_delegate.on_volume_change = shim_on_volume_change;
    g_shim_delegate.on_video_format = shim_on_video_format;
    g_shim_delegate.on_audio_format = shim_on_audio_format;
    g_shim_delegate.on_error = shim_on_error;
    g_shim_delegate.on_log = shim_on_log;
}

/* ============================================================
 * Callback Wrappers (Screen/Audio players)
 * ============================================================ */

static void shim_screen_callback(void *ctx, void *data, int len, int flags) {
    pthread_mutex_lock(&g_mutex);
    g_screen_frames++;

    if (g_capture_screen && g_screen_file && data && len > 0) {
        fwrite(data, 1, len, g_screen_file);
    }

    if (g_screen_frames % 30 == 0) {
        shim_log("Screen frame #%llu: %d bytes, flags=0x%x",
                 (unsigned long long)g_screen_frames, len, flags);
    }
    pthread_mutex_unlock(&g_mutex);

    if (g_orig_screen_cb) {
        g_orig_screen_cb(g_orig_screen_ctx, data, len, flags);
    }
}

static void shim_audio_callback(void *ctx, void *data, int len, int format) {
    pthread_mutex_lock(&g_mutex);
    g_audio_samples += len / 4;

    if (g_capture_audio && g_audio_file && data && len > 0) {
        fwrite(data, 1, len, g_audio_file);
    }

    if (g_audio_samples % 48000 == 0) {
        shim_log("Audio samples: %llu, format=%d",
                 (unsigned long long)g_audio_samples, format);
    }
    pthread_mutex_unlock(&g_mutex);

    if (g_orig_audio_cb) {
        g_orig_audio_cb(g_orig_audio_ctx, data, len, format);
    }
}

/* ============================================================
 * HTTP Control Server
 * ============================================================ */

static void handle_http_request(int client_fd) {
    char buf[2048];
    int n = read(client_fd, buf, sizeof(buf) - 1);
    if (n <= 0) return;
    buf[n] = '\0';

    char method[16], path[256];
    if (sscanf(buf, "%15s %255s", method, path) != 2) return;

    shim_log("HTTP: %s %s", method, path);

    char response[4096];
    const char *body = "";
    int status = 200;

    if (strcmp(path, "/api/status") == 0) {
        pthread_mutex_lock(&g_mutex);
        snprintf(response, sizeof(response),
            "{\"shim\":\"re-focus\",\"ctx\":\"%p\",\"screen_frames\":%llu,\"audio_samples\":%llu,"
            "\"touch_events\":%llu,\"hid_events\":%llu,"
            "\"capture_screen\":%s,\"capture_audio\":%s,\"delegate\":\"%p\"}",
            g_carplay_ctx,
            (unsigned long long)g_screen_frames,
            (unsigned long long)g_audio_samples,
            (unsigned long long)g_touch_events,
            (unsigned long long)g_hid_events,
            g_capture_screen ? "true" : "false",
            g_capture_audio ? "true" : "false",
            g_orig_delegate);
        pthread_mutex_unlock(&g_mutex);
        body = response;
    }
    else if (strcmp(path, "/api/capture/screen/start") == 0) {
        pthread_mutex_lock(&g_mutex);
        if (!g_screen_file) g_screen_file = fopen(SHIM_SCREEN_FILE, "wb");
        g_capture_screen = true;
        pthread_mutex_unlock(&g_mutex);
        body = "{\"ok\":true,\"capture\":\"screen\",\"action\":\"start\"}";
        shim_log("Screen capture started");
    }
    else if (strcmp(path, "/api/capture/screen/stop") == 0) {
        pthread_mutex_lock(&g_mutex);
        g_capture_screen = false;
        if (g_screen_file) { fclose(g_screen_file); g_screen_file = NULL; }
        pthread_mutex_unlock(&g_mutex);
        body = "{\"ok\":true,\"capture\":\"screen\",\"action\":\"stop\"}";
        shim_log("Screen capture stopped");
    }
    else if (strcmp(path, "/api/capture/audio/start") == 0) {
        pthread_mutex_lock(&g_mutex);
        if (!g_audio_file) g_audio_file = fopen(SHIM_AUDIO_FILE, "wb");
        g_capture_audio = true;
        pthread_mutex_unlock(&g_mutex);
        body = "{\"ok\":true,\"capture\":\"audio\",\"action\":\"start\"}";
        shim_log("Audio capture started");
    }
    else if (strcmp(path, "/api/capture/audio/stop") == 0) {
        pthread_mutex_lock(&g_mutex);
        g_capture_audio = false;
        if (g_audio_file) { fclose(g_audio_file); g_audio_file = NULL; }
        pthread_mutex_unlock(&g_mutex);
        body = "{\"ok\":true,\"capture\":\"audio\",\"action\":\"stop\"}";
        shim_log("Audio capture stopped");
    }
    else if (strncmp(path, "/api/touch", 10) == 0) {
        int x = 0, y = 0, action = 0;
        char *q = strchr(path, '?');
        if (q) sscanf(q, "?x=%d&y=%d&action=%d", &x, &y, &action);
        shim_log("Touch inject: x=%d y=%d action=%d", x, y, action);

        if (g_carplay_ctx && real_SendTouch) {
            uint32_t touch[4] = {action, x, y, 0};
            real_SendTouch(g_carplay_ctx, touch);
            body = "{\"ok\":true,\"action\":\"touch\"}";
        } else {
            body = "{\"ok\":false,\"error\":\"no context\"}";
            status = 500;
        }
    }
    else if (strcmp(path, "/api/siri") == 0) {
        if (g_carplay_ctx && real_SendSiriAction) {
            real_SendSiriAction(g_carplay_ctx, 1);
            body = "{\"ok\":true,\"action\":\"siri\"}";
        } else {
            body = "{\"ok\":false,\"error\":\"no context\"}";
            status = 500;
        }
    }
    else {
        status = 404;
        body = "{\"error\":\"not found\"}";
    }

    char header[256];
    snprintf(header, sizeof(header),
        "HTTP/1.1 %d OK\r\n"
        "Content-Type: application/json\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Content-Length: %zu\r\n\r\n",
        status, strlen(body));

    write(client_fd, header, strlen(header));
    write(client_fd, body, strlen(body));
}

static void* http_thread_func(void *arg) {
    (void)arg;

    g_http_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (g_http_socket < 0) {
        shim_log("Failed to create HTTP socket: %s", strerror(errno));
        return NULL;
    }

    int opt = 1;
    setsockopt(g_http_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(SHIM_HTTP_PORT);

    if (bind(g_http_socket, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        shim_log("Failed to bind HTTP socket: %s", strerror(errno));
        close(g_http_socket);
        g_http_socket = -1;
        return NULL;
    }

    if (listen(g_http_socket, 4) < 0) {
        shim_log("Failed to listen: %s", strerror(errno));
        close(g_http_socket);
        g_http_socket = -1;
        return NULL;
    }

    shim_log("HTTP server listening on port %d", SHIM_HTTP_PORT);
    g_http_running = true;

    while (g_http_running) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(g_http_socket, (struct sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) continue;
        handle_http_request(client_fd);
        close(client_fd);
    }

    return NULL;
}

/* ============================================================
 * Exported CarPlay API Functions (called by lylinkapp)
 * ALL functions log with hexdump where applicable
 * ============================================================ */

void* CreateCarPlay(void *config) {
    load_real_library();
    shim_log("========================================");
    shim_log("CreateCarPlay(config=%p) - CRITICAL CONFIG DUMP", config);

    if (config) {
        /* Dump config structure - this is what we need for cpcp */
        hexdump("CreateCarPlay_config", config, CONFIG_DUMP_SIZE);

        /* Save to binary file for offline analysis */
        save_binary(SHIM_CONFIG_FILE, config, CONFIG_DUMP_SIZE);

        /* Try to interpret known offsets */
        uint32_t *cfg32 = (uint32_t *)config;
        shim_log("Config[0x00] (maybe width?): %u (0x%08x)", cfg32[0], cfg32[0]);
        shim_log("Config[0x04] (maybe height?): %u (0x%08x)", cfg32[1], cfg32[1]);
        shim_log("Config[0x08] (maybe fps?): %u (0x%08x)", cfg32[2], cfg32[2]);
        shim_log("Config[0x0C]: %u (0x%08x)", cfg32[3], cfg32[3]);
        shim_log("Config[0x10]: %u (0x%08x)", cfg32[4], cfg32[4]);
    } else {
        shim_log("WARNING: config is NULL!");
    }

    if (!real_CreateCarPlay) {
        shim_log("ERROR: real_CreateCarPlay is NULL!");
        return NULL;
    }

    void *ctx = real_CreateCarPlay(config);
    g_carplay_ctx = ctx;
    shim_log("CreateCarPlay returned ctx=%p", ctx);
    shim_log("========================================");
    return ctx;
}

int StartCarPlay(void *ctx) {
    load_real_library();
    shim_log("StartCarPlay(ctx=%p)", ctx);
    return real_StartCarPlay ? real_StartCarPlay(ctx) : -1;
}

int StopCarPlay(void *ctx) {
    load_real_library();
    shim_log("StopCarPlay(ctx=%p)", ctx);
    return real_StopCarPlay ? real_StopCarPlay(ctx) : -1;
}

int DestroyCarPlay(void *ctx) {
    load_real_library();
    shim_log("DestroyCarPlay(ctx=%p)", ctx);
    return real_DestroyCarPlay ? real_DestroyCarPlay(ctx) : -1;
}

int SetDelegate(void *ctx, void *delegate) {
    load_real_library();
    shim_log("========================================");
    shim_log("SetDelegate(ctx=%p, delegate=%p) - INTERCEPTING", ctx, delegate);

    if (delegate) {
        /* Dump and save the delegate struct */
        hexdump("delegate_struct", delegate, DELEGATE_SIZE);
        save_binary(SHIM_DELEGATE_FILE, delegate, DELEGATE_SIZE);

        /* Log each callback pointer */
        void **callbacks = (void **)delegate;
        for (int i = 0; i < 18; i++) {
            shim_log("  delegate[%d] = %p", i, callbacks[i]);
        }

        /* Save original and install our wrappers */
        g_orig_delegate = (CarPlayDelegate_t *)delegate;
        g_delegate_ctx = ctx;
        install_delegate_wrappers();

        shim_log("Installing delegate wrappers to intercept callbacks");
        int ret = real_SetDelegate ? real_SetDelegate(ctx, &g_shim_delegate) : -1;
        shim_log("========================================");
        return ret;
    }

    shim_log("========================================");
    return real_SetDelegate ? real_SetDelegate(ctx, delegate) : -1;
}

int SetDeviceId(void *ctx, const char *id) {
    load_real_library();
    shim_log("SetDeviceId(ctx=%p, id=\"%s\")", ctx, id ? id : "(null)");
    if (id) hexdump("device_id", id, strlen(id) + 1);
    return real_SetDeviceId ? real_SetDeviceId(ctx, id) : -1;
}

int SetBTId(void *ctx, const char *id) {
    load_real_library();
    shim_log("SetBTId(ctx=%p, id=\"%s\")", ctx, id ? id : "(null)");
    if (id) hexdump("bt_id", id, strlen(id) + 1);
    return real_SetBTId ? real_SetBTId(ctx, id) : -1;
}

/* ENABLED: Log all touch events with full data */
int SendTouch(void *ctx, void *touch) {
    load_real_library();
    pthread_mutex_lock(&g_mutex);
    g_touch_events++;
    pthread_mutex_unlock(&g_mutex);

    /* Log touch data structure - 16 bytes typical */
    if (touch) {
        uint32_t *t = (uint32_t *)touch;
        shim_log("SendTouch(ctx=%p) action=%u x=%u y=%u finger=%u [#%llu]",
                 ctx, t[0], t[1], t[2], t[3], (unsigned long long)g_touch_events);
        hexdump("touch_data", touch, 16);
    }

    return real_SendTouch ? real_SendTouch(ctx, touch) : -1;
}

/* ENABLED: Log all HID events with full data */
int SendHIDData(void *ctx, void *hid) {
    load_real_library();
    pthread_mutex_lock(&g_mutex);
    g_hid_events++;
    pthread_mutex_unlock(&g_mutex);

    shim_log("SendHIDData(ctx=%p, hid=%p) [#%llu]", ctx, hid, (unsigned long long)g_hid_events);
    if (hid) {
        hexdump("hid_data", hid, 32);
    }

    return real_SendHIDData ? real_SendHIDData(ctx, hid) : -1;
}

int SendSiriAction(void *ctx, int action) {
    load_real_library();
    shim_log("SendSiriAction(ctx=%p, action=%d)", ctx, action);
    return real_SendSiriAction ? real_SendSiriAction(ctx, action) : -1;
}

int SendKnobEvent(void *ctx, int delta) {
    load_real_library();
    shim_log("SendKnobEvent(ctx=%p, delta=%d)", ctx, delta);
    return real_SendKnobEvent ? real_SendKnobEvent(ctx, delta) : -1;
}

int TakeScreen(void *ctx) {
    load_real_library();
    shim_log("TakeScreen(ctx=%p)", ctx);
    return real_TakeScreen ? real_TakeScreen(ctx) : -1;
}

int UntakeScreen(void *ctx) {
    load_real_library();
    shim_log("UntakeScreen(ctx=%p)", ctx);
    return real_UntakeScreen ? real_UntakeScreen(ctx) : -1;
}

int TakeMainAudio(void *ctx) {
    load_real_library();
    shim_log("TakeMainAudio(ctx=%p)", ctx);
    return real_TakeMainAudio ? real_TakeMainAudio(ctx) : -1;
}

int UntakeMainAudio(void *ctx) {
    load_real_library();
    shim_log("UntakeMainAudio(ctx=%p)", ctx);
    return real_UntakeMainAudio ? real_UntakeMainAudio(ctx) : -1;
}

int SetNightMode(void *ctx, int mode) {
    load_real_library();
    shim_log("SetNightMode(ctx=%p, mode=%d)", ctx, mode);
    return real_SetNightMode ? real_SetNightMode(ctx, mode) : -1;
}

int SetScreenPlayer(void *ctx, ScreenPlayerCallback_fn cb, void *user_ctx) {
    load_real_library();
    shim_log("SetScreenPlayer(ctx=%p, cb=%p, user_ctx=%p)", ctx, cb, user_ctx);
    g_orig_screen_cb = cb;
    g_orig_screen_ctx = user_ctx;
    g_carplay_ctx = ctx;

    if (real_SetScreenPlayer) {
        return real_SetScreenPlayer(ctx, shim_screen_callback, NULL);
    }
    return -1;
}

int SetAudioPlayer(void *ctx, AudioPlayerCallback_fn cb, void *user_ctx) {
    load_real_library();
    shim_log("SetAudioPlayer(ctx=%p, cb=%p, user_ctx=%p)", ctx, cb, user_ctx);
    g_orig_audio_cb = cb;
    g_orig_audio_ctx = user_ctx;

    if (real_SetAudioPlayer) {
        return real_SetAudioPlayer(ctx, shim_audio_callback, NULL);
    }
    return -1;
}

int SetVideoPlayerOutputFormat(void *ctx, int fmt) {
    load_real_library();
    shim_log("SetVideoPlayerOutputFormat(ctx=%p, fmt=%d)", ctx, fmt);
    return real_SetVideoPlayerOutputFormat ? real_SetVideoPlayerOutputFormat(ctx, fmt) : -1;
}

int SetAudioVolume(void *ctx, int vol) {
    load_real_library();
    shim_log("SetAudioVolume(ctx=%p, vol=%d)", ctx, vol);
    return real_SetAudioVolume ? real_SetAudioVolume(ctx, vol) : -1;
}

int SendForceKeyFrame(void *ctx) {
    load_real_library();
    shim_log("SendForceKeyFrame(ctx=%p)", ctx);
    return real_SendForceKeyFrame ? real_SendForceKeyFrame(ctx) : -1;
}

int DuckAudio(void *ctx) {
    load_real_library();
    shim_log("DuckAudio(ctx=%p)", ctx);
    return real_DuckAudio ? real_DuckAudio(ctx) : -1;
}

int UnduckAudio(void *ctx) {
    load_real_library();
    shim_log("UnduckAudio(ctx=%p)", ctx);
    return real_UnduckAudio ? real_UnduckAudio(ctx) : -1;
}

int BorrowScreen(void *ctx) {
    load_real_library();
    shim_log("BorrowScreen(ctx=%p)", ctx);
    return real_BorrowScreen ? real_BorrowScreen(ctx) : -1;
}

int UnborrowScreen(void *ctx) {
    load_real_library();
    shim_log("UnborrowScreen(ctx=%p)", ctx);
    return real_UnborrowScreen ? real_UnborrowScreen(ctx) : -1;
}

int BorrowMainAudio(void *ctx) {
    load_real_library();
    shim_log("BorrowMainAudio(ctx=%p)", ctx);
    return real_BorrowMainAudio ? real_BorrowMainAudio(ctx) : -1;
}

int UnborrowMainAudio(void *ctx) {
    load_real_library();
    shim_log("UnborrowMainAudio(ctx=%p)", ctx);
    return real_UnborrowMainAudio ? real_UnborrowMainAudio(ctx) : -1;
}

/* Additional exported functions */

int RequestUI(void *ctx, int ui) {
    load_real_library();
    shim_log("RequestUI(ctx=%p, ui=%d)", ctx, ui);
    return real_RequestUI ? real_RequestUI(ctx, ui) : -1;
}

int UpdateHUSamplerate(void *ctx, int rate) {
    load_real_library();
    shim_log("UpdateHUSamplerate(ctx=%p, rate=%d)", ctx, rate);
    return real_UpdateHUSamplerate ? real_UpdateHUSamplerate(ctx, rate) : -1;
}

int SetCPLogPrintFunc(void *func) {
    load_real_library();
    shim_log("SetCPLogPrintFunc(func=%p)", func);
    return real_SetCPLogPrintFunc ? real_SetCPLogPrintFunc(func) : -1;
}

int SetCarPlayKeyChainPath(const char *path) {
    load_real_library();
    shim_log("SetCarPlayKeyChainPath(path=\"%s\")", path ? path : "(null)");
    return real_SetCarPlayKeyChainPath ? real_SetCarPlayKeyChainPath(path) : -1;
}

int SetFilterRcpName(const char *name) {
    load_real_library();
    shim_log("SetFilterRcpName(name=\"%s\")", name ? name : "(null)");
    return real_SetFilterRcpName ? real_SetFilterRcpName(name) : -1;
}

int ChangeModes(void *ctx, int mode) {
    load_real_library();
    shim_log("ChangeModes(ctx=%p, mode=%d)", ctx, mode);
    return real_ChangeModes ? real_ChangeModes(ctx, mode) : -1;
}

int SendChangeModeRawdata(void *ctx, void *data, int len) {
    load_real_library();
    shim_log("SendChangeModeRawdata(ctx=%p, data=%p, len=%d)", ctx, data, len);
    if (data && len > 0) hexdump("change_mode_data", data, len > 64 ? 64 : len);
    return real_SendChangeModeRawdata ? real_SendChangeModeRawdata(ctx, data, len) : -1;
}

int ForceSetMusicSamplerate(void *ctx, int rate) {
    load_real_library();
    shim_log("ForceSetMusicSamplerate(ctx=%p, rate=%d)", ctx, rate);
    return real_ForceSetMusicSamplerate ? real_ForceSetMusicSamplerate(ctx, rate) : -1;
}

/* ENHANCED: Full iAP message hexdump */
int SendiAPMessage(void *ctx, void *msg, int len) {
    load_real_library();
    shim_log("========================================");
    shim_log("SendiAPMessage(ctx=%p, msg=%p, len=%d)", ctx, msg, len);
    if (msg && len > 0) {
        hexdump("iap_message_send", msg, len > 256 ? 256 : len);
    }
    shim_log("========================================");
    return real_SendiAPMessage ? real_SendiAPMessage(ctx, msg, len) : -1;
}

int SetInfoFile(const char *path) {
    load_real_library();
    shim_log("SetInfoFile(path=\"%s\")", path ? path : "(null)");
    return real_SetInfoFile ? real_SetInfoFile(path) : -1;
}

int SetCPI2CAddr(int addr) {
    load_real_library();
    shim_log("SetCPI2CAddr(addr=%d (0x%x))", addr, addr);
    return real_SetCPI2CAddr ? real_SetCPI2CAddr(addr) : -1;
}

int SetControllerEventDelegate(void *ctx, void *delegate) {
    load_real_library();
    shim_log("SetControllerEventDelegate(ctx=%p, delegate=%p)", ctx, delegate);
    if (delegate) hexdump("controller_delegate", delegate, 64);
    return real_SetControllerEventDelegate ? real_SetControllerEventDelegate(ctx, delegate) : -1;
}

int DisconnectActivedDevice(void *ctx) {
    load_real_library();
    shim_log("DisconnectActivedDevice(ctx=%p)", ctx);
    return real_DisconnectActivedDevice ? real_DisconnectActivedDevice(ctx) : -1;
}

int SetOemIconBuf(void *ctx, void *buf, int len) {
    load_real_library();
    shim_log("SetOemIconBuf(ctx=%p, buf=%p, len=%d)", ctx, buf, len);
    if (buf && len > 0) hexdump("oem_icon", buf, len > 128 ? 128 : len);
    return real_SetOemIconBuf ? real_SetOemIconBuf(ctx, buf, len) : -1;
}

/* Additional functions that may exist */
int SetAudioFormat(void *ctx, int rate, int channels, int bits) {
    load_real_library();
    shim_log("SetAudioFormat(ctx=%p, rate=%d, channels=%d, bits=%d)", ctx, rate, channels, bits);
    return real_SetAudioFormat ? real_SetAudioFormat(ctx, rate, channels, bits) : -1;
}

int SetVideoFormat(void *ctx, int width, int height, int fps) {
    load_real_library();
    shim_log("SetVideoFormat(ctx=%p, width=%d, height=%d, fps=%d)", ctx, width, height, fps);
    return real_SetVideoFormat ? real_SetVideoFormat(ctx, width, height, fps) : -1;
}

int GetCarPlayVersion(void) {
    load_real_library();
    int ver = real_GetCarPlayVersion ? real_GetCarPlayVersion() : -1;
    shim_log("GetCarPlayVersion() = %d", ver);
    return ver;
}

int SetBluetoothAddress(void *ctx, const char *addr) {
    load_real_library();
    shim_log("SetBluetoothAddress(ctx=%p, addr=\"%s\")", ctx, addr ? addr : "(null)");
    return real_SetBluetoothAddress ? real_SetBluetoothAddress(ctx, addr) : -1;
}

int SendMediaCommand(void *ctx, int cmd) {
    load_real_library();
    shim_log("SendMediaCommand(ctx=%p, cmd=%d)", ctx, cmd);
    return real_SendMediaCommand ? real_SendMediaCommand(ctx, cmd) : -1;
}

int SendPhoneCommand(void *ctx, int cmd) {
    load_real_library();
    shim_log("SendPhoneCommand(ctx=%p, cmd=%d)", ctx, cmd);
    return real_SendPhoneCommand ? real_SendPhoneCommand(ctx, cmd) : -1;
}

/* ============================================================
 * Constructor / Destructor
 * ============================================================ */

__attribute__((constructor))
static void shim_init(void) {
    shim_log("========================================");
    shim_log("CarPlay RE-Focused Shim loaded (PID %d)", getpid());
    shim_log("Real library: %s", REAL_LIBCARPLAY);
    shim_log("Config dump: %s", SHIM_CONFIG_FILE);
    shim_log("Delegate dump: %s", SHIM_DELEGATE_FILE);
    shim_log("Features: hexdump, touch/HID logging, delegate intercept");

    /* CRITICAL: Load real library NOW before any API calls */
    load_real_library();

    shim_log("========================================");

    /* Start HTTP server (optional, may not work on dongle) */
    pthread_create(&g_http_thread, NULL, http_thread_func, NULL);
}

__attribute__((destructor))
static void shim_fini(void) {
    shim_log("CarPlay Shim unloading");
    shim_log("Final stats: screen_frames=%llu audio_samples=%llu touch=%llu hid=%llu",
             (unsigned long long)g_screen_frames,
             (unsigned long long)g_audio_samples,
             (unsigned long long)g_touch_events,
             (unsigned long long)g_hid_events);

    g_http_running = false;
    if (g_http_socket >= 0) close(g_http_socket);
    if (g_screen_file) fclose(g_screen_file);
    if (g_audio_file) fclose(g_audio_file);
    if (g_logfile) fclose(g_logfile);
    if (g_real_lib) dlclose(g_real_lib);
}
