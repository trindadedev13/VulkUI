# VulkUI

A small immediate-mode UI library in C, drawn with Vulkan, or with WebGPU in a
browser. The same program runs on Android, Linux, Windows, macOS and the web:
[try it](https://trindadedev13.github.io/VulkUI/gallery/).

**[Documentation](https://trindadedev13.github.io/VulkUI/)**: a guide, every component
with its picture and code, the reference and the icons.

![The gallery example: buttons, a menu of actions, checkboxes, sliders, a carousel, tabs, lists, a clock to choose the time, progress and a snackbar](docs/gallery.png)

- All the components of Material 3 Expressive, with the sizes, colors, shapes and
  animations that they have in Jetpack Compose.
- A theme from any color, the way Material You makes it, or your own.
- Lists that scroll, cards that grow with what is in them, sheets and dialogs.
- The keyboard of the system, with its accents, suggestions and corrections.
- Text with any TrueType font, variable ones too, and 200 icons.
- As many windows as you want; in Android, they float over the other apps.
- No global variables in the interface, no Java, and it only draws when something changes.

## A whole program

```c
#include <stdio.h>

#include <vulkui/app.h>

// Each widget that can be touched has a number.
enum { ID_BUTTON = 1 };

// The library has the main() of each system, and it calls this one.
int vulkui_main(VulkUIApp *app)
{
        auto ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Counter" });
        int clicks = 0;

        // Once for each frame, until the window is closed.
        while (vulkui_next_frame(app)) {
                // x, y, width and gap: places from top to bottom.
                VulkUIColumn page = { 40, 200, 600, 20 };
                auto place = vulkui_next(&page, vulkui_dp(ui, 52));

                char label[32];
                snprintf(label, sizeof label, "Clicked %d times", clicks);

                // Draws the button, and returns true if it was clicked.
                if (vulkui_button(ui, ID_BUTTON, place, label, VULKUI_PRIMARY,
                                  true))
                        ++clicks;
        }
        return 0;
}
```

The program owns the loop, so what it has to remember can be in local variables.
`vulkui_next_frame()` shows what was described and waits for something to happen: a
touch, a key, an animation. Inside the loop, the whole interface is described again. A
widget function draws the widget, looks at the touch and returns what happened.

[`examples/gallery`](examples/gallery) uses everything.

## Components

They are in [`vulkui/material.h`](include/vulkui/material.h). The last parameter is a
struct with what is optional, and may be null:

```c
// Only what is different from the usual one is written.
if (m3_button(ui, ID_SAVE, r, "Save",
              &(M3Button){ .style = M3_TONAL, .icon = VULKUI_ICON_SAVE }))
        save();

// Nothing is different. It changes only_wifi when it is tapped.
m3_checkbox(ui, ID_WIFI, r, &only_wifi, nullptr);
```

| | |
| --- | --- |
| Buttons | filled, tonal, elevated, outlined and text, in five sizes; icon buttons, groups, split and segmented buttons |
| Floating | action buttons, extended ones, their menu, toolbars |
| Selection | checkboxes, radio buttons, switches, chips, sliders (with steps, centered, vertical, for a range) |
| Text | filled and outlined fields, with icons, prefix, counter, password, many lines; a select, a search bar |
| Date and time | calendar, range of dates, clock, typing either of them |
| Containers | cards, lists, carousels, pages that a finger changes, dialogs, sheets, menus, tooltips, snackbars |
| Navigation | app bars that shrink or hide with the list, bottom bars, navigation bar, rail and drawer, tabs |
| Progress | lines and circles, wavy or not, the loading shape, pull to refresh |
| Others | badges, dividers, swipe to dismiss, the 35 shapes and how one becomes another |

The simple ones in `vulkui/vulkui.h` (`vulkui_button()`, `vulkui_switch()`...) are the
same components with fewer choices.

## Adding it to a project

Copy the folder and, in CMake:

```cmake
add_subdirectory(vulkui)

if(ANDROID)
  add_library(my_app SHARED main.c)
else()
  add_executable(my_app WIN32 main.c)
endif()
target_link_libraries(my_app PRIVATE vulkui::app)

# only for a program written as the examples of this guide
set_target_properties(my_app PROPERTIES C_STANDARD 23)
```

It needs CMake 3.22 and a C11 compiler. The headers also work in C++.

The examples of the documentation are in C23, that is shorter: `auto` takes the type from
the value, and `nullptr` is `NULL`. They need GCC 13, Clang 18 or newer. In a compiler
without `auto`, write the type that the function returns, and everything else is the same.

It can also be used already built. The VulkUI workflow on GitHub makes packages for
Windows (x64, Visual Studio), Linux (x86-64), macOS 11 or newer (Apple silicon) and
Android (all four ABIs), and
`cmake --install build --prefix DIR` makes one for your system. Then:

```cmake
find_package(vulkui REQUIRED) # with -DCMAKE_PREFIX_PATH=/path/to/package
target_link_libraries(my_app PRIVATE vulkui::app)
```

For Android, use `-Dvulkui_DIR=/path/to/package/lib/${ANDROID_ABI}/cmake/vulkui`
instead. The packages for Windows and macOS bring GLFW with them, and the one for
Windows is a Release build.

| System | What it needs |
| --- | --- |
| Android 8 (API 26) or newer | the NDK and a `NativeActivity` in the manifest; see the example |
| Linux, with X11 or Wayland | GLFW 3.3 |
| Windows | GLFW 3.3 |
| macOS | GLFW 3.3 and MoltenVK, from the Vulkan SDK or Homebrew |
| A browser with WebGPU | Emscripten 7; see [In a browser](#in-a-browser) |

If CMake does not find GLFW or the Vulkan headers, it downloads them. `libvulkan` is
loaded when the program runs.

## More windows

A program can open as many as it wants. On Linux, Windows and macOS they are windows as
any other; in Android they float over the other apps, as the ones of a floating
`Service`, next to the one on the whole screen:

```c
// The loop of the other window. data is the .data of VulkUIWindow.
static int bubble(VulkUIApp *app, void *data)
{
        auto ui = vulkui_open(app, nullptr);

        while (vulkui_next_frame(app)) {
                auto f = vulkui_current_frame(ui);
                VulkUIRect all = { 0, 0, f->width, f->height };

                // Dragging any part of it moves the window...
                vulkui_window_handle(app, all);

                // ... and a tap still is for the button.
                if (m3_fab(ui, 1, all, VULKUI_ICON_ADD, &(M3Fab){ .margin = 8 }))
                        vulkui_show_main(app);
        }
        return 0;
}

// In vulkui_main(). The size is in dp. If it is already open, does nothing.
vulkui_window_open(app, ID_BUBBLE, &(VulkUIWindow){ .run = bubble,
                   .width = 72, .height = 72,
                   .transparent = true, .frameless = true, .on_top = true });
```

<img src="docs/floating.png" width="300" alt="The bubble of one program over the gallery, which is another one">

Each one has its own loop, in its own thread, and stays when the main one is closed.
Without `.frameless` it has the title and the borders of the system. X11 does not make
them transparent, and Wayland does not let a program move its own windows.

In Android it needs no Java, no service and no other activity, only a permission in the
manifest, which the user also has to allow (`vulkui_window_ask()`):

```xml
<uses-permission android:name="android.permission.SYSTEM_ALERT_WINDOW" />
```

[`examples/floating`](examples/floating) has one that opens into a panel, with a text
field, and shares a counter with the screen.

## The API

The headers are the documentation:

| Header | What it is for |
| --- | --- |
| [`vulkui/vulkui.h`](include/vulkui/vulkui.h) | layout, text, drawing, themes, animations and simple widgets |
| [`vulkui/material.h`](include/vulkui/material.h) | the components of Material 3 |
| [`vulkui/icons.h`](include/vulkui/icons.h) | the names of the icons |
| [`vulkui/app.h`](include/vulkui/app.h) | the window and the loop, in every system |
| [`vulkui/vulkan.h`](include/vulkui/vulkan.h) | for who already has a Vulkan surface and a loop; link only `vulkui::vulkui` |
| [`vulkui/webgpu.h`](include/vulkui/webgpu.h) | the same with a WebGPU surface, when built with Emscripten |

Types are called `VulkUISomething`, functions `vulkui_something()` and constants
`VULKUI_SOMETHING`. The ones of `material.h` start with `M3` and `m3_`.

### Ids

Each widget that can be touched has a number, chosen by the program and different from
the others on the screen. Lists add the index to a base:

```c
// ID_DELETE has to be far from the next id, for all the items to fit.
if (vulkui_button(ui, ID_DELETE + i, r, "Delete", VULKUI_DANGER, true))
```

### Layout

Widgets take a rectangle in pixels. A `VulkUIColumn` hands them out from top to bottom,
and `vulkui_split()` puts things side by side:

```c
// A list that scrolls, with a card in it, with a line in the card.
auto list = vulkui_scroll_begin(ui, ID_LIST, area, vulkui_dp(ui, 12));
auto card = vulkui_card_begin(ui, ID_CARD, &list, vulkui_dp(ui, 10));
auto row = vulkui_next(&card, vulkui_dp(ui, VULKUI_BUTTON_HEIGHT));

// Two buttons in that line: parts 0 and 1, of 2.
vulkui_button(ui, ID_NO, vulkui_split(row, 0, 2, gap), "No", VULKUI_NORMAL, true);
vulkui_button(ui, ID_YES, vulkui_split(row, 1, 2, gap), "Yes", VULKUI_PRIMARY, true);

// What was begun last ends first.
vulkui_card_end(ui, ID_CARD, &list, &card);
vulkui_scroll_end(ui, ID_LIST, &list);
```

Sizes come from `vulkui_dp()`, in whole pixels, as Compose rounds the ones of a layout:
edges are sharp, and everything is in the same pixels as there. For what is only drawn,
as the thickness of a stroke or the radius of a corner, `vulkui_dp_exact()` keeps the
fraction.

### Typing

```c
// Outside of the loop: the field changes it, and it has to stay.
char name[64] = "";

// Inside of the loop.
vulkui_text_field(ui, ID_NAME, r, name, sizeof name,
                  &(VulkUITextField){ .label = "Name" });
```

A tap opens the keyboard of the system, and `vulkui_focus()` does it without a tap. On a
phone the keyboard covers part of the window: end the page at
`vulkui_current_frame(ui)->inset_keyboard` from the bottom, and lists scroll by
themselves to show the field. Sheets and dialogs already move out of its way.

### Dialogs

Draw them last. What is behind stops reacting while they are there. They open and close
with an animation, and the program only has to stop drawing them:

```c
if (asking) {
        VulkUIRect r; // where to draw what goes in it

        if (!vulkui_modal_begin(ui, ID_DIALOG, VULKUI_DIALOG, max_width, height, &r)) {
                asking = false; // a tap outside, or the back button
        } else {
                ...
                vulkui_modal_end(ui);
        }
}
```

To close something else with the back button, ask `vulkui_back_pressed(ui)`. If nobody
does, the system takes care of it.

### Theme

```c
// Light or dark, the color as 0xRRGGBB, and the style.
auto theme = vulkui_theme_from_color(dark, 0x7C5CFF, VULKUI_TONAL_SPOT);

// The theme is copied, and used from now on.
vulkui_set_theme(ui, &theme);
```

A theme is a plain struct with the color roles of Material 3, like `primary`,
`on_primary` and `surface_container`: change what you want, or fill all of them.
`VulkUIVariant` has the styles of Material You.

### Fonts

The weights 500 and 700 come from the font if it is a variable one, as the Roboto of
Android 12 and later, or from the files in `VulkUIConfig`. `vulkui/app.h` looks for a
font of the system, and for those weights next to it. For the same text as Compose the
font has to be Roboto.

### Animations

`vulkui_spring()` gives a value that goes to its target by itself:

```c
// 24, and little by little 32 after liked changes. 0 is the first value of ID_HEART.
auto size = vulkui_spring(ui, ID_HEART, 0, liked ? 32 : 24, VULKUI_SPRING_FAST);
```

They are off if the user removed the animations in the settings of Android.

### New widgets

The ones in the library only use the shapes, the springs, `vulkui_clicked()`,
`vulkui_dragged()` and `vulkui_is_held()`, which are all public:

```c
bool dot(VulkUI *ui, VulkUIID id, VulkUIRect r)
{
        // Larger while a finger is on it.
        auto grow = vulkui_spring(ui, id, 0, vulkui_is_held(ui, id) ? 1.2f : 1,
                                  VULKUI_SPRING_FAST);

        // In the middle of its rectangle, with a color of the theme.
        vulkui_draw_circle(ui, r.x + r.w / 2, r.y + r.h / 2, r.h / 2 * grow,
                           vulkui_theme(ui)->primary);

        // Looks at the touch, and says if this was tapped.
        return vulkui_clicked(ui, id, r);
}
```

## In a browser

With [Emscripten](https://emscripten.org) 7 the program becomes a page. Nothing in it
changes, not even the loop:

```bash
emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release -DVULKUI_EXAMPLES=ON
cmake --build build-web
python3 -m http.server -d build-web/examples/gallery
```

And <http://localhost:8000/gallery.html> has it. A browser only gives WebGPU to
`https://` and to `localhost`. For your own program, in CMake:

```cmake
if(EMSCRIPTEN)
  set_target_properties(program PROPERTIES SUFFIX .html)
endif()
```

That page is only a canvas. To put it in one of yours, make the `.js` instead of the
`.html`, and give it a canvas and what to do if there is no WebGPU:

```html
<canvas id="canvas" style="width: 400px; height: 600px"></canvas>
<script>
  var Module = { onVulkUIFail: (why) => alert(why) };
</script>
<script src="program.js"></script>
```

- The other windows float over the page, or go in `<canvas data-vulkui-window="ID">`.
- `data-vulkui-scroll="page"` in a canvas leaves the wheel, and the fingers that go up or
  down, to the page.
- A page can not read the fonts of the system: Roboto goes inside of the `.wasm`, and is
  1 MB of it. `-DVULKUI_WEB_FONTS=/folder` uses the ones of a folder.

## Limits

- Any character that is in the font is drawn, but one by one: no right-to-left text,
  ligatures or color emoji. The ones that it lacks become `?`.
- One finger. No selection of text yet.
- No screen reader support.
- On computers the theme starts light: GLFW does not tell which one the system uses.
- In Android the windows that float end with the process: it is kept while one is visible,
  but not by "force stop" nor by some manufacturers.
- In a browser, without WebGPU it only says so: there is no version for WebGL. All the
  windows share a thread, so a slow one stops the others.
- No iOS.
- Version 0.3: the API may still change.

## Building the example

On a computer:

```bash
cmake -B build -DVULKUI_EXAMPLES=ON
cmake --build build
```

For Android (this one or `examples/floating`), with [vapk](https://github.com/trindadedev13/vapk) (`project.yml` says how to
make a key):

```bash
cd examples/gallery
export ANDROID_HOME=/path/to/sdk ANDROID_NDK_HOME=/path/to/ndk
vapk run .
```

## Tests

They do not need a screen, but they do need a Vulkan driver with
`VK_EXT_headless_surface` (lavapipe, or MoltenVK on macOS), the validation layers and a font:

```bash
cmake -B build -DVULKUI_TESTS=ON -DVULKUI_TEST_FONT=/path/to/Roboto-Regular.ttf
cmake --build build && ctest --test-dir build --output-on-failure
```

On macOS, with the layers of Homebrew, put `DYLD_FALLBACK_LIBRARY_PATH=$(brew --prefix)/lib`
before `ctest`: without it Vulkan does not find them.

To test your own program in the same way, link `vulkui_headless` and look for what is on
the screen with `vulkui_find_text()`.

## Code

| Where | What it has |
| --- | --- |
| `src/context.c` | life cycle, frames and theme |
| `src/draw.c`, `path.c`, `shapes.c`, `layer.c` | rectangles, lines, the shapes of Material and what goes over the rest |
| `src/font.c`, `text.c`, `image.c` | glyphs, text and images |
| `src/color.c`, `hct.c`, `theme.c` | colors and themes |
| `src/input.c`, `layout.c`, `pager.c`, `modal.c`, `edit.c` | touch, scrolling, cards, sheets, dialogs and typing |
| `src/m3/` | the components of Material 3 |
| `src/widgets.c`, `color_picker.c` | the simple widgets |
| `src/spring.c` | animations |
| `src/gpu_*.c` | the Vulkan renderer |
| `src/webgpu.c` | the WebGPU renderer, that takes its place in a browser |
| `src/app/app.c` | the loop, the same for all systems |
| `src/app/android/`, `src/app/desktop/`, `src/app/web/` | what is different in each one; on computers, the main thread is for GLFW and each window has its own; in a browser each window is a fiber |
| `docs/` | the site: `build.py` makes it from this file, the headers and `examples.h`, which also draws the pictures and runs in the page |
| `shaders/` | the same shader in GLSL and WGSL; run `build.sh` after changing one (uses `glslangValidator`) |
| `icons/` | `build.py` makes the font of icons from the names in `names.txt` |

To make the site, with what the tests need and Python, and see it in `build/docs/site`:

```bash
cmake -B build -DVULKUI_DOCS=ON -DVULKUI_DOCS_FONTS=/folder/with/Roboto-Regular.ttf
cmake --build build --target docs
```

`docs/CMakeLists.txt` says how to have the examples running in it.

The only class that is not from Android, 768 bytes that hear the touches of a window that
floats, is written by `src/app/android/listener.py`, without Java.

To add a system, write the functions at the end of `src/app/app_internal.h`.

## License

[GPLv3](LICENSE): a program that uses VulkUI has to be under it too when it is
distributed.

- `third_party/stb_truetype.h` is by Sean Barrett (public domain or MIT).
- Under the [Apache License 2.0](LICENSE-APACHE): the icons are some of Google's
  Material Symbols; `src/hct.c` is a port of material-color-utilities and `src/shapes.c`
  of graphics-shapes and the shapes of Compose Material 3; the components follow the
  measures and animations of Compose Material 3.
