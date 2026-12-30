/* SPDX-License-Identifier: GPL-3.0-only */
/* In a browser, what is seen has an address, after the #: it can be sent to
 * somebody, and the button to go back works. In the other systems this does
 * nothing. */
#include "docs.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <stdlib.h>

EM_JS_DEPS(address, "$stringToNewUTF8,$UTF8ToString")

EM_JS(char *, js_address, (void), {
        if (!Module.docsListens) {
                Module.docsListens = true;
                addEventListener("popstate", () => _vulkui_wake_all(0));
        }
        return stringToNewUTF8(decodeURIComponent(location.hash.slice(1)));
})
EM_JS(void, js_show_address, (const char *address, bool replace), {
        const to = "#" + UTF8ToString(address);

        if (replace)
                history.replaceState(null, "", to);
        else
                history.pushState(null, "", to);
})
EM_JS(void, js_open, (const char *url), {
        window.open(UTF8ToString(url), "_blank", "noopener");
})

void address_read(char *out, size_t size)
{
        char *s = js_address();
        size_t n = 0;

        for (; s && s[n] && n + 1 < size; ++n)
                out[n] = s[n];
        out[n] = '\0';
        free(s);
}

void address_show(const char *address, bool replace)
{
        js_show_address(address, replace);
}

bool address_open(const char *url)
{
        js_open(url);
        return true;
}
#else
void address_read(char *out, size_t size)
{
        (void)size;
        out[0] = '\0';
}

void address_show(const char *address, bool replace)
{
        (void)address;
        (void)replace;
}

bool address_open(const char *url)
{
        (void)url;
        return false;
}
#endif
