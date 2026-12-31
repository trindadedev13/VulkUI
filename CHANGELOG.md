# Changes

What is under each version is also what its
[release](https://github.com/trindadedev13/VulkUI/releases) says.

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
