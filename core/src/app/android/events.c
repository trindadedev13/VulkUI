/* SPDX-License-Identifier: GPL-3.0-only */
#include "android.h"

bool vulkui_android_touch(VulkUIAndroid *a, int32_t action, int32_t id, float x,
                          float y, VulkUITouch *touch)
{
        VulkUITouch e = { .x = x, .y = y };

        switch (action) {
        case AMOTION_EVENT_ACTION_DOWN:
                a->finger = id;
                e.pressed = e.down = true;
                break;
        case AMOTION_EVENT_ACTION_MOVE:
                if (id != a->finger)
                        return false;
                e.down = true;
                break;
        case AMOTION_EVENT_ACTION_UP:
                e.released = id == a->finger;
                e.cancelled = id != a->finger;
                break;
        case AMOTION_EVENT_ACTION_CANCEL:
                e.cancelled = true;
                break;
        default:
                return false;
        }
        *touch = e;
        return true;
}

static void read_touch(VulkUIAndroid *a, AInputEvent *event)
{
        VulkUITouch e;

        if (vulkui_android_touch(
                    a, AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK,
                    AMotionEvent_getPointerId(event, 0),
                    AMotionEvent_getX(event, 0), AMotionEvent_getY(event, 0),
                    &e))
                vulkui_app_touch(&a->app, &e);
}

/* returns true if the event was used */
static bool read_key(VulkUIAndroid *a, AInputEvent *event)
{
        if (AKeyEvent_getKeyCode(event) != AKEYCODE_BACK)
                return false;
        if (AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN &&
            AKeyEvent_getRepeatCount(event) == 0)
                vulkui_app_event(&a->app, EVENT_BACK);
        return true;
}

void vulkui_android_read_events(VulkUIAndroid *a)
{
        AInputEvent *event;

        while (a->queue && AInputQueue_getEvent(a->queue, &event) >= 0) {
                bool used = false;

                if (AInputQueue_preDispatchEvent(a->queue, event))
                        continue;
                if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION) {
                        read_touch(a, event);
                        used = true;
                } else if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_KEY) {
                        used = read_key(a, event);
                }
                AInputQueue_finishEvent(a->queue, event, used);
        }
}
