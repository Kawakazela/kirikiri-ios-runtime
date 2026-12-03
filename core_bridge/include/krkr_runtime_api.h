#ifndef KRKR_RUNTIME_API_H
#define KRKR_RUNTIME_API_H

/* The only header ios_shell may import. No engine headers. */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum KrkrInputAction {
    KRKR_ACTION_ADVANCE = 1,
    KRKR_ACTION_MENU = 2,
    KRKR_ACTION_FAST_FORWARD_TOGGLE = 3,
    KRKR_ACTION_AUTO_MODE = 4,
    KRKR_ACTION_BACKLOG = 5,
    KRKR_ACTION_CANCEL = 6,
    KRKR_ACTION_UP = 7,
    KRKR_ACTION_DOWN = 8,
    KRKR_ACTION_LEFT = 9,
    KRKR_ACTION_RIGHT = 10
} KrkrInputAction;

typedef void (*KrkrLogCallback)(const char *message, void *userdata);

/* 0 on success, -1 on failure. Log lines are also appended to
 * krkr_console.log beside the profile path. */
int krkr_init_with_profile(const char *profile_json_path);
int krkr_start(void);
int krkr_step_frame(double delta_sec);
int krkr_pause(void);
int krkr_resume(void);
int krkr_stop(void);
int krkr_resize_viewport(int width, int height, float scale);
int krkr_send_action(KrkrInputAction action);
/* Reparent the SDL UIKit view into this UIView and hide SDL's UIWindow.
 * No-op success on platforms without a UIView. Call after krkr_start. */
int krkr_attach_host_view(void *ui_view);
void krkr_set_log_callback(KrkrLogCallback callback, void *userdata);

#ifdef __cplusplus
}
#endif

#endif
