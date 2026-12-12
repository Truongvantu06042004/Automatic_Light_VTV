#include "app_button_policy.h"

#include <stddef.h>

void sl_button_policy_init(sl_button_policy_t *policy)
{
    sl_button_policy_cancel(policy);
}

void sl_button_policy_cancel(sl_button_policy_t *policy)
{
    if (policy == NULL)
        return;
    policy->pending = false;
    policy->first_release_ms = 0;
}

sl_button_gesture_t sl_button_policy_release(sl_button_policy_t *policy, uint32_t now_ms)
{
    if (policy == NULL)
        return SL_BUTTON_NONE;

    (void)now_ms;
    /* GPIO9 is the mode-only button. Its action is immediate, so no delayed
     * single-click Power command can be emitted after the button is released. */
    sl_button_policy_cancel(policy);
    return SL_BUTTON_TOGGLE_MODE;
}

sl_button_gesture_t sl_button_policy_expire(sl_button_policy_t *policy, uint32_t now_ms)
{
    (void)now_ms;
    if (policy != NULL)
        sl_button_policy_cancel(policy);
    return SL_BUTTON_NONE;
}

bool sl_button_gesture_to_event(sl_button_gesture_t gesture, sl_event_t *event)
{
    if (event == NULL)
        return false;

    switch (gesture) {
    case SL_BUTTON_TOGGLE_POWER:
        event->type = SL_TOGGLE_POWER;
        break;
    case SL_BUTTON_TOGGLE_MODE:
        event->type = SL_TOGGLE_MODE;
        break;
    case SL_BUTTON_NONE:
    default:
        return false;
    }
    event->value = 0;
    event->extra = 0;
    event->epoch = 0;
    return true;
}
