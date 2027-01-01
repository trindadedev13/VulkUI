# Changes

What is under each version is also what its
[release](https://github.com/trindadedev13/VulkUI/releases) says.

## Next

What a program needs to be used with a remote control, and to show a video. Nothing has to
change in a program that was written for 1.0.

### Keys

- The keys of remote controls, of gamepads and of headphones, on Android:
  `VULKUI_KEY_PLAY_PAUSE`, `VULKUI_KEY_CHANNEL_UP`, `VULKUI_KEY_GUIDE` and others. The button
  in the middle of the arrows is `VULKUI_KEY_ENTER`.
- While nothing is being typed, `vulkui_shortcut()` also tells about letters and numbers
  without Ctrl, on Android and on computers.

### Pictures

- `vulkui_image_update()` changes the contents of an image, as for a video.
- A new image does not stop the program until the GPU ends what it was doing.
- `vulkui_draw_image_tinted()` draws one under a color, or makes it fade.
- `vulkui_draw_gradient()` draws a rectangle with a color for each corner.

### The window

- `vulkui_set_fullscreen()` and `vulkui_is_fullscreen()`, on computers.
- `VULKUI_POINTER_NONE` hides the pointer.
- `VulkUIAppConfig.see_through` and `vulkui_show_behind()`, on Android and iOS: what the
  system draws under the program, as a video, can be seen.

### Typing

- `VULKUI_INPUT_PLAIN`, for a user name or a password: no suggestions, no corrections and
  no capital letters by itself.
- On iOS, the word that the keyboard is going to correct is not marked any more in a corner
  of the screen.

## 1.0.1

One fix, for Android. Nothing has to change in a program that was written for 1.0, unless
a picture covers its background: see below.

### The clock and the battery can be seen

Over a light program, the clock, the battery and the other icons of Android stayed white,
and nobody could read them. Now they are dark over something light, and light over
something dark:

- it follows the theme of the program, also when it is not the one of the system;
- it changes while a dialog makes what is behind darker;
- the theme of the manifest does not matter anymore, only while the program opens.

The current iOS already did it by itself. In the ones before 17, VulkUI does it now.

It is by the color of the background, that a theme of `md3.h` or of `adaptive.h` already
sets. **If a picture covers all of it**, say its color:

```c
vulkui_set_background(ui, vulkui_rgb(0x1A2166)); // the one under the clock
```

There is one new function, for who draws without `app.h`: `vulkui_is_over_light()` says if
what the system puts over the program has to be dark.

### The tests

Now they look for the clock in each picture of a phone, and on iOS they leave the program
and come back to it.

## 1.0

The first stable version. From here on the names and what they do stay as they are in all
of the 1.x: a program written for 1.0 will build with them.

![One program with the look of each system](https://raw.githubusercontent.com/trindadedev13/VulkUI/v1.0/docs/web/adaptive.png)

### Now the name says the look

| | |
| --- | --- |
| `m3_button()` | Material 3, always; in `vulkui/md3.h` |
| `glass_button()` | Liquid Glass, always; in `vulkui/glass.h` |
| `vulkui_button()` | the one of the system; in `vulkui/adaptive.h` |

In 0.1 half of the adaptive widgets were in `md3.h`, where a `vulkui_button()` next to a
`m3_button()` did not say what made them different. Now all of them are in `adaptive.h`,
and `vulkui::md3` only has Material 3. No widget was lost, and none looks different.

### What to change

**With `vulkui::adaptive`**: nothing. The names, the options and the pictures are the same.

**With only `vulkui::md3`**, if the program uses a widget called `vulkui_`, either:

- link `vulkui::adaptive` and include `<vulkui/adaptive.h>`. The rest stays as it is, and
  without calling `vulkui_adaptive()` everything goes on being of Material 3;
- or use the ones of Material 3:

| 0.1 | 1.0, in `md3.h` |
| --- | --- |
| `vulkui_button(ui, id, r, "Save", VULKUI_PRIMARY, true)` | `m3_button(ui, id, r, "Save", NULL)` |
| `VULKUI_NORMAL` | `&(M3Button){ .style = M3_TONAL }` |
| `VULKUI_DANGER` | `&(M3Button){ .container = theme->error_container, .content = theme->on_error_container }` |
| `vulkui_segmented()` | `m3_button_group()`, with `.connected` and `.on`, or `m3_segmented_buttons()` |
| `vulkui_switch()` | `m3_switch()`, with the label drawn by the program |
| `vulkui_slider()` | `m3_slider()` |
| `vulkui_text_field()`, `VulkUITextField` | `m3_text_field()`, `M3TextField`; `.hint` is `.placeholder` |
| `vulkui_option()` | `m3_option()`; the last parameter is now `disabled` |
| `vulkui_card_begin()`, `vulkui_card_end()` | `m3_card_begin()`, `m3_card_end()` |
| `vulkui_modal_begin()`, `VULKUI_SHEET`, `VULKUI_DIALOG` | `m3_modal_begin()`, `M3_SHEET`, `M3_DIALOG` |
| `vulkui_scrollbar()` | `m3_scrollbar()` |
| `vulkui_color_picker()`, `VulkUIColorPicker` | `m3_color_picker()`, `M3ColorPicker` |
| `VULKUI_BUTTON_HEIGHT`, `VULKUI_TEXT_FIELD_HEIGHT` | 52 and 56, in dp |

The theme and the shapes keep their names (`VulkUITheme`, `vulkui_set_theme()`,
`vulkui_draw_shape()`...), and the core, the window and `glass.h` did not change.

### The files

The same as in 0.1: the library already built in `vulkui-*.zip`, the examples for the six
systems, with pictures, in `example-*.zip`, and `*.apk` for Android.

The [documentation](https://trindadedev13.github.io/VulkUI/) is already the one of 1.0, and
all the examples now run in the browser:
[gallery](https://trindadedev13.github.io/VulkUI/examples/gallery/),
[glass](https://trindadedev13.github.io/VulkUI/examples/glass/),
[adaptive](https://trindadedev13.github.io/VulkUI/examples/adaptive/) and
[floating](https://trindadedev13.github.io/VulkUI/examples/floating/).

## 0.1

The first release: a small immediate-mode UI library in C11, drawn with Vulkan, or with
WebGPU in a browser. The same program runs on **Android, iOS, Linux, Windows, macOS and the
web**.

![Material 3](https://raw.githubusercontent.com/trindadedev13/VulkUI/v0.1/docs/web/gallery.png)
![Liquid Glass](https://raw.githubusercontent.com/trindadedev13/VulkUI/v0.1/docs/web/glass.png)

### The modules

Link only what you use:

| Library | Header | What it has |
| --- | --- | --- |
| `vulkui::vulkui` | `vulkui/vulkui.h` | the core: drawing, text, touch, scrolling, animations, layers |
| `vulkui::app` | `vulkui/app.h` | the window, the loop, the keyboard and the clipboard of each system |
| `vulkui::md3` | `vulkui/md3.h` | Material 3 Expressive |
| `vulkui::glass` | `vulkui/glass.h` | Liquid Glass, the look of iOS 26 and macOS 26 |
| `vulkui::adaptive` | `vulkui/adaptive.h` | the look of each system, with a single API |

### Material 3

- All the components of Material 3 Expressive, with the sizes, colors, shapes and
  animations that they have in Jetpack Compose: buttons, fields, chips, sliders, lists,
  carousels, app bars, navigation, menus, dialogs, sheets, date and time pickers,
  snackbars, progress and more.
- A theme from any color, the way Material You makes it, or your own; light and dark.
- 245 icons of Material Symbols, and the 35 shapes that become one another.

### Liquid Glass

- A material that blurs and bends what is behind it, in every system: regular, clear and
  prominent, and two pieces that melt together as drops.
- Buttons that grow under the finger; switches, sliders and segments whose knob turns
  into a lens; the tab bar that floats; top bars, menus, alerts, sheets, grouped lists
  and fields.
- `vulkui_draw_glass()`, of the core, for a glass of your own.

### The look of each system

- With `vulkui_adaptive(ui, NULL)` in each frame, what is called `vulkui_` is of Liquid
  Glass on macOS and iOS and of Material 3 on the others: whole pages, navigation, rows,
  search, menus, messages, pickers, and the simple widgets.
- In a browser it follows the system where the browser is running.
- `.look` chooses one of them anywhere, and `.accent` and `.appearance` the color and
  the theme.

### What an app needs

- The keyboard of the system, with accents, suggestions and corrections; physical
  keyboards, shortcuts and the clipboard.
- Lists and pages with the physics and the stretch of Android, a pager, pinch to zoom.
- Text with any TrueType font, variable ones too, and a grid for code.
- As many windows as you want; on Android they float over the other apps.
- No global variables in the interface, no Java nor Swift, and it only draws when
  something changes.

### Using it

```cmake
add_subdirectory(vulkui) # or find_package(vulkui REQUIRED), with a package below
target_link_libraries(my_app PRIVATE vulkui::app vulkui::md3)
```

The [documentation](https://trindadedev13.github.io/VulkUI/) has every component running
next to its code, and the
[gallery](https://trindadedev13.github.io/VulkUI/gallery/) runs in the browser.

### The files

- `vulkui-*.zip`: the library already built, for each system: headers, static libraries
  and the files for CMake.
- `example-*.zip`: the three examples as programs for the six systems, with pictures of
  their screens in each one. On Linux and macOS they need a `chmod +x`. The `.ipa` is not
  signed.
- `*.apk`: the examples and the documentation, for Android.

### Limits

- No right-to-left text, ligatures nor color emoji, and no support for screen readers.
- The text fields do not select text yet.
- In a browser it needs WebGPU, and is only tested in Chrome.
- On iOS it is tested in the simulator.

### What changes next

In 1.0 the simple widgets of `vulkui/md3.h` (`vulkui_button()`, `vulkui_switch()`,
`vulkui_slider()`, `vulkui_text_field()`...) go to `vulkui/adaptive.h`, where the other
adaptive ones are. Programs that only use Material can already call the ones named `m3_`,
which stay.
