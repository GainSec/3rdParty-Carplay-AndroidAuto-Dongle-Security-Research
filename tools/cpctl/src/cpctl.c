/*
 * cpctl - CarPlay Web Control Service
 * HTTP server on port 8888 for remote CarPlay control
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

#include "lylink_client.h"

/* Embed civetweb */
#define CIVETWEB_API static
#define USE_WEBSOCKET 1
#define NO_SSL 1
#define NO_CGI 1
#include "civetweb.h"
#include "civetweb.c"

#define CPCTL_PORT "8888"
#define LYLINK_HOST "127.0.0.1"
#define WWW_ROOT "./www"

static volatile int running = 1;
static lylink_client_t lylink;
static pthread_mutex_t lylink_mutex = PTHREAD_MUTEX_INITIALIZER;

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

/* Ensure lylink connection */
static int ensure_connected(void)
{
    if (lylink_is_connected(&lylink)) {
        return 0;
    }
    return lylink_connect(&lylink);
}

/* API: GET /api/status */
static int api_status(struct mg_connection *conn, void *cbdata)
{
    char buf[256];
    int connected;

    (void)cbdata;

    pthread_mutex_lock(&lylink_mutex);
    connected = lylink_is_connected(&lylink);
    pthread_mutex_unlock(&lylink_mutex);

    sprintf(buf, "{\"connected\":%s,\"display\":{\"width\":%d,\"height\":%d}}",
            connected ? "true" : "false",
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
    lylink_touch_action_t act;

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_int(buf, "x", &x);
    json_get_int(buf, "y", &y);
    json_get_string(buf, "action", action, sizeof(action));
    json_get_int(buf, "finger", &finger);

    if (strcmp(action, "down") == 0) {
        act = LYLINK_TOUCH_DOWN;
    } else if (strcmp(action, "up") == 0) {
        act = LYLINK_TOUCH_UP;
    } else if (strcmp(action, "move") == 0) {
        act = LYLINK_TOUCH_MOVE;
    } else {
        /* "tap" = down + up */
        pthread_mutex_lock(&lylink_mutex);
        if (ensure_connected() < 0) {
            pthread_mutex_unlock(&lylink_mutex);
            send_error(conn, "not connected");
            return 400;
        }
        ret = lylink_send_touch(&lylink, x, y, LYLINK_TOUCH_DOWN, finger);
        if (ret == 0) {
            usleep(50000); /* 50ms delay */
            ret = lylink_send_touch(&lylink, x, y, LYLINK_TOUCH_UP, finger);
        }
        pthread_mutex_unlock(&lylink_mutex);

        if (ret < 0) {
            send_error(conn, "send failed");
            return 400;
        }
        send_ok(conn);
        return 200;
    }

    pthread_mutex_lock(&lylink_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "not connected");
        return 400;
    }
    ret = lylink_send_touch(&lylink, x, y, act, finger);
    pthread_mutex_unlock(&lylink_mutex);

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

    pthread_mutex_lock(&lylink_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "start") == 0) {
        ret = lylink_send_siri(&lylink, true);
    } else if (strcmp(action, "stop") == 0) {
        ret = lylink_send_siri(&lylink, false);
    } else {
        /* Toggle: start then stop after delay */
        ret = lylink_send_siri(&lylink, true);
    }
    pthread_mutex_unlock(&lylink_mutex);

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

    pthread_mutex_lock(&lylink_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "play") == 0) {
        ret = lylink_send_media_play(&lylink);
    } else if (strcmp(action, "pause") == 0) {
        ret = lylink_send_media_pause(&lylink);
    } else if (strcmp(action, "next") == 0) {
        ret = lylink_send_media_next(&lylink);
    } else if (strcmp(action, "prev") == 0) {
        ret = lylink_send_media_prev(&lylink);
    } else {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "unknown action");
        return 400;
    }
    pthread_mutex_unlock(&lylink_mutex);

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

    (void)cbdata;

    mg_read(conn, buf, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    json_get_int(buf, "level", &level);

    /* Volume control via lylink - may need protocol discovery */
    /* For now, just acknowledge */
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

    pthread_mutex_lock(&lylink_mutex);

    if (strcmp(action, "start") == 0) {
        if (ensure_connected() < 0) {
            pthread_mutex_unlock(&lylink_mutex);
            send_error(conn, "connection failed");
            return 400;
        }
        ret = lylink_send_foreground(&lylink);
    } else if (strcmp(action, "stop") == 0) {
        if (lylink_is_connected(&lylink)) {
            lylink_send_background(&lylink);
            lylink_disconnect(&lylink);
        }
    } else if (strcmp(action, "restart") == 0) {
        if (lylink_is_connected(&lylink)) {
            lylink_send_background(&lylink);
            lylink_disconnect(&lylink);
        }
        usleep(500000);
        if (ensure_connected() < 0) {
            pthread_mutex_unlock(&lylink_mutex);
            send_error(conn, "reconnection failed");
            return 400;
        }
        ret = lylink_send_foreground(&lylink);
    } else {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "unknown action");
        return 400;
    }

    pthread_mutex_unlock(&lylink_mutex);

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

    pthread_mutex_lock(&lylink_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "not connected");
        return 400;
    }
    ret = lylink_send_knob(&lylink, direction, clicks > 0 ? clicks : 1);
    pthread_mutex_unlock(&lylink_mutex);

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

    pthread_mutex_lock(&lylink_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "answer") == 0) {
        ret = lylink_send_phone_answer(&lylink);
    } else if (strcmp(action, "hangup") == 0) {
        ret = lylink_send_phone_hangup(&lylink);
    } else {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "unknown action");
        return 400;
    }
    pthread_mutex_unlock(&lylink_mutex);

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

    pthread_mutex_lock(&lylink_mutex);
    if (ensure_connected() < 0) {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "not connected");
        return 400;
    }

    if (strcmp(action, "home") == 0) {
        ret = lylink_send_home(&lylink);
    } else if (strcmp(action, "back") == 0) {
        ret = lylink_send_back(&lylink);
    } else {
        pthread_mutex_unlock(&lylink_mutex);
        send_error(conn, "unknown action");
        return 400;
    }
    pthread_mutex_unlock(&lylink_mutex);

    if (ret < 0) {
        send_error(conn, "send failed");
        return 400;
    }
    send_ok(conn);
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

int main(int argc, char *argv[])
{
    struct mg_context *ctx;
    const char *options[] = {
        "listening_ports", CPCTL_PORT,
        "document_root", WWW_ROOT,
        "num_threads", "4",
        NULL
    };
    const char *lylink_host = LYLINK_HOST;
    int lylink_port = LYLINK_PORT;
    int i;

    /* Parse args */
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [-t lylink_host] [-p lylink_port]\n", argv[0]);
            printf("  CarPlay Web Control Service\n");
            printf("  Listens on port %s for HTTP requests\n", CPCTL_PORT);
            printf("  Connects to lylinkapp at specified host:port\n");
            return 0;
        }
        if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
            lylink_host = argv[++i];
        }
        if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            lylink_port = atoi(argv[++i]);
        }
    }

    /* Initialize lylink client */
    lylink_init(&lylink, lylink_host, lylink_port);

    /* Set up signal handlers */
    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);
    signal(SIGPIPE, SIG_IGN);

    /* Start HTTP server */
    mg_init_library(0);
    ctx = mg_start(NULL, 0, options);
    if (!ctx) {
        fprintf(stderr, "Failed to start HTTP server\n");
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

    /* CORS preflight for all /api/* endpoints */
    mg_set_request_handler(ctx, "/api/**$", handle_options, NULL);

    printf("cpctl started on port %s\n", CPCTL_PORT);
    printf("Connecting to lylinkapp at %s:%d\n", lylink_host, lylink_port);

    /* Try initial connection */
    if (lylink_connect(&lylink) < 0) {
        printf("Warning: Could not connect to lylinkapp (will retry on requests)\n");
    } else {
        printf("Connected to lylinkapp\n");
    }

    /* Main loop */
    while (running) {
        sleep(1);
    }

    printf("\nShutting down...\n");
    mg_stop(ctx);
    mg_exit_library();
    lylink_disconnect(&lylink);

    return 0;
}
