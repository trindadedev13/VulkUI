# VulkUI

A small immediate-mode UI library in C, drawn with Vulkan. The same program runs on
Android, Linux, Windows and macOS.

![The gallery example: buttons, a menu of actions, checkboxes, sliders, a carousel, tabs, lists, a clock to choose the time, progress and a snackbar](docs/gallery.png)

- All the components of Material 3 Expressive, with the sizes, colors, shapes and
  animations that they have in Jetpack Compose.
- A theme from any color, the way Material You makes it, or your own.
- Lists that scroll, cards that grow with what is in them, sheets and dialogs.
- The keyboard of the system, with its accents, suggestions and corrections.
- Text with any TrueType font, variable ones too, and 245 icons.
- What an editor of code needs: text in a grid that can be zoomed, keys and shortcuts,
  the clipboard, popups and scrollbars.
- No global variables, no Java, and it only draws when something changes.

## A whole program

```c
#include <stdio.h>

#include <vulkui/app.h>

enum { ID_BUTTON = 1 };

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Counter" });
        int clicks = 0;

        while (vulkui_next_frame(app)) {
                VulkUIColumn page = { 40, 200, 600, 20 };
                char label[32];

                snprintf(label, sizeof label, "Clicked %d times", clicks);
                if (vulkui_button(ui, ID_BUTTON,
                                  vulkui_next(&page, vulkui_dp(ui, 52)), label,
                                  VULKUI_PRIMARY, true))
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
struct with what is optional, and may be `NULL`:

```c
if (m3_button(ui, ID_SAVE, r, "Save",
              &(M3Button){ .style = M3_TONAL, .icon = VULKUI_ICON_SAVE }))
        save();
m3_checkbox(ui, ID_WIFI, r, &only_wifi, NULL);
```

| | |
| --- | --- |
| Buttons | filled, tonal, elevated, outlined and text, in five sizes; icon buttons, groups, split and segmented buttons |
| Floating | action buttons, extended ones, their menu, toolbars |
| Selection | checkboxes, radio buttons, switches, chips, sliders (with steps, centered, vertical, for a range) |
| Text | filled and outlined fields, with icons, prefix, counter, password, many lines; a select, a search bar |
| Date and time | calendar, range of dates, clock, typing either of them |
| Containers | cards, lists, carousels, dialogs, sheets, menus, tooltips, snackbars |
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
```

It needs CMake 3.22 and a C11 compiler. The headers also work in C++.

It can also be used already built. The VulkUI workflow on GitHub makes packages for
Windows (x64, Visual Studio), Linux (x86-64) and Android (all four ABIs), and
`cmake --install build --prefix DIR` makes one for your system. Then:

```cmake
find_package(vulkui REQUIRED) # with -DCMAKE_PREFIX_PATH=/path/to/package
target_link_libraries(my_app PRIVATE vulkui::app)
```

For Android, use `-Dvulkui_DIR=/path/to/package/lib/${ANDROID_ABI}/cmake/vulkui`
instead. The Windows package brings GLFW with it, and is a Release build.

| System | What it needs |
| --- | --- |
| Android 8 (API 26) or newer | the NDK and a `NativeActivity` in the manifest; see the example |
| Linux, with X11 or Wayland | GLFW 3.3 |
| Windows | GLFW 3.3 |
| macOS | GLFW 3.3 and MoltenVK, from the Vulkan SDK or Homebrew |

If CMake does not find GLFW or the Vulkan headers, it downloads them. `libvulkan` is
loaded when the program runs.

## The API

The headers are the documentation:

| Header | What it is for |
| --- | --- |
| [`vulkui/vulkui.h`](include/vulkui/vulkui.h) | layout, text, drawing, themes, animations and simple widgets |
| [`vulkui/material.h`](include/vulkui/material.h) | the components of Material 3 |
| [`vulkui/icons.h`](include/vulkui/icons.h) | the names of the icons |
| [`vulkui/app.h`](include/vulkui/app.h) | the window and the loop, in every system |
| [`vulkui/vulkan.h`](include/vulkui/vulkan.h) | for who already has a Vulkan surface and a loop; link only `vulkui::vulkui` |

Types are called `VulkUISomething`, functions `vulkui_something()` and constants
`VULKUI_SOMETHING`. The ones of `material.h` start with `M3` and `m3_`.

### Ids

Each widget that can be touched has a number, chosen by the program and different from
the others on the screen. Lists add the index to a base:

```c
if (vulkui_button(ui, ID_DELETE + i, r, "Delete", VULKUI_DANGER, true))
```

### Layout

Widgets take a rectangle in pixels. A `VulkUIColumn` hands them out from top to bottom,
and `vulkui_split()` puts things side by side:

```c
VulkUIColumn list = vulkui_scroll_begin(ui, ID_LIST, area, vulkui_dp(ui, 12));
VulkUIColumn card = vulkui_card_begin(ui, ID_CARD, &list, vulkui_dp(ui, 10));
VulkUIRect row = vulkui_next(&card, vulkui_dp(ui, VULKUI_BUTTON_HEIGHT));

vulkui_button(ui, ID_NO, vulkui_split(row, 0, 2, gap), "No", VULKUI_NORMAL, true);
vulkui_button(ui, ID_YES, vulkui_split(row, 1, 2, gap), "Yes", VULKUI_PRIMARY, true);
vulkui_card_end(ui, ID_CARD, &list, &card);
vulkui_scroll_end(ui, ID_LIST, &list);
```

Sizes come from `vulkui_dp()`, in whole pixels, as Compose rounds the ones of a layout:
edges are sharp, and everything is in the same pixels as there. For what is only drawn,
as the thickness of a stroke or the radius of a corner, `vulkui_dp_exact()` keeps the
fraction.

### Typing

```c
char name[64] = "";

vulkui_text_field(ui, ID_NAME, r, name, sizeof name,
                  &(VulkUITextField){ .label = "Name" });
```

A tap opens the keyboard of the system, and `vulkui_focus()` does it without a tap. On a
phone the keyboard covers part of the window: end the page at
`vulkui_current_frame(ui)->inset_keyboard` from the bottom, and lists scroll by
themselves to show the field. Sheets and dialogs already move out of its way.

### Keys

`vulkui_shortcut()` tells if a key was pressed, and from then on it is used: ask first in
the widget that should have it before the others.

```c
if (vulkui_shortcut(ui, 'S', VULKUI_CTRL)) /* the command key in macOS */
        save();
```

`vulkui_copy()` and `vulkui_paste()` use the clipboard of the system, and
`vulkui_dropped()` tells which file was dropped on the window.

### Code

`vulkui_mono_text()` draws text where all the letters take the same space, at any size,
so the place of each one is a multiplication and a pinch changes the size without steps:

```c
float cell = vulkui_mono_cell(ui, size);

size = clamp(size * vulkui_zoomed(ui, area), 8, 80);
vulkui_mono_text(ui, x + cell * column, baseline, size, color, word, length,
                 VULKUI_MONO_BOLD);
```

It needs a font for it in `VulkUIAppConfig`, `mono`; what that one lacks comes from the
one of the interface. `vulkui_zoomed()` answers to two fingers and to Ctrl with the
wheel.

A widget that keeps its own text asks `vulkui_typing()` if it has the focus and
`vulkui_typed()` what to do: remove some bytes, put a text, move the cursor or a key.
With `vulkui_typing_near()` it tells the keyboard of a phone what is around the cursor,
for its suggestions and corrections. The header has a whole example.

`vulkui_popup_begin()` puts something small over the rest without closing the keyboard
nor stopping what is around it, as a list of suggestions. `vulkui_scrollbar()` goes next
to any list.

### Dialogs

Draw them last. What is behind stops reacting while they are there. They open and close
with an animation, and the program only has to stop drawing them:

```c
if (asking) {
        if (!vulkui_modal_begin(ui, ID_DIALOG, VULKUI_DIALOG, max_width, height, &r)) {
                asking = false; /* a tap outside, or the back button */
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
VulkUITheme theme = vulkui_theme_from_color(dark, 0x7C5CFF, VULKUI_TONAL_SPOT);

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
float size = vulkui_spring(ui, ID_HEART, 0, liked ? 32 : 24, VULKUI_SPRING_FAST);
```

They are off if the user removed the animations in the settings of Android.

### New widgets

The ones in the library only use the shapes, the springs, `vulkui_clicked()`,
`vulkui_dragged()` and `vulkui_is_held()`, which are all public:

```c
bool dot(VulkUI *ui, VulkUIID id, VulkUIRect r)
{
        float grow = vulkui_spring(ui, id, 0, vulkui_is_held(ui, id) ? 1.2f : 1,
                                   VULKUI_SPRING_FAST);

        vulkui_draw_circle(ui, r.x + r.w / 2, r.y + r.h / 2, r.h / 2 * grow,
                           vulkui_theme(ui)->primary);
        return vulkui_clicked(ui, id, r);
}
```

## Limits

- Any character that is in the font is drawn, but one by one: no right-to-left text,
  ligatures or color emoji. The ones that it lacks become `?`.
- One finger, or two for a zoom. The text fields do not select text yet.
- No screen reader support.
- On computers the theme starts light: GLFW does not tell which one the system uses.
- No iOS.
- Version 0.4: the API may still change.

## Building the example

On a computer:

```bash
cmake -B build -DVULKUI_EXAMPLES=ON
cmake --build build
```

For Android, with [vapk](https://github.com/trindadedev13/vapk) (`project.yml` says how to
make a key):

```bash
cd examples/gallery
export ANDROID_HOME=/path/to/sdk ANDROID_NDK_HOME=/path/to/ndk
vapk run .
```

## Tests

They do not need a screen, but they do need a Vulkan driver with
`VK_EXT_headless_surface` (lavapipe), the validation layers and a font:

```bash
cmake -B build -DVULKUI_TESTS=ON -DVULKUI_TEST_FONT=/path/to/Roboto-Regular.ttf
cmake --build build && ctest --test-dir build --output-on-failure
```

To test your own program in the same way, link `vulkui_headless` and look for what is on
the screen with `vulkui_find_text()`.

## Code

| Where | What it has |
| --- | --- |
| `src/context.c` | life cycle, frames and theme |
| `src/draw.c`, `path.c`, `shapes.c`, `layer.c` | rectangles, lines, the shapes of Material and what goes over the rest |
| `src/font.c`, `text.c`, `image.c` | glyphs, text and images |
| `src/color.c`, `hct.c`, `theme.c` | colors and themes |
| `src/input.c`, `layout.c`, `scrollbar.c`, `modal.c`, `popup.c` | touch, keys, scrolling, cards, sheets, dialogs and popups |
| `src/edit.c`, `typing.c` | typing: in the fields, and in widgets that keep their own text |
| `src/m3/` | the components of Material 3 |
| `src/widgets.c`, `color_picker.c` | the simple widgets |
| `src/spring.c` | animations |
| `src/gpu_*.c` | the Vulkan renderer |
| `src/app/app.c` | the loop, the same for all systems |
| `src/app/android/`, `src/app/desktop/` | what is different in each one |
| `shaders/` | run `build.sh` after changing one (uses `glslangValidator`) |
| `icons/` | `build.py` makes the font of icons from the names in `names.txt` |

To add a system, write the functions at the end of `src/app/app_internal.h`.

## License

[GPLv3](LICENSE): a program that uses VulkUI has to be under it too when it is
distributed.

- `third_party/stb_truetype.h` is by Sean Barrett (public domain or MIT).
- Under the [Apache License 2.0](LICENSE-APACHE): the icons are some of Google's
  Material Symbols; `src/hct.c` is a port of material-color-utilities and `src/shapes.c`
  of graphics-shapes and the shapes of Compose Material 3; the components follow the
  measures and animations of Compose Material 3.
