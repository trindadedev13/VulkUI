# VulkUI

A small immediate-mode UI library in C, drawn with Vulkan, or with WebGPU in a
browser. The same program runs on Android, iOS, Linux, Windows, macOS and the web.

**Try it in your browser: [the gallery](https://trindadedev13.github.io/VulkUI/examples/gallery/),
[Liquid Glass](https://trindadedev13.github.io/VulkUI/examples/glass/),
[adaptive](https://trindadedev13.github.io/VulkUI/examples/adaptive/) and
[more windows](https://trindadedev13.github.io/VulkUI/examples/floating/)**

**[Documentation](https://trindadedev13.github.io/VulkUI/)**: a guide, every component
running next to its code, the reference and the icons. The site is a program made with
VulkUI: [`docs`](docs).

**Material 3 Expressive**

![The gallery example: buttons, a menu of actions, checkboxes, sliders, a carousel, tabs, lists, a clock to choose the time, progress and a snackbar](docs/web/gallery.png)

**[Liquid Glass](#liquid-glass)**

![Liquid Glass in the same library: drops that melt together over a photo, a menu, a sheet, the controls, and the dark glass](docs/web/glass.png)

- All the components of Material 3 Expressive, with the sizes, colors, shapes and
  animations that they have in Jetpack Compose.
- [Liquid Glass](#liquid-glass), the look of iOS 26, in every system; and
  [one program with the look of each one](#the-look-of-each-system).
- A theme from any color, the way Material You makes it, or your own.
- Material 3 is a module: without it, there is a core to draw your own widgets.
- Lists that scroll, cards that grow with what is in them, sheets and dialogs.
- The keyboard of the system, with its accents, suggestions and corrections.
- Text with any TrueType font, variable ones too, and 245 icons.
- What an editor of code needs: text in a grid that can be zoomed, keys and shortcuts,
  the clipboard, popups and scrollbars.
- As many windows as you want; in Android, they float over the other apps.
- The same program in a browser, as a page or in a canvas of yours.
- No global variables in the interface, no Java, and it only draws when something changes.

## A whole program

```c
#include <stdio.h>

#include <vulkui/app.h>
#include <vulkui/md3.h>

// Each widget that can be touched has a number.
enum { ID_BUTTON = 1 };

// The library has the main() of each system, and it calls this one.
int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Counter" });
        int clicks = 0;

        // Once for each frame, until the window is closed.
        while (vulkui_next_frame(app)) {
                // x, y, width and gap: places from top to bottom.
                VulkUIColumn page = { 40, 200, 600, 20 };
                VulkUIRect place = vulkui_next(&page, vulkui_dp(ui, 52));

                char label[32];
                snprintf(label, sizeof label, "Clicked %d times", clicks);

                // Draws the button, and returns true if it was clicked.
                if (m3_button(ui, ID_BUTTON, place, label, NULL))
                        ++clicks;
        }
        return 0;
}
```

The program owns the loop, so what it has to remember can be in local variables.
`vulkui_next_frame()` shows what was described and waits for something to happen: a
touch, a key, an animation. Inside the loop, the whole interface is described again. A
widget function draws the widget, looks at the touch and returns what happened.

[`examples/gallery`](examples/gallery) uses everything, and also
[runs in a browser](https://trindadedev13.github.io/VulkUI/examples/gallery/).
[`docs`](docs) is the [documentation](https://trindadedev13.github.io/VulkUI/),
and as a program for Android or a computer it works without internet.

## Components

They are in [`vulkui/md3.h`](md3/include/vulkui/md3.h). The last parameter is a
struct with what is optional, and may be null:

```c
// Only what is different from the usual one is written.
if (m3_button(ui, ID_SAVE, r, "Save",
              &(M3Button){ .style = M3_TONAL, .icon = VULKUI_ICON_SAVE }))
        save();

// Nothing is different. It changes only_wifi when it is tapped.
m3_checkbox(ui, ID_WIFI, r, &only_wifi, NULL);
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

What starts with `m3_` is always of Material 3. The ones that change with the system,
as `vulkui_button()`, are in [another module](#the-look-of-each-system).

## Adding it to a project

Copy the folder and, in CMake:

```cmake
add_subdirectory(vulkui)

if(ANDROID)
  add_library(my_app SHARED main.c)
else()
  add_executable(my_app WIN32 main.c)
endif()
target_link_libraries(my_app PRIVATE vulkui::app vulkui::md3)
```

| Library | What it has |
| --- | --- |
| `vulkui::vulkui` | the core, which the others bring with them |
| `vulkui::app` | the window and the loop |
| `vulkui::md3` | Material 3; leave it out to [use only the core](#without-material) |
| `vulkui::glass` | [Liquid Glass](#liquid-glass), the look of iOS 26; with `md3` or without it |
| `vulkui::adaptive` | [the look of each system](#the-look-of-each-system); it brings those two |

It needs CMake 3.22 and a C11 compiler. The headers also work in C++.

It can also be used already built. Each
[release](https://github.com/trindadedev13/VulkUI/releases) has packages for
Windows (x64, Visual Studio), Linux (x86-64), macOS 11 or newer (Apple silicon),
iOS, Android (all four ABIs) and the web, and
`cmake --install build --prefix DIR` makes one for your system. Then:

```cmake
find_package(vulkui REQUIRED) # with -DCMAKE_PREFIX_PATH=/path/to/package
target_link_libraries(my_app PRIVATE vulkui::app vulkui::md3)
```

For Android, use `-Dvulkui_DIR=/path/to/package/lib/${ANDROID_ABI}/cmake/vulkui`
instead, and for iOS and the web
`-Dvulkui_DIR=/path/to/package/lib/cmake/vulkui`. The packages for Windows and macOS bring GLFW with them, and the one for
Windows is a Release build.

| System | What it needs |
| --- | --- |
| Android 8 (API 26) or newer | the NDK and a `NativeActivity` in the manifest; see the example |
| Linux, with X11 or Wayland | GLFW 3.3 |
| Windows | GLFW 3.3 |
| macOS | GLFW 3.3 and MoltenVK, from the Vulkan SDK or Homebrew |
| iOS 15 or newer | Xcode; see [On iOS](#on-ios) |
| A browser with WebGPU | Emscripten 7; see [In a browser](#in-a-browser) |

If CMake does not find GLFW or the Vulkan headers, it downloads them. `libvulkan` is
loaded when the program runs.

## Liquid Glass

![Five screens of the example: two drops of glass that melt together over a photo, a menu, a sheet, the controls, and the dark glass](docs/web/glass.png)

[`vulkui/glass.h`](glass/include/vulkui/glass.h) has widgets that look and move as the
ones of iOS 26 and macOS 26, in every system: Android, Windows, Linux and the browser too.
It is a module of its own, `vulkui::glass`, that does not need the one of Material:

```c
#include <vulkui/app.h>
#include <vulkui/glass.h>

// The contents come first: the glass shows what was already drawn.
vulkui_draw_image(ui, photo, screen, 0);
if (glass_button(ui, ID_SAVE, r, 0, "Save", GLASS_PROMINENT))
        save();
glass_tab_bar(ui, ID_TABS, &(GlassTabBar){ .items = tabs, .n = 3 }, &tab);
```

| | |
| --- | --- |
| Material | regular, clear and prominent pieces, and two that melt together as drops |
| Buttons | with an icon and a text, groups in a single piece, only a text |
| Choosing | switch, slider and segmented control, with a knob that turns into a lens |
| Bars | the tab bar that floats, with badges and a round button next to it; the top bar, that shows the large title of a list when it is gone |
| Contents | grouped lists, the card of an account, text and search fields, progress |
| Over the rest | menus that grow from their button, alerts, sheets |

### What the glass does

- **It blurs and bends what is behind it.** Near its edges it is curved, as a real piece,
  and the colors separate a bit there. A light goes around the edge.
- **It follows what is behind.** The dark one gets darker over something light, so that
  what is written on it can always be read.
- **It is liquid.** Two pieces that get close become one, as drops of water.
- **It moves with the finger.** A button grows and stretches towards it, and shines where
  it is touched. The knob of a switch, of a slider or of the tab bar comes out of its
  place as a lens, and what is under it is seen larger:

![Two drops that melt, the lens of the tab bar, and the knobs of a slider and of a switch while a finger holds them](docs/web/glass-touch.png)

The colors follow the light or dark theme of the system. `glass_set_theme()` changes that,
and the accent:

```c
glass_set_theme(ui, GLASS_DARK, 0x34C759); // always dark, and green
```

### Glass of your own

The widgets are made with `vulkui_draw_glass()`, of the core, that needs no module:

```c
VulkUIGlass glass = {
        .tint = vulkui_with_alpha(vulkui_rgb(0xFFFFFF), 0.2f),
        .blur = vulkui_dp(ui, 8),        // how far the colors spread
        .bevel = vulkui_dp(ui, 14),      // how wide the curved edge is
        .refraction = vulkui_dp(ui, 24), // how much it bends there
        .dispersion = 0.3f,              // how much the colors separate
        .shine = 0.6f,                   // the light on the edge
};

vulkui_draw_glass(ui, r, vulkui_dp(ui, 24), &glass);
vulkui_label(ui, VULKUI_GLASS_BODY, r, VULKUI_CENTER, white, "Mine", true);
```

### What it costs

To see what is behind, the GPU has to stop and copy that part of the screen, and make
smaller versions of it for the blur. Pieces that do not cover each other share a copy, and
a program without glass pays nothing. If the screen cannot be copied, the glass is a plain
translucent color.

[`examples/glass`](examples/glass) shows all of it, is what is in the pictures, and
[runs in a browser](https://trindadedev13.github.io/VulkUI/examples/glass/). The
font of Apple is not free, so it uses the one of the system where it runs, or yours.

## The look of each system

With [`vulkui/adaptive.h`](adaptive/include/vulkui/adaptive.h) the same program is of Liquid
Glass on macOS and iOS, and of Material 3 everywhere else. Here is one, side by side:

![The same three screens twice, with Material 3 and with Liquid Glass: a form, the settings and a dialog to choose the time](docs/web/adaptive.png)

```c
#include <vulkui/adaptive.h>
#include <vulkui/app.h>

while (vulkui_next_frame(app)) {
        // Before any widget. It also follows the light or dark theme of the system.
        vulkui_adaptive(ui, NULL);

        // Glass on a Mac or an iPhone, Material on the others.
        if (vulkui_button(ui, ID_SAVE, r, "Save", VULKUI_PRIMARY, true))
                save();
}
```

Only the widgets of `adaptive.h` change, and all of them do, so a program never has to ask
which one it is:

| | on macOS and iOS | on the others |
|---|---|---|
| `vulkui_page_begin()` | a large title under round buttons | a large app bar |
| `vulkui_navigation_bar()` | the tab bar that floats; a panel on the left where it is wide | the navigation bar; a rail on the left where it is wide |
| `vulkui_search_begin()` | a page with a field of glass | the search of Material |
| `vulkui_menu()`, `vulkui_alert()`, `vulkui_message()` | of glass | a menu, a dialog and a snackbar |
| `vulkui_rows_begin()`, `vulkui_row()` | a group, as in Settings | a segmented list |
| `vulkui_tabs()` | segments | tabs |
| `vulkui_checkbox()`, `vulkui_radio()`, `vulkui_chip()` | a round mark, a capsule | the ones of Material |
| `vulkui_date_picker()`, `vulkui_time_picker()` | a calendar and wheels | a calendar and a clock |

Where the screen is wide, the places of the program go to the left by themselves:

![The same settings in a wide screen: a rail in Material 3 and a panel in Liquid Glass](docs/web/adaptive-wide.png)

And buttons, switches, sliders, fields, search, sheets, the drawer, progress, badges... The
colors of `vulkui_theme()` change with them. A whole screen is:

```c
static const VulkUIItem places[] = {
        { .label = "Photos", .icon = VULKUI_ICON_IMAGE },
        { .label = "Settings", .icon = VULKUI_ICON_SETTINGS },
};
VulkUIPage page = { .title = "Settings", .navigation = true };
VulkUIColumn c = vulkui_page_begin(ui, ID_PAGE, &page);
VulkUIRows rows = vulkui_rows_begin(ui, &c, "Network", 1);

vulkui_row(ui, ID_WIFI, &rows,
           &(VulkUIRowLook){ .title = "Wi-Fi", .toggle = &wifi });
vulkui_page_end(ui, ID_PAGE, &c, &page); // the bar at the top goes over the list
vulkui_navigation_bar(ui, ID_BAR, places, 2, &place);
```

What is called `m3_` or `glass_` is always of that one, for what only makes sense there. In a
browser it depends on where the browser is running.

`&(VulkUIAdaptive){ .look = VULKUI_LOOK_GLASS }` shows the other look in any system, and
`.accent` and `.appearance` change the color and the theme.
[`examples/adaptive`](examples/adaptive) can go from one to the other while it runs, also
[in a browser](https://trindadedev13.github.io/VulkUI/examples/adaptive/).

## Without Material

`vulkui/vulkui.h` has no widgets and no theme: only touch, layout, text, drawing and
animations. With `vulkui::app` alone, how everything looks is up to the program:

```c
#include <vulkui/app.h>

// A button that is only of this program.
static bool button(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label)
{
        // Goes from 0 to 1 while a finger is on it.
        float held = vulkui_spring(ui, id, 0, vulkui_is_held(ui, id) ? 1 : 0,
                                   VULKUI_SPRING_FAST);
        VulkUIColor color = vulkui_mix(vulkui_rgb(0x2060C0), vulkui_rgb(0x103060), held);

        vulkui_draw_rect(ui, r, vulkui_dp(ui, 6), color);
        vulkui_text_center(ui, VULKUI_FONT_BUTTON, r, vulkui_rgb(0xFFFFFF), label, false);
        return vulkui_clicked(ui, id, r);
}
```

`vulkui_editor()` is a text field without its box, and `vulkui_set_background()` changes
what is behind everything, that is white. `-DVULKUI_MD3=OFF` does not even build
Material 3, nor `-DVULKUI_GLASS=OFF` Liquid Glass. They can also be added later: all of them work in the same window.

## More windows

A program can open as many as it wants. On Linux, Windows and macOS they are windows as
any other; in Android they float over the other apps, as the ones of a floating
`Service`, next to the one on the whole screen; in a browser,
[over the page](https://trindadedev13.github.io/VulkUI/examples/floating/), and on iOS, which lets no
program draw over the others, only over the program itself. `vulkui_window_blur()` blurs
what is behind one, as glass, with what each system has for it: it says if there is
something, as not all the desktops of Linux do.

```c
// The loop of the other window. data is the .data of VulkUIWindow.
static int bubble(VulkUIApp *app, void *data)
{
        VulkUI *ui = vulkui_open(app, NULL);

        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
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

<img src="docs/web/floating.png" width="300" alt="The bubble of one program over the gallery, which is another one">

Each one has its own loop, in its own thread (not in a browser, that has a single one),
and stays when the main one is closed.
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
| [`vulkui/vulkui.h`](core/include/vulkui/vulkui.h) | the core: touch, layout, text, drawing and animations |
| [`vulkui/md3.h`](md3/include/vulkui/md3.h) | Material 3: themes, shapes and components; link `vulkui::md3` |
| [`vulkui/glass.h`](glass/include/vulkui/glass.h) | Liquid Glass: its theme and components; link `vulkui::glass` |
| [`vulkui/adaptive.h`](adaptive/include/vulkui/adaptive.h) | one or the other, by the system; link `vulkui::adaptive` |
| [`vulkui/icons.h`](core/include/vulkui/icons.h) | the names of the icons |
| [`vulkui/app.h`](core/include/vulkui/app.h) | the window and the loop, in every system |
| [`vulkui/vulkan.h`](core/include/vulkui/vulkan.h) | for who already has a Vulkan surface and a loop; link only `vulkui::vulkui` |
| [`vulkui/webgpu.h`](core/include/vulkui/webgpu.h) | the same with a WebGPU surface, when built with Emscripten |

Types are called `VulkUISomething`, functions `vulkui_something()` and constants
`VULKUI_SOMETHING`. The widgets have a name that tells which look they have:

| | |
| --- | --- |
| `m3_button()`, `M3Button` | Material 3, always; in `md3.h` |
| `glass_button()`, `GlassTabBar` | Liquid Glass, always; in `glass.h` |
| `vulkui_button()`, `VulkUIPage` | the one of the system; in `adaptive.h` |

### Ids

Each widget that can be touched has a number, chosen by the program and different from
the others on the screen. Lists add the index to a base:

```c
// ID_DELETE has to be far from the next id, for all the items to fit.
if (m3_button(ui, ID_DELETE + i, r, "Delete", NULL))
```

### Layout

Widgets take a rectangle in pixels. A `VulkUIColumn` hands them out from top to bottom,
and `vulkui_split()` puts things side by side:

```c
// A list that scrolls, with a card in it, with a line in the card.
VulkUIColumn list = vulkui_scroll_begin(ui, ID_LIST, area, vulkui_dp(ui, 12));
VulkUIColumn card = m3_card_begin(ui, ID_CARD, &list, vulkui_dp(ui, 10));
VulkUIRect row = vulkui_next(&card, vulkui_dp(ui, 48));

// Two buttons in that line: parts 0 and 1, of 2.
m3_button(ui, ID_NO, vulkui_split(row, 0, 2, gap), "No",
          &(M3Button){ .style = M3_TEXT });
m3_button(ui, ID_YES, vulkui_split(row, 1, 2, gap), "Yes", NULL);

// What was begun last ends first.
m3_card_end(ui, ID_CARD, &list, &card);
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
m3_text_field(ui, ID_NAME, r, name, sizeof name, &(M3TextField){ .label = "Name" });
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

`vulkui_clipboard()` and `vulkui_set_clipboard()` are the clipboard of the system, and
`vulkui_dropped()` tells which file was dropped on the window. In a browser the keys only
arrive while something has the keyboard.

On Android the keys of a remote control and of a gamepad arrive too, for a program that is
used from the sofa. The arrows are `VULKUI_KEY_LEFT` and the others, and the button in the
middle is `VULKUI_KEY_ENTER`, so what works with a keyboard works with them. While nothing is
being typed the numbers and the letters are also keys, there and on computers:

```c
if (vulkui_shortcut(ui, VULKUI_KEY_PLAY_PAUSE, 0) || vulkui_shortcut(ui, ' ', 0))
        playing = !playing;
```

### Pictures and video

`vulkui_image_create()` makes an image from its pixels, and `vulkui_draw_image_tinted()`
draws it under a color: white with some alpha makes it fade. For a video,
`vulkui_image_update()` changes the contents of an image in each frame, without waiting for
the GPU:

```c
// 0 the first time; then it is always the same one.
video = vulkui_image_update(ui, video, pixels, width, height);
vulkui_draw_image(ui, video, screen, 0);
```

On phones it costs less to let the system draw the video under the program. With
`.see_through = true` in `VulkUIAppConfig`, `vulkui_show_behind(ui, true)` shows what is there
wherever nothing is drawn.

On computers, `vulkui_set_fullscreen()` takes the whole screen, and `VULKUI_POINTER_NONE`
hides the pointer.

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
nor stopping what is around it, as a list of suggestions. `m3_scrollbar()`, of
`md3.h`, goes next to any list.

### Dialogs

Draw them last. What is behind stops reacting while they are there. They open and close
with an animation, and the program only has to stop drawing them:

```c
if (asking) {
        VulkUIRect r; // where to draw what goes in it

        if (!m3_modal_begin(ui, ID_DIALOG, M3_DIALOG, max_width, height, &r)) {
                asking = false; // a tap outside, or the back button
        } else {
                ...
                m3_modal_end(ui);
        }
}
```

To close something else with the back button, ask `vulkui_back_pressed(ui)`. If nobody
does, the system takes care of it.

### Theme

It is part of `md3.h`, as the dialogs and the cards.

```c
// Light or dark, the color as 0xRRGGBB, and the style.
VulkUITheme theme = vulkui_theme_from_color(dark, 0x7C5CFF, VULKUI_TONAL_SPOT);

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
float size = vulkui_spring(ui, ID_HEART, 0, liked ? 32 : 24, VULKUI_SPRING_FAST);
```

They are off if the user removed the animations in the settings of Android, or asked a
browser for less motion.

### New widgets

The ones in the library only use the shapes, the springs, `vulkui_clicked()`,
`vulkui_dragged()` and `vulkui_is_held()`, which are all public:

```c
bool dot(VulkUI *ui, VulkUIID id, VulkUIRect r)
{
        // Larger while a finger is on it.
        float grow = vulkui_spring(ui, id, 0, vulkui_is_held(ui, id) ? 1.2f : 1,
                                  VULKUI_SPRING_FAST);

        // In the middle of its rectangle, with a color of the theme.
        vulkui_draw_circle(ui, r.x + r.w / 2, r.y + r.h / 2, r.h / 2 * grow,
                           vulkui_theme(ui)->primary);

        // Looks at the touch, and says if this was tapped.
        return vulkui_clicked(ui, id, r);
}
```

## In a browser

The same program, with the same loop, becomes a page. It is drawn with WebGPU, in a
canvas. The examples run in the site, that is
[one more program](https://trindadedev13.github.io/VulkUI/):
[the gallery](https://trindadedev13.github.io/VulkUI/examples/gallery/),
[Liquid Glass](https://trindadedev13.github.io/VulkUI/examples/glass/),
[adaptive](https://trindadedev13.github.io/VulkUI/examples/adaptive/) and
[more windows](https://trindadedev13.github.io/VulkUI/examples/floating/).

### Building it

With [Emscripten](https://emscripten.org) 7, that has to be active in the terminal:

```bash
emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release -DVULKUI_EXAMPLES=ON
cmake --build build-web
python3 -m http.server -d build-web/examples/gallery
```

And <http://localhost:8000/gallery.html> has the gallery. For your own program, what is
different is the name of what it makes:

```cmake
add_executable(my_app main.c)
target_link_libraries(my_app PRIVATE vulkui::app vulkui::md3)
if(EMSCRIPTEN)
  set_target_properties(my_app PROPERTIES SUFFIX .html) # a page, not only a .js
endif()
```

### Publishing it

It is three files, `.html`, `.js` and `.wasm`, for any place that serves files, such as
GitHub Pages: [`docs.yml`](.github/workflows/docs.yml) does it with the documentation. A
browser only gives WebGPU to pages in `https://` or in `localhost`, so opening the
`.html` from the disk does not work.

### In a page of yours

The page that it makes is only a canvas. To have the program in yours, leave out the
`SUFFIX`, and add the canvas and the `.js`. The size is the one that the CSS gives to it:

```html
<canvas id="canvas" style="width: 400px; height: 600px"></canvas>
<script>
  var Module = {
    // The browser has no WebGPU, or it could not be used.
    onVulkUIFail: (why) => alert(why),
    // Without this, the title of the page becomes the one of the program.
    vulkuiKeepTitle: true,
  };
</script>
<script src="my_app.js"></script>
```

`Module.canvas` can have another canvas. Without any, it makes one over the whole page.
With `data-vulkui-scroll="page"` in the canvas, the wheel, and the fingers that go up or
down, are for the page and not for the program.

### More windows in the page

`vulkui_window_open()` makes one that floats over the page, with a title and a button to
close it, or without them if it is `.frameless`. If there is a
`<canvas data-vulkui-window="ID">`, with the id of the window, it is drawn there instead.

### What is different

- There is a single thread for all the windows. They take turns in
  `vulkui_next_frame()`, and a program that takes long in its loop stops the page.
- A page can not read the fonts of the system. Roboto goes in the `.wasm`, and is 1 MB of
  its 1.4 MB. `-DVULKUI_WEB_FONTS=/folder` takes `Roboto-Regular.ttf`, and the Medium and
  Bold ones if they are there, from a folder instead of downloading them.
- The files that it writes are in memory, and are lost with the page. To keep something,
  use `localStorage` or IndexedDB, when `vulkui_is_leaving()` says so.
- The theme follows the one of the browser, light or dark, and the animations are off if
  the user asked for less motion.
- The keyboard of a phone writes in a field that is not seen, so what is drawn is not
  read by a screen reader.

## On iOS

It needs a Mac with Xcode, and iOS 15 or newer. CMake downloads MoltenVK, that turns
Vulkan into Metal, and Roboto, because a program can not read the fonts of the system:
both go inside of the program. In the simulator:

```bash
cmake -B build-ios -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DVULKUI_EXAMPLES=ON
cmake --build build-ios
xcrun simctl install booted build-ios/examples/gallery/gallery.app
xcrun simctl launch booted dev.trindade.vulkui.gallery
```

For an iPhone or an iPad use `iphoneos`, and `-G Xcode`, that signs the program with your
team. Your own program also has to be a bundle:

```cmake
if(IOS)
  vulkui_ios_app(my_app com.example.my-app) # its id for Apple
endif()
```

What is different there:

- The other windows float only over the program itself, and leave the screen with it.
- There is no back button, so whatever opens needs another way to close.

## Limits

- Any character that is in the font is drawn, but one by one: no right-to-left text,
  ligatures or color emoji. The ones that it lacks become `?`.
- One finger, or two for a zoom. The text fields do not select text yet.
- No screen reader support.
- On computers the theme starts light: GLFW does not tell which one the system uses.
- In Android the windows that float end with the process: it is kept while one is visible,
  but not by "force stop" nor by some manufacturers.
- In a browser it needs WebGPU: without it, it only says so. There is no version for
  WebGL. It is only tested in Chrome.
- What is new in each version, and what a program has to change, is in
  [`CHANGELOG.md`](CHANGELOG.md).

## Building the examples

For a browser, see [In a browser](#in-a-browser), and for a phone of Apple, [On iOS](#on-ios). On a computer:

```bash
cmake -B build -DVULKUI_EXAMPLES=ON
cmake --build build
```

`docs` also needs Python 3.8, that takes its texts out of this file, the headers
and its `examples.h`. Without it, it is left out.

For Android (this one, `examples/floating` or `docs`), with [vapk](https://github.com/trindadedev13/vapk) (`project.yml` says how to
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

The version for the web is tested in Chrome or Chromium, with Node and Playwright:

```bash
npm install playwright-core
CHROME=/path/to/chrome node tests/web.js build-web
```

The one for iOS is tested in a simulator that is already on. `tests/ios` is a program that
touches itself:

```bash
cmake -S tests/ios -B build-test -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
cmake --build build-test
tests/ios/run.sh build-test screen
```

`tests/pictures` takes pictures of all of the gallery, and of the example of Liquid Glass:
`-DGALLERY_TOUR=ON` and `-DGLASS_TOUR=ON` build ones that go through all of themselves, and
`take.sh` takes one of the whole screen for each thing that they show. The VulkUI workflow
does it in every system, and leaves them in its `Gallery` and `LiquidGlass` artifacts, next to
the programs themselves, ready to run. An artifact forgets what can be executed, so on Linux
and macOS they need `chmod +x` first. On Linux they also need GLFW (`libglfw3`), and on
macOS, MoltenVK.

`tests/input` has a program that asks to be touched and typed on, in two windows. The
workflow does it with the mouse, the finger and the keyboard of each system.

To test your own program without a screen, link `vulkui_headless` and look for what is on
the screen with `vulkui_find_text()`.

## Code

| Where | What it has |
| --- | --- |
| `core/` | what the others are made of: `include/`, `src/` and its `CMakeLists.txt`, as in `md3/` |
| `core/src/context.c` | life cycle and frames |
| `core/src/draw.c`, `path.c`, `layer.c` | rectangles, lines and what goes over the rest |
| `core/src/font.c`, `text.c`, `image.c` | glyphs, text and images |
| `core/src/color.c` | colors |
| `core/src/input.c`, `layout.c`, `pager.c`, `popup.c` | touch, scrolling, pages and popups |
| `core/src/edit.c`, `typing.c` | typing: in the fields, and in widgets that keep their own text; keys and the clipboard |
| `core/src/spring.c` | animations |
| `md3/` | all of Material 3: a file for each group of components, and the ones below. The core never includes anything of it |
| `md3/src/module.c` | what joins it to the core, and what it remembers |
| `md3/src/theme.c`, `hct.c`, `shapes.c`, `state.c` | the themes, their colors, the shapes, and how what is touched looks |
| `md3/src/modal.c`, `scrollbar.c`, `color_picker.c` | sheets, dialogs, scrollbars and the choice of a color |
| `glass/` | Liquid Glass, in the same way; `surface.c` is the material |
| `adaptive/` | widgets that are made with the ones of `md3/` or of `glass/`, and what chooses |
| `core/src/gpu_*.c` | the Vulkan renderer |
| `core/src/backdrop.c`, `gpu_backdrop.c` | when a glass needs a copy of what is behind it, and the copy |
| `core/src/webgpu.c` | the WebGPU renderer, that takes its place in a browser |
| `core/src/app/app.c` | the loop, the same for all systems |
| `core/src/app/android/`, `core/src/app/desktop/`, `core/src/app/ios/`, `core/src/app/web/` | what is different in each one; on computers, the main thread is for GLFW and each window has its own; on iOS, it is for UIKit; in a browser each window is a fiber |
| `docs/` | the documentation: `content.py` takes what it shows out of this file, the headers and `examples.h` |
| `docs/web/` | puts it and the examples together in the site |
| `shaders/` | the same shader in GLSL and WGSL; run `build.sh` after changing one (uses `glslangValidator`) |
| `icons/` | `build.py` makes the font of icons from the names in `names.txt` |

To make the site, with Emscripten and Python, and see it in <http://localhost:8000>:

```bash
emcmake cmake -B build-web -DVULKUI_DOCS=ON
cmake --build build-web
python3 -m http.server -d build-web/site
```

The only class that is not from Android, 768 bytes that hear the touches of a window that
floats, is written by `core/src/app/android/listener.py`, without Java.

To add a system, write the functions at the end of `core/src/app/app_internal.h`.

## License

[GPLv3](LICENSE): a program that uses VulkUI has to be under it too when it is
distributed.

- `third_party/stb_truetype.h` is by Sean Barrett (public domain or MIT).
- Under the [Apache License 2.0](LICENSE-APACHE): the icons are some of Google's
  Material Symbols; `md3/src/hct.c` is a port of material-color-utilities and `md3/src/shapes.c`
  of graphics-shapes and the shapes of Compose Material 3; the components follow the
  measures and animations of Compose Material 3.
