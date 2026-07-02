/*
 * libcp_wrapper.h - CarPlay Library Wrapper
 * Dynamic loading interface for libcarplay.so
 *
 * For authorized security research and educational purposes
 */

#ifndef LIBCP_WRAPPER_H
#define LIBCP_WRAPPER_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

/* CarPlay display dimensions */
#define CARPLAY_WIDTH  800
#define CARPLAY_HEIGHT 480

/* Default library path on device */
#define LIBCARPLAY_PATH "/tmp/spinor/app/libcarplay.so"

/* Touch actions (matching lylink protocol for API compatibility) */
typedef enum {
    LIBCP_TOUCH_DOWN = 0,
    LIBCP_TOUCH_UP   = 1,
    LIBCP_TOUCH_MOVE = 2,
} libcp_touch_action_t;

/* HID actions */
typedef enum {
    LIBCP_HID_SIRI_START   = 1,
    LIBCP_HID_SIRI_STOP    = 2,
    LIBCP_HID_PHONE_ANSWER = 3,
    LIBCP_HID_PHONE_HANGUP = 4,
    LIBCP_HID_MEDIA_PLAY   = 5,
    LIBCP_HID_MEDIA_PAUSE  = 6,
    LIBCP_HID_MEDIA_NEXT   = 7,
    LIBCP_HID_MEDIA_PREV   = 8,
    LIBCP_HID_KNOB_LEFT    = 9,
    LIBCP_HID_KNOB_RIGHT   = 10,
    LIBCP_HID_KNOB_PRESS   = 11,
    LIBCP_HID_HOME         = 12,
    LIBCP_HID_BACK         = 13,
} libcp_hid_action_t;

/*
 * Delegate structure for CarPlay callbacks
 * Based on RE of libcarplay.so - structure has 18 callback slots
 * NULL callbacks are ignored by the library
 */
typedef struct {
    void (*on_session_started)(void *ctx);
    void (*on_session_stopped)(void *ctx);
    void (*on_video_frame)(void *ctx, void *data, int len);
    void (*on_audio_data)(void *ctx, void *data, int len);
    void (*on_mode_changed)(void *ctx, int mode);
    void (*on_device_connected)(void *ctx);
    void (*on_device_disconnected)(void *ctx);
    void (*on_error)(void *ctx, int code);
    void (*on_phone_call)(void *ctx, int state);
    void (*on_navigation)(void *ctx, void *data);
    void *reserved[8];  /* Remaining 8 callback slots */
} CarPlayDelegate_t;

/*
 * Touch data structure
 * Format from RE - packed structure sent to SendTouch
 */
#pragma pack(push, 1)
typedef struct {
    uint16_t x;           /* X coordinate (0-CARPLAY_WIDTH) */
    uint16_t y;           /* Y coordinate (0-CARPLAY_HEIGHT) */
    uint8_t  action;      /* libcp_touch_action_t */
    uint8_t  finger;      /* Finger ID (0-4 for multitouch) */
    uint16_t pressure;    /* Pressure (0-1000, optional) */
    uint32_t timestamp;   /* Timestamp in ms (optional) */
} libcp_touch_data_t;
#pragma pack(pop)

/* Function pointer types for dlsym */
typedef void* (*CreateCarPlay_fn)(void *config);
typedef int   (*StartCarPlay_fn)(void *ctx);
typedef int   (*StopCarPlay_fn)(void *ctx);
typedef int   (*DestroyCarPlay_fn)(void *ctx);
typedef int   (*SetDelegate_fn)(void *ctx, CarPlayDelegate_t *delegate);
typedef int   (*SetDeviceId_fn)(void *ctx, const char *id);
typedef int   (*SetBTId_fn)(void *ctx, const char *mac);
typedef int   (*SendTouch_fn)(void *ctx, void *touch_data);
typedef int   (*SendHIDData_fn)(void *ctx, void *data, int len);
typedef int   (*SendSiriAction_fn)(void *ctx, int action);
typedef int   (*SendKnobEvent_fn)(void *ctx, int delta);
typedef int   (*TakeScreen_fn)(void *ctx);
typedef int   (*TakeMainAudio_fn)(void *ctx);
typedef int   (*SetNightMode_fn)(void *ctx, int enabled);
typedef int   (*SetVideoConfig_fn)(void *ctx, int width, int height, int fps);
typedef int   (*SendMediaCommand_fn)(void *ctx, int command);
typedef int   (*SendPhoneCommand_fn)(void *ctx, int command);
typedef int   (*SendNavCommand_fn)(void *ctx, int command);

/* Player callback types - signature from RE */
typedef void (*ScreenPlayerCallback_fn)(void *ctx, void *data, int len, int flags);
typedef void (*AudioPlayerCallback_fn)(void *ctx, void *data, int len, int format);

/* New function pointers for capture/injection */
typedef int (*SetScreenPlayer_fn)(void *ctx, ScreenPlayerCallback_fn cb, void *user_ctx);
typedef int (*SetAudioPlayer_fn)(void *ctx, AudioPlayerCallback_fn cb, void *user_ctx);
typedef int (*UntakeScreen_fn)(void *ctx);
typedef int (*UntakeMainAudio_fn)(void *ctx);
typedef int (*BorrowScreen_fn)(void *ctx);
typedef int (*UnborrowScreen_fn)(void *ctx);
typedef int (*BorrowMainAudio_fn)(void *ctx);
typedef int (*UnborrowMainAudio_fn)(void *ctx);
typedef int (*SetVideoPlayerOutputFormat_fn)(void *ctx, int format);
typedef int (*SetAudioVolume_fn)(void *ctx, int volume);
typedef int (*SendForceKeyFrame_fn)(void *ctx);
typedef int (*DuckAudio_fn)(void *ctx);
typedef int (*UnduckAudio_fn)(void *ctx);

/*
 * Capture state - tracks active captures and statistics
 */
typedef struct {
    bool screen_capturing;
    bool audio_capturing;
    FILE *screen_file;
    FILE *audio_file;
    uint64_t screen_frames;
    uint64_t audio_samples;
    uint64_t screen_bytes;
    uint64_t audio_bytes;
} capture_state_t;

/*
 * Wrapper context - holds library handle and function pointers
 */
typedef struct {
    void *lib_handle;       /* dlopen handle */
    void *cp_context;       /* CarPlay context from CreateCarPlay */
    bool connected;         /* Session active flag */
    bool initialized;       /* Library loaded flag */

    /* Device configuration */
    char device_id[64];
    char bt_mac[20];

    /* Function pointers - populated by dlsym */
    CreateCarPlay_fn      CreateCarPlay;
    StartCarPlay_fn       StartCarPlay;
    StopCarPlay_fn        StopCarPlay;
    DestroyCarPlay_fn     DestroyCarPlay;
    SetDelegate_fn        SetDelegate;
    SetDeviceId_fn        SetDeviceId;
    SetBTId_fn            SetBTId;
    SendTouch_fn          SendTouch;
    SendHIDData_fn        SendHIDData;
    SendSiriAction_fn     SendSiriAction;
    SendKnobEvent_fn      SendKnobEvent;
    TakeScreen_fn         TakeScreen;
    TakeMainAudio_fn      TakeMainAudio;
    SetNightMode_fn       SetNightMode;
    SetVideoConfig_fn     SetVideoConfig;
    SendMediaCommand_fn   SendMediaCommand;
    SendPhoneCommand_fn   SendPhoneCommand;
    SendNavCommand_fn     SendNavCommand;

    /* Capture/injection function pointers */
    SetScreenPlayer_fn              SetScreenPlayer;
    SetAudioPlayer_fn               SetAudioPlayer;
    UntakeScreen_fn                 UntakeScreen;
    UntakeMainAudio_fn              UntakeMainAudio;
    BorrowScreen_fn                 BorrowScreen;
    UnborrowScreen_fn               UnborrowScreen;
    BorrowMainAudio_fn              BorrowMainAudio;
    UnborrowMainAudio_fn            UnborrowMainAudio;
    SetVideoPlayerOutputFormat_fn   SetVideoPlayerOutputFormat;
    SetAudioVolume_fn               SetAudioVolume;
    SendForceKeyFrame_fn            SendForceKeyFrame;
    DuckAudio_fn                    DuckAudio;
    UnduckAudio_fn                  UnduckAudio;

    /* Capture state */
    capture_state_t capture;
} libcp_t;

/* Library initialization and cleanup */
int libcp_init(libcp_t *cp, const char *lib_path);
void libcp_cleanup(libcp_t *cp);

/* Session management */
int libcp_start_session(libcp_t *cp, const char *device_id, const char *bt_mac);
int libcp_stop_session(libcp_t *cp);
bool libcp_is_connected(libcp_t *cp);

/* Touch input */
int libcp_send_touch(libcp_t *cp, uint16_t x, uint16_t y,
                     libcp_touch_action_t action, uint8_t finger);
int libcp_send_tap(libcp_t *cp, uint16_t x, uint16_t y);

/* HID controls */
int libcp_send_siri(libcp_t *cp, bool start);
int libcp_send_knob(libcp_t *cp, int direction, int clicks);
int libcp_send_home(libcp_t *cp);
int libcp_send_back(libcp_t *cp);

/* Media controls */
int libcp_send_media_play(libcp_t *cp);
int libcp_send_media_pause(libcp_t *cp);
int libcp_send_media_next(libcp_t *cp);
int libcp_send_media_prev(libcp_t *cp);

/* Phone controls */
int libcp_send_phone_answer(libcp_t *cp);
int libcp_send_phone_hangup(libcp_t *cp);

/* Session control */
int libcp_send_foreground(libcp_t *cp);
int libcp_send_background(libcp_t *cp);

/* Capture API */
int libcp_start_screen_capture(libcp_t *cp, const char *filename);
int libcp_stop_screen_capture(libcp_t *cp);
int libcp_start_audio_capture(libcp_t *cp, const char *filename);
int libcp_stop_audio_capture(libcp_t *cp);

/* Volume control */
int libcp_set_volume(libcp_t *cp, int volume);

/* Force keyframe request */
int libcp_request_keyframe(libcp_t *cp);

/* Audio duck/unduck */
int libcp_duck_audio(libcp_t *cp);
int libcp_unduck_audio(libcp_t *cp);

#endif /* LIBCP_WRAPPER_H */
