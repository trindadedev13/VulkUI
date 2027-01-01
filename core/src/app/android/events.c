/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "android.h"

/* ---- one finger ---- */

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

static unsigned mods_of(int32_t meta)
{
        return (meta & AMETA_SHIFT_ON ? VULKUI_SHIFT : 0u) |
               (meta & AMETA_CTRL_ON ? VULKUI_CTRL : 0u) |
               (meta & AMETA_ALT_ON ? VULKUI_ALT : 0u);
}

/* ---- two fingers ---- */

typedef struct Fingers {
        float x, y; /* between them */
        float apart;
} Fingers;

static Fingers read_fingers(const AInputEvent *event)
{
        float x0 = AMotionEvent_getX(event, 0),
              y0 = AMotionEvent_getY(event, 0);
        float x1 = AMotionEvent_getX(event, 1),
              y1 = AMotionEvent_getY(event, 1);

        return (Fingers){ (x0 + x1) / 2, (y0 + y1) / 2,
                          fmaxf(hypotf(x1 - x0, y1 - y0), 1) };
}

/* they make things larger, and move them */
static void pinch(VulkUIAndroid *a, const AInputEvent *event)
{
        Fingers f = read_fingers(event);
        VulkUITouch t = { .x = f.x,
                          .y = f.y,
                          .scroll = a->fingers_y - f.y,
                          .scroll_x = a->fingers_x - f.x,
                          .zoom = f.apart / a->fingers_apart };

        a->fingers_x = f.x;
        a->fingers_y = f.y;
        a->fingers_apart = f.apart;
        vulkui_app_touch(&a->app, &t);
}

static void start_pinch(VulkUIAndroid *a, const AInputEvent *event)
{
        Fingers f = read_fingers(event);

        if (a->finger >= 0) /* what the first one was doing */
                vulkui_app_touch(&a->app, &(VulkUITouch){ .cancelled = true });
        a->finger = -1;
        a->fingers_x = f.x;
        a->fingers_y = f.y;
        a->fingers_apart = f.apart;
}

/* ---- a mouse, and all of it ---- */

/* what a mouse does without pressing its button */
static void read_mouse(VulkUIAndroid *a, const AInputEvent *event,
                       VulkUITouch *e)
{
        float step = vulkui_dp_exact(a->app.ui, 60);

        e->hover = true;
        if ((AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK) ==
            AMOTION_EVENT_ACTION_SCROLL) {
                float y = AMotionEvent_getAxisValue(
                        event, AMOTION_EVENT_AXIS_VSCROLL, 0);
                float x = AMotionEvent_getAxisValue(
                        event, AMOTION_EVENT_AXIS_HSCROLL, 0);

                if (e->mods & VULKUI_CTRL) {
                        e->zoom = powf(1.1f, y);
                } else {
                        e->scroll = -y * step;
                        e->scroll_x = x * step;
                }
        }
        vulkui_app_touch(&a->app, e);
}

static void read_touch(VulkUIAndroid *a, const AInputEvent *event)
{
        int32_t action =
                AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
        VulkUITouch e = { .x = AMotionEvent_getX(event, 0),
                          .y = AMotionEvent_getY(event, 0),
                          .mouse = AMotionEvent_getToolType(event, 0) ==
                                   AMOTION_EVENT_TOOL_TYPE_MOUSE,
                          .mods = mods_of(AMotionEvent_getMetaState(event)) };
        VulkUITouch finger;

        switch (action) {
        case AMOTION_EVENT_ACTION_DOWN:
                if (!e.mouse || AMotionEvent_getButtonState(event) !=
                                        AMOTION_EVENT_BUTTON_SECONDARY)
                        break;
                e.right = e.hover = true;
                a->finger = -1;
                vulkui_app_touch(&a->app, &e);
                return;
        case AMOTION_EVENT_ACTION_POINTER_DOWN:
                start_pinch(a, event);
                return;
        case AMOTION_EVENT_ACTION_POINTER_UP: /* no more until all go away */
                a->fingers_apart = 0;
                return;
        case AMOTION_EVENT_ACTION_MOVE:
                if (AMotionEvent_getPointerCount(event) >= 2 &&
                    a->fingers_apart > 0)
                        pinch(a, event);
                break;
        case AMOTION_EVENT_ACTION_HOVER_MOVE:
        case AMOTION_EVENT_ACTION_SCROLL:
                if (e.mouse && a->app.ui)
                        read_mouse(a, event, &e);
                return;
        }
        if (!vulkui_android_touch(a, action, AMotionEvent_getPointerId(event, 0),
                                  e.x, e.y, &finger))
                return;
        finger.mouse = e.mouse;
        finger.mods = e.mods;
        vulkui_app_touch(&a->app, &finger);
}

/* ---- keys ---- */

/* -1: it is not one that programs use */
static int special_key(int32_t code)
{
        switch (code) {
        case AKEYCODE_DEL:
                return VULKUI_KEY_BACKSPACE;
        case AKEYCODE_FORWARD_DEL:
                return VULKUI_KEY_DELETE;
        case AKEYCODE_DPAD_LEFT:
                return VULKUI_KEY_LEFT;
        case AKEYCODE_DPAD_RIGHT:
                return VULKUI_KEY_RIGHT;
        case AKEYCODE_DPAD_UP:
                return VULKUI_KEY_UP;
        case AKEYCODE_DPAD_DOWN:
                return VULKUI_KEY_DOWN;
        case AKEYCODE_MOVE_HOME:
                return VULKUI_KEY_HOME;
        case AKEYCODE_MOVE_END:
                return VULKUI_KEY_END;
        case AKEYCODE_ENTER:
        case AKEYCODE_NUMPAD_ENTER:
        case AKEYCODE_DPAD_CENTER: /* of a remote control, or of a gamepad */
        case AKEYCODE_BUTTON_A:
                return VULKUI_KEY_ENTER;
        case AKEYCODE_TAB:
                return VULKUI_KEY_TAB;
        case AKEYCODE_ESCAPE:
                return VULKUI_KEY_ESCAPE;
        case AKEYCODE_PAGE_UP:
                return VULKUI_KEY_PAGE_UP;
        case AKEYCODE_PAGE_DOWN:
                return VULKUI_KEY_PAGE_DOWN;
        case AKEYCODE_MEDIA_PLAY_PAUSE:
        case AKEYCODE_MEDIA_PLAY:
        case AKEYCODE_MEDIA_PAUSE:
                return VULKUI_KEY_PLAY_PAUSE;
        case AKEYCODE_MEDIA_REWIND:
                return VULKUI_KEY_REWIND;
        case AKEYCODE_MEDIA_FAST_FORWARD:
                return VULKUI_KEY_FAST_FORWARD;
        case AKEYCODE_MEDIA_NEXT:
                return VULKUI_KEY_NEXT;
        case AKEYCODE_MEDIA_PREVIOUS:
                return VULKUI_KEY_PREVIOUS;
        case AKEYCODE_MEDIA_STOP:
                return VULKUI_KEY_STOP;
        case AKEYCODE_CHANNEL_UP:
                return VULKUI_KEY_CHANNEL_UP;
        case AKEYCODE_CHANNEL_DOWN:
                return VULKUI_KEY_CHANNEL_DOWN;
        case AKEYCODE_MENU:
                return VULKUI_KEY_MENU;
        case AKEYCODE_INFO:
                return VULKUI_KEY_INFO;
        case AKEYCODE_GUIDE:
                return VULKUI_KEY_GUIDE;
        }
        if (code >= AKEYCODE_F1 && code <= AKEYCODE_F12)
                return VULKUI_KEY_F1 + code - AKEYCODE_F1;
        return -1;
}

static int letter_key(int32_t code)
{
        static const char signs[][2] = {
                { AKEYCODE_COMMA, ',' },     { AKEYCODE_PERIOD, '.' },
                { AKEYCODE_SPACE, ' ' },     { AKEYCODE_GRAVE, '`' },
                { AKEYCODE_MINUS, '-' },     { AKEYCODE_EQUALS, '=' },
                { AKEYCODE_SLASH, '/' },     { AKEYCODE_LEFT_BRACKET, '[' },
                { AKEYCODE_SEMICOLON, ';' }, { AKEYCODE_RIGHT_BRACKET, ']' },
                { AKEYCODE_BACKSLASH, '\\' }
        };
        size_t i;

        if (code >= AKEYCODE_A && code <= AKEYCODE_Z)
                return 'A' + code - AKEYCODE_A;
        if (code >= AKEYCODE_0 && code <= AKEYCODE_9)
                return '0' + code - AKEYCODE_0;
        if (code >= AKEYCODE_NUMPAD_0 && code <= AKEYCODE_NUMPAD_9)
                return '0' + code - AKEYCODE_NUMPAD_0;
        for (i = 0; i < sizeof signs / sizeof *signs; ++i)
                if (signs[i][0] == code)
                        return signs[i][1];
        return -1;
}

/* Of a real keyboard. What writes something goes to the EditText, and so does
 * everything while it has the whole text: see keyboard.c. */
static bool read_shortcut(VulkUIAndroid *a, const AInputEvent *event)
{
        int32_t code = AKeyEvent_getKeyCode(event);
        unsigned mods = mods_of(AKeyEvent_getMetaState(event));
        int key = special_key(code);

        if (a->app.edited != 0 && !a->app.own_text)
                return false;
        /* without a field, a letter is not written anywhere */
        if (key < 0 && ((mods & (VULKUI_CTRL | VULKUI_ALT)) ||
                        a->app.edited == 0))
                key = letter_key(code);
        if (key < 0)
                return false;
        if (AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN)
                vulkui_app_key(&a->app, key, mods);
        return true;
}

/* returns true if the event was used */
static bool read_key(VulkUIAndroid *a, AInputEvent *event)
{
        int32_t code = AKeyEvent_getKeyCode(event);

        if (code != AKEYCODE_BACK && code != AKEYCODE_BUTTON_B)
                return read_shortcut(a, event);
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
