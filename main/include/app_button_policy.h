#pragma once

#include "app_model.h"
#include <stdbool.h>
#include <stdint.h>

#define SL_BUTTON_DOUBLE_CLICK_WINDOW_MS 350U

typedef enum {
    SL_BUTTON_NONE,
    SL_BUTTON_TOGGLE_POWER,
    SL_BUTTON_TOGGLE_MODE,
} sl_button_gesture_t;

typedef struct {
    bool pending;
    uint32_t first_release_ms;
} sl_button_policy_t;

void sl_button_policy_init(sl_button_policy_t *policy);
void sl_button_policy_cancel(sl_button_policy_t *policy);
sl_button_gesture_t sl_button_policy_release(sl_button_policy_t *policy, uint32_t now_ms);
sl_button_gesture_t sl_button_policy_expire(sl_button_policy_t *policy, uint32_t now_ms);
bool sl_button_gesture_to_event(sl_button_gesture_t gesture, sl_event_t *event);
