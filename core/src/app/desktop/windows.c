/* SPDX-License-Identifier: GPL-3.0-only */
/* What GLFW does not do in Windows: the blur.
 *
 * The documented one, DWMWA_SYSTEMBACKDROP_TYPE, is only in Windows 11 and goes
 * away when the window loses the focus, where one that floats spends its life. This
 * is what the taskbar uses, from Windows 10 on. */
#include "desktop.h"

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>

#include <dwmapi.h>

#define WCA_ACCENT_POLICY 19
/* DWMWA_WINDOW_CORNER_PREFERENCE, that older SDKs do not have */
#define CORNER_PREFERENCE 33
#define CORNER_DEFAULT 0
#define CORNER_ROUND 2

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
        DWORD corners = b->radius > 0 && b->corner > 0 ? CORNER_ROUND :
                                                         CORNER_DEFAULT;

        /* It is in all of the window, and a region does not cut it. Windows 11
         * has corners of its own, of 8 dp; the others fail here. */
        if (!glfwGetWindowAttrib(w, GLFW_DECORATED))
                DwmSetWindowAttribute(window, CORNER_PREFERENCE, &corners,
                                      sizeof corners);
        return ok && b->radius > 0;
}
