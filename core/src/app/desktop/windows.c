/* SPDX-License-Identifier: GPL-3.0-only */
/* What GLFW does not do in Windows: the blur.
 *
 * The documented one, DWMWA_SYSTEMBACKDROP_TYPE, is only in Windows 11 and goes
 * away when the window loses the focus, where one that floats spends its life. This
 * is what the taskbar uses, from Windows 10 on. */
#include <math.h>

#include "desktop.h"

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>

#define WCA_ACCENT_POLICY 19

typedef enum AccentState {
        ACCENT_DISABLED = 0,
        ACCENT_ENABLE_BLURBEHIND = 3
} AccentState;

typedef struct AccentPolicy {
        AccentState state;
        DWORD flags, color, animation;
} AccentPolicy;

typedef struct CompositionAttribute {
        DWORD kind;
        void *data;
        SIZE_T size;
} CompositionAttribute;

typedef BOOL(WINAPI *SetComposition)(HWND, const CompositionAttribute *);

static SetComposition find_function(void)
{
        static SetComposition found;
        static bool tried;
        HMODULE user = tried ? NULL : GetModuleHandleW(L"user32.dll");

        tried = true;
        if (user)
                found = (SetComposition)(void (*)(void))GetProcAddress(
                        user, "SetWindowCompositionAttribute");
        return found;
}

/* "Transparency effects" in the settings, that saving battery turns off too */
bool vulkui_desktop_can_blur(void)
{
        DWORD on = 1, size = sizeof on;

        RegGetValueW(
                HKEY_CURRENT_USER,
                L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                L"EnableTransparency", RRF_RT_REG_DWORD, NULL, &on, &size);
        return on != 0 && find_function();
}

/* It is in all of the window, so what is out of the corners is cut away. With a
 * title Windows already does its own. */
static void cut_corners(HWND window, GLFWwindow *w, const VulkUIBlur *b)
{
        int corner = (int)lroundf(2 * b->corner);

        if (glfwGetWindowAttrib(w, GLFW_DECORATED))
                return;
        /* the region is of the window from here on */
        SetWindowRgn(window,
                     b->radius > 0 && corner > 0 ?
                             CreateRoundRectRgn(0, 0, b->width + 1,
                                                b->height + 1, corner, corner) :
                             NULL,
                     TRUE);
}

bool vulkui_desktop_blur(GLFWwindow *w, const VulkUIBlur *b)
{
        HWND window = glfwGetWin32Window(w);
        SetComposition set = find_function();
        AccentPolicy accent = { .state = b->radius > 0 ?
                                                 ACCENT_ENABLE_BLURBEHIND :
                                                 ACCENT_DISABLED };
        bool ok = set && set(window, &(CompositionAttribute){
                                             .kind = WCA_ACCENT_POLICY,
                                             .data = &accent,
                                             .size = sizeof accent });

        cut_corners(window, w,
                    ok ? b : &(VulkUIBlur){ .width = b->width });
        return ok && b->radius > 0;
}
