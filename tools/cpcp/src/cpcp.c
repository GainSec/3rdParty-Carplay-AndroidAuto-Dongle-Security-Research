/*
 * cpcp - CarPlay Control via libcarplay.so
 * HTTP server on port 8890 for direct CarPlay control
 *
 * For authorized security research and educational purposes
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/stat.h>
#include <errno.h>

#include "libcp_wrapper.h"

/* Embed civetweb */
#define CIVETWEB_API static
#define USE_WEBSOCKET 1
#define NO_SSL 1
#define NO_CGI 1
#include "civetweb.h"
#include "civetweb.c"

#define CPCP_PORT "8890"
#define WWW_ROOT "./www"
#define DEFAULT_BT_MAC "14:85:54:03:1F:B7"
#define DEFAULT_DEVICE_ID "cpcp-device"

static volatile int running = 1;
static libcp_t carplay;
static pthread_mutex_t cp_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Configuration */
static char config_bt_mac[32] = DEFAULT_BT_MAC;
static char config_device_id[64] = DEFAULT_DEVICE_ID;
static char config_lib_path[256] = LIBCARPLAY_PATH;

/* JSON helpers */
static void send_json(struct mg_connection *conn, int status, const char *json)
{
    mg_printf(conn,
              "HTTP/1.1 %d %s\r\n"
              "Content-Type: application/json\r\n"
              "Access-Control-Allow-Origin: *\r\n"
              "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
              "Access-Control-Allow-Headers: Content-Type\r\n"
              "Content-Length: %lu\r\n"
              "\r\n"
              "%s",
              status, status == 200 ? "OK" : "Error",
              (unsigned long)strlen(json), json);
}

static void send_ok(struct mg_connection *conn)
{
    send_json(conn, 200, "{\"status\":\"ok\"}");
}

static void send_error(struct mg_connection *conn, const char *msg)
{
    char buf[256];
    sprintf(buf, "{\"status\":\"error\",\"message\":\"%.200s\"}", msg);
    send_json(conn, 400, buf);
}

/* Simple JSON parsing helpers */
static int json_get_int(const char *json, const char *key, int *val)
{
    char pattern[64];
    const char *p;

    sprintf(pattern, "\"%.50s\":", key);
    p = strstr(json, pattern);
    if (!p) return -1;

    p += strlen(pattern);
    while (*p == ' ') p++;
    *val = atoi(p);
    return 0;
}

static int json_get_string(const char *json, const char *key, char *val, size_t len)
{
    char pattern[64];
    const char *p, *end;
    size_t slen;

    sprintf(pattern, "\"%.48s\":\"", key);
    p = strstr(json, pattern);
    if (!p) return -1;

    p += strlen(pattern);
    end = strchr(p, '"');
    if (!end) return -1;

    slen = end - p;
    if (slen >= len) slen = len - 1;
    memcpy(val, p, slen);
    val[slen] = '\0';
    return 0;
}

/* Ensure CarPlay connection */
static int ensure_connected(void)
{
    if (libcp_is_connected(&carplay)) {
        return 0;
    }
    return libcp_start_session(&carplay, config_device_id, config_bt_mac);
}

/* API: GET /api/status */
static int api_status(struct mg_connection *conn, void *cbdata)
{
    char buf[512];
    int connected;

    (void)cbdata;

    pthread_mutex_lock(&cp_mutex);
    connected = libcp_is_connected(&carplay);
    pthread_mutex_unlock(&cp_mutex);

    sprintf(buf,
            "{"
            "\"connected\":%s,"
            "\"mode\":\"direct\","
            "\"library\":\"%s\","
            "\"device_id\":\"%s\","
            "\"bt_mac\":\"%s\","
            "\"display\":{\"width\":%d,\"height\":%d}"
            "}",
            connected ? "true" : "false",
            config_lib_path,
            config_device_id,
            config_bt_mac,
            CARPLAY_WIDTH, CARPLAY_HEIGHT);

    send_json(conn, 200, buf);
    return 200;
}

/* API: POST /api/touch */
static int api_touch(struct mg_connection *conn, void *cbdata)
{
    char buf[512];
    int x = 0, y = 0;
    char action[16] = "tap";
    int finger = 0;
    int ret;
    libcp_touch_action_t act;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_int(buf, "x", &x);
    json_get_int(buf, "y", &y);
    json_get_string(buf, "action", action, sizeof(action));
    json_get_int(buf, "finger", &finger);

    if (strcmp(action, "down") == 0) {
        act = LIBCP_TOUCH_DOWN;
    } else if (strcmp(action, "up") == 0) {
        act = LIBCP_TOUCH_UP;
    } else if (strcmp(action, "move") == 0) {
        act = LIBCP_TOUCH_MOVE;
    } else {
        /* "tap" = down + up */
        pthread_mutex_lock(&cp_mutex);
        if (ensure_connected() < 0) {
            pthread_mutex_unlock(&cp_mutex);
            send_error(conn, "not connected");
            return 400;
        }
        ret = libcp_send_tap(&carplay, (uint16_t)x, (uint16_t)y);
        pthread_mutex_unlock(&cp_mutex);

        if (ret < 0) {
            send_error(conn, "send failed");
            return 400;
        }
        send_ok(conn);
        return 200;
    }

    pthread_mutex_lock(&cp_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }
    ret = libcp_send_touch(&carplay, (uint16_t)x, (uint16_t)y, act, (uint8_t)finger);
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "send failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/siri */
static int api_siri(struct mg_connection *conn, void *cbdata)
{
    char buf[256];
    char action[16] = "";
    int ret;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_string(buf, "action", action, sizeof(action));

    pthread_mutex_lock(&cp_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "start") == 0) {
        ret = libcp_send_siri(&carplay, true);
    } else if (strcmp(action, "stop") == 0) {
        ret = libcp_send_siri(&carplay, false);
    } else {
        /* Toggle: start then stop after delay */
        ret = libcp_send_siri(&carplay, true);
    }
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "send failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/media */
static int api_media(struct mg_connection *conn, void *cbdata)
{
    char buf[256];
    char action[16] = "";
    int ret = -1;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_string(buf, "action", action, sizeof(action));

    pthread_mutex_lock(&cp_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "play") == 0) {
        ret = libcp_send_media_play(&carplay);
    } else if (strcmp(action, "pause") == 0) {
        ret = libcp_send_media_pause(&carplay);
    } else if (strcmp(action, "next") == 0) {
        ret = libcp_send_media_next(&carplay);
    } else if (strcmp(action, "prev") == 0) {
        ret = libcp_send_media_prev(&carplay);
    } else {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "unknown action");
        return 400;
    }
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "send failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/volume */
static int api_volume(struct mg_connection *conn, void *cbdata)
{
    char buf[256];
    int level = 50;
    int ret;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_int(buf, "level", &level);

    pthread_mutex_lock(&cp_mutex);
    if (!libcp_is_connected(&carplay)) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }
    ret = libcp_set_volume(&carplay, level);
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        /* Function may not be available - still acknowledge */
        printf("[cpcp] Volume set to %d (SetAudioVolume may not be available)\n", level);
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/session */
static int api_session(struct mg_connection *conn, void *cbdata)
{
    char buf[256];
    char action[16] = "";
    int ret = 0;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_string(buf, "action", action, sizeof(action));

    pthread_mutex_lock(&cp_mutex);

    if (strcmp(action, "start") == 0) {
        if (ensure_connected() < 0) {
            pthread_mutex_unlock(&cp_mutex);
            send_error(conn, "connection failed");
            return 400;
        }
        ret = libcp_send_foreground(&carplay);
    } else if (strcmp(action, "stop") == 0) {
        if (libcp_is_connected(&carplay)) {
            libcp_send_background(&carplay);
            libcp_stop_session(&carplay);
        }
    } else if (strcmp(action, "restart") == 0) {
        if (libcp_is_connected(&carplay)) {
            libcp_send_background(&carplay);
            libcp_stop_session(&carplay);
        }
        usleep(500000);
        if (ensure_connected() < 0) {
            pthread_mutex_unlock(&cp_mutex);
            send_error(conn, "reconnection failed");
            return 400;
        }
        ret = libcp_send_foreground(&carplay);
    } else {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "unknown action");
        return 400;
    }

    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "send failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/knob */
static int api_knob(struct mg_connection *conn, void *cbdata)
{
    char buf[256];
    int direction = 0, clicks = 1;
    int ret;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_int(buf, "direction", &direction);
    json_get_int(buf, "clicks", &clicks);

    pthread_mutex_lock(&cp_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }
    ret = libcp_send_knob(&carplay, direction, clicks > 0 ? clicks : 1);
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "send failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/phone */
static int api_phone(struct mg_connection *conn, void *cbdata)
{
    char buf[256];
    char action[16] = "";
    int ret = -1;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_string(buf, "action", action, sizeof(action));

    pthread_mutex_lock(&cp_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "answer") == 0) {
        ret = libcp_send_phone_answer(&carplay);
    } else if (strcmp(action, "hangup") == 0) {
        ret = libcp_send_phone_hangup(&carplay);
    } else {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "unknown action");
        return 400;
    }
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "send failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/nav (home/back) */
static int api_nav(struct mg_connection *conn, void *cbdata)
{
    char buf[256];
    char action[16] = "";
    int ret = -1;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_string(buf, "action", action, sizeof(action));

    pthread_mutex_lock(&cp_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "home") == 0) {
        ret = libcp_send_home(&carplay);
    } else if (strcmp(action, "back") == 0) {
        ret = libcp_send_back(&carplay);
    } else {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "unknown action");
        return 400;
    }
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "send failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/capture/screen - {"action":"start|stop","file":"/tmp/screen.h264"} */
static int api_capture_screen(struct mg_connection *conn, void *cbdata)
{
    char buf[512], action[16] = "", file[256] = "/tmp/cpcp_screen.h264";
    int ret;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_string(buf, "action", action, sizeof(action));
    json_get_string(buf, "file", file, sizeof(file));

    pthread_mutex_lock(&cp_mutex);
    if (!libcp_is_connected(&carplay)) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "start") == 0) {
        ret = libcp_start_screen_capture(&carplay, file);
    } else if (strcmp(action, "stop") == 0) {
        ret = libcp_stop_screen_capture(&carplay);
    } else {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "unknown action (use start or stop)");
        return 400;
    }
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "capture operation failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/capture/audio - {"action":"start|stop","file":"/tmp/audio.pcm"} */
static int api_capture_audio(struct mg_connection *conn, void *cbdata)
{
    char buf[512], action[16] = "", file[256] = "/tmp/cpcp_audio.pcm";
    int ret;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_string(buf, "action", action, sizeof(action));
    json_get_string(buf, "file", file, sizeof(file));

    pthread_mutex_lock(&cp_mutex);
    if (!libcp_is_connected(&carplay)) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "start") == 0) {
        ret = libcp_start_audio_capture(&carplay, file);
    } else if (strcmp(action, "stop") == 0) {
        ret = libcp_stop_audio_capture(&carplay);
    } else {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "unknown action (use start or stop)");
        return 400;
    }
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "capture operation failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: GET /api/capture/status */
static int api_capture_status(struct mg_connection *conn, void *cbdata)
{
    char buf[512];

    (void)cbdata;

    pthread_mutex_lock(&cp_mutex);
    sprintf(buf,
        "{"
        "\"screen\":{\"active\":%s,\"frames\":%llu,\"bytes\":%llu},"
        "\"audio\":{\"active\":%s,\"samples\":%llu,\"bytes\":%llu}"
        "}",
        carplay.capture.screen_capturing ? "true" : "false",
        (unsigned long long)carplay.capture.screen_frames,
        (unsigned long long)carplay.capture.screen_bytes,
        carplay.capture.audio_capturing ? "true" : "false",
        (unsigned long long)carplay.capture.audio_samples,
        (unsigned long long)carplay.capture.audio_bytes);
    pthread_mutex_unlock(&cp_mutex);

    send_json(conn, 200, buf);
    return 200;
}

/* API: POST /api/keyframe - request keyframe */
static int api_keyframe(struct mg_connection *conn, void *cbdata)
{
    int ret;

    (void)cbdata;

    pthread_mutex_lock(&cp_mutex);
    if (!libcp_is_connected(&carplay)) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }
    ret = libcp_request_keyframe(&carplay);
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "keyframe request failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: POST /api/duck - duck audio */
static int api_duck(struct mg_connection *conn, void *cbdata)
{
    char buf[256];
    char action[16] = "";
    int ret;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_string(buf, "action", action, sizeof(action));

    pthread_mutex_lock(&cp_mutex);
    if (!libcp_is_connected(&carplay)) {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "duck") == 0) {
        ret = libcp_duck_audio(&carplay);
    } else if (strcmp(action, "unduck") == 0) {
        ret = libcp_unduck_audio(&carplay);
    } else {
        pthread_mutex_unlock(&cp_mutex);
        send_error(conn, "unknown action (use duck or unduck)");
        return 400;
    }
    pthread_mutex_unlock(&cp_mutex);

    if (ret < 0) {
        send_error(conn, "duck operation failed");
        return 400;
    }
    send_ok(conn);
    return 200;
}

/* API: GET /api/info - detailed library info */
static int api_info(struct mg_connection *conn, void *cbdata)
{
    char buf[2048];

    (void)cbdata;

    pthread_mutex_lock(&cp_mutex);
    sprintf(buf,
            "{"
            "\"version\":\"cpcp 2.0\","
            "\"mode\":\"direct\","
            "\"library_path\":\"%s\","
            "\"library_loaded\":%s,"
            "\"session_active\":%s,"
            "\"device_id\":\"%s\","
            "\"bt_mac\":\"%s\","
            "\"display\":{"
            "\"width\":%d,"
            "\"height\":%d"
            "},"
            "\"capabilities\":{"
            "\"touch\":true,"
            "\"siri\":true,"
            "\"media\":true,"
            "\"phone\":true,"
            "\"knob\":true,"
            "\"navigation\":true,"
            "\"screen_capture\":%s,"
            "\"audio_capture\":%s,"
            "\"volume_control\":%s,"
            "\"keyframe_request\":%s,"
            "\"audio_duck\":%s"
            "},"
            "\"capture\":{"
            "\"screen_active\":%s,"
            "\"screen_frames\":%llu,"
            "\"screen_bytes\":%llu,"
            "\"audio_active\":%s,"
            "\"audio_samples\":%llu,"
            "\"audio_bytes\":%llu"
            "}"
            "}",
            config_lib_path,
            carplay.initialized ? "true" : "false",
            carplay.connected ? "true" : "false",
            config_device_id,
            config_bt_mac,
            CARPLAY_WIDTH, CARPLAY_HEIGHT,
            carplay.SetScreenPlayer ? "true" : "false",
            carplay.SetAudioPlayer ? "true" : "false",
            carplay.SetAudioVolume ? "true" : "false",
            carplay.SendForceKeyFrame ? "true" : "false",
            carplay.DuckAudio ? "true" : "false",
            carplay.capture.screen_capturing ? "true" : "false",
            (unsigned long long)carplay.capture.screen_frames,
            (unsigned long long)carplay.capture.screen_bytes,
            carplay.capture.audio_capturing ? "true" : "false",
            (unsigned long long)carplay.capture.audio_samples,
            (unsigned long long)carplay.capture.audio_bytes);
    pthread_mutex_unlock(&cp_mutex);

    send_json(conn, 200, buf);
    return 200;
}

/* Handle CORS preflight */
static int handle_options(struct mg_connection *conn, void *cbdata)
{
    (void)cbdata;
    mg_printf(conn,
              "HTTP/1.1 204 No Content\r\n"
              "Access-Control-Allow-Origin: *\r\n"
              "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
              "Access-Control-Allow-Headers: Content-Type\r\n"
              "Content-Length: 0\r\n"
              "\r\n");
    return 204;
}

static void sighandler(int sig)
{
    (void)sig;
    running = 0;
}

static void print_usage(const char *prog)
{
    printf("Usage: %s [options]\n", prog);
    printf("  cpcp - CarPlay Control via libcarplay.so (Direct Mode)\n\n");
    printf("Options:\n");
    printf("  -l <path>    Path to libcarplay.so (default: %s)\n", LIBCARPLAY_PATH);
    printf("  -d <id>      Device ID (default: %s)\n", DEFAULT_DEVICE_ID);
    printf("  -b <mac>     Bluetooth MAC address (default: %s)\n", DEFAULT_BT_MAC);
    printf("  -p <port>    HTTP port (default: %s)\n", CPCP_PORT);
    printf("  -w <path>    Web root directory (default: %s)\n", WWW_ROOT);
    printf("  -h           Show this help\n");
    printf("\nNOTE: You must stop lylinkapp before running cpcp!\n");
    printf("      Only one process can own the CarPlay session.\n");
}

int main(int argc, char *argv[])
{
    struct mg_context *ctx;
    char port[16] = CPCP_PORT;
    char www_root[256] = WWW_ROOT;
    const char *options[16];
    int opt_idx = 0;
    int i;

    /* Parse args */
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        }
        if (strcmp(argv[i], "-l") == 0 && i + 1 < argc) {
            strncpy(config_lib_path, argv[++i], sizeof(config_lib_path) - 1);
        }
        if (strcmp(argv[i], "-d") == 0 && i + 1 < argc) {
            strncpy(config_device_id, argv[++i], sizeof(config_device_id) - 1);
        }
        if (strcmp(argv[i], "-b") == 0 && i + 1 < argc) {
            strncpy(config_bt_mac, argv[++i], sizeof(config_bt_mac) - 1);
        }
        if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            strncpy(port, argv[++i], sizeof(port) - 1);
        }
        if (strcmp(argv[i], "-w") == 0 && i + 1 < argc) {
            strncpy(www_root, argv[++i], sizeof(www_root) - 1);
        }
    }

    printf("cpcp - CarPlay Control via libcarplay.so (Direct Mode)\n");
    printf("============================================================\n");

    /* Initialize libcarplay wrapper */
    printf("Loading library: %s\n", config_lib_path);
    if (libcp_init(&carplay, config_lib_path) < 0) {
        fprintf(stderr, "Failed to load libcarplay.so\n");
        fprintf(stderr, "Make sure lylinkapp is stopped and the library exists.\n");
        return 1;
    }
    printf("Library loaded successfully\n");

    /* Set up signal handlers */
    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);
    signal(SIGPIPE, SIG_IGN);

    /* Build options array */
    options[opt_idx++] = "listening_ports";
    options[opt_idx++] = port;
    options[opt_idx++] = "document_root";
    options[opt_idx++] = www_root;
    options[opt_idx++] = "num_threads";
    options[opt_idx++] = "4";
    options[opt_idx++] = NULL;

    /* Start HTTP server */
    mg_init_library(0);
    ctx = mg_start(NULL, 0, options);
    if (!ctx) {
        fprintf(stderr, "Failed to start HTTP server on port %s\n", port);
        libcp_cleanup(&carplay);
        return 1;
    }

    /* Register API handlers */
    mg_set_request_handler(ctx, "/api/status", api_status, NULL);
    mg_set_request_handler(ctx, "/api/touch", api_touch, NULL);
    mg_set_request_handler(ctx, "/api/siri", api_siri, NULL);
    mg_set_request_handler(ctx, "/api/media", api_media, NULL);
    mg_set_request_handler(ctx, "/api/volume", api_volume, NULL);
    mg_set_request_handler(ctx, "/api/session", api_session, NULL);
    mg_set_request_handler(ctx, "/api/knob", api_knob, NULL);
    mg_set_request_handler(ctx, "/api/phone", api_phone, NULL);
    mg_set_request_handler(ctx, "/api/nav", api_nav, NULL);
    mg_set_request_handler(ctx, "/api/info", api_info, NULL);

    /* Capture endpoints */
    mg_set_request_handler(ctx, "/api/capture/screen", api_capture_screen, NULL);
    mg_set_request_handler(ctx, "/api/capture/audio", api_capture_audio, NULL);
    mg_set_request_handler(ctx, "/api/capture/status", api_capture_status, NULL);
    mg_set_request_handler(ctx, "/api/keyframe", api_keyframe, NULL);
    mg_set_request_handler(ctx, "/api/duck", api_duck, NULL);

    /* CORS preflight for all /api/ endpoints */
    mg_set_request_handler(ctx, "/api/**$", handle_options, NULL);

    printf("============================================================\n");
    printf("cpcp started on port %s\n", port);
    printf("Web interface: http://0.0.0.0:%s\n", port);
    printf("Device ID: %s\n", config_device_id);
    printf("BT MAC: %s\n", config_bt_mac);
    printf("============================================================\n");

    /* Try initial session start */
    pthread_mutex_lock(&cp_mutex);
    if (libcp_start_session(&carplay, config_device_id, config_bt_mac) < 0) {
        printf("Warning: Could not start CarPlay session (will retry on requests)\n");
    } else {
        printf("CarPlay session started\n");
    }
    pthread_mutex_unlock(&cp_mutex);

    /* Main loop */
    while (running) {
        sleep(1);
    }

    printf("\nShutting down...\n");
    mg_stop(ctx);
    mg_exit_library();

    pthread_mutex_lock(&cp_mutex);
    libcp_cleanup(&carplay);
    pthread_mutex_unlock(&cp_mutex);

    printf("Goodbye.\n");
    return 0;
}
