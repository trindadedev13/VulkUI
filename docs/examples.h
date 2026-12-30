/* SPDX-License-Identifier: GPL-3.0-only */
/* The examples of the page of components. pictures.c draws them, and build.py
 * shows the code of each one next to its picture: so what is on the page always
 * compiles and always looks like that.
 *
 * EXAMPLE(name, height in dp) is after a comment with a title and a text, and
 * GROUP starts a part of the page. The variables of each example are static so
 * that it is whole. They are in C23, the library is not. The comments are narrow
 * to fit in the column of the page. */

/* GROUP Actions */

/* Buttons
 * Five styles, five sizes, round or square. It returns true when it is
 * clicked. */
EXAMPLE(buttons, 112)
{
        const char *names[] = { "Filled", "Tonal", "Elevated", "Outlined",
                                "Text" };

        // A row puts things side by side, and starts
        // another line when the next one does not fit in
        // page.w.
        float h = m3_button_height(ui, M3_SMALL);
        VulkUIRow row = { page.x, page.y, h, vulkui_dp(ui, 8), page.w };

        // One button of each style. Each one needs an id
        // of its own: 1 to 5.
        for (int i = 0; i < 5; ++i) {
                M3Button look = { .style = (M3ButtonStyle)i };
                float w = m3_button_width(ui, names[i], &look);

                m3_button(ui, 1 + i, vulkui_next_in_row(&row, w), names[i],
                          &look);
        }

        // With an icon, and what to do when it is
        // clicked.
        M3Button save = { .icon = VULKUI_ICON_SAVE, .square = true };
        float w = m3_button_width(ui, "Save", &save);

        if (m3_button(ui, 6, vulkui_next_in_row(&row, w), "Save", &save))
                puts("saved");
}

/* Icon buttons
 * With `.toggle` the icon is filled while it is on. The program decides what a
 * click changes. */
EXAMPLE(icon_buttons, 72)
{
        static bool favorite = true;
        VulkUIRow row = { page.x, page.y, vulkui_dp(ui, 40),
                          vulkui_dp(ui, 12) };

        // The four styles show the same variable, so
        // they change together.
        for (int i = 0; i < 4; ++i) {
                M3IconButton look = { .style = (M3IconStyle)i,
                                      .toggle = true,
                                      .on = favorite };

                if (m3_icon_button(ui, 1 + i, vulkui_next_in_row(&row, row.h),
                                   VULKUI_ICON_FAVORITE, &look))
                        favorite = !favorite;
        }
}

/* Button groups
 * Side by side, over the whole width. With `.connected` they are a choice; bit i
 * of `.on` is button i. */
EXAMPLE(button_groups, 128)
{
        const char *days[] = { "Day", "Week", "Month" };
        static int selected = 1;

        // Only buttons: none of them stays on.
        m3_button_group(ui, 1, vulkui_next(&page, vulkui_dp(ui, 40)),
                        &(M3ButtonGroup){ .labels = days, .n = 3 });

        // A choice: the bit of the selected one is on.
        M3ButtonGroup choice = { .labels = days,
                                 .n = 3,
                                 .on = 1u << selected,
                                 .style = M3_TONAL,
                                 .connected = true };
        int hit = m3_button_group(ui, 2, vulkui_next(&page, vulkui_dp(ui, 40)),
                                   &choice);

        // It returns the button that was clicked, or -1.
        if (hit >= 0)
                selected = hit;
}

/* Split button
 * What is done most of the time, next to a menu with the rest. */
EXAMPLE(split_button, 188)
{
        const M3Item others[] = {
                { .label = "Send later", .icon = VULKUI_ICON_SCHEDULE },
                { .label = "Save the draft", .icon = VULKUI_ICON_SAVE }
        };
        static bool open = true;
        M3Button look = { .icon = VULKUI_ICON_SEND };

        // As wide as its text, and not as the page.
        VulkUIRect r = vulkui_next(&page, vulkui_dp(ui, 40));
        r.w = m3_split_button_width(ui, "Send", &look);

        // The first part returns true; the arrow changes
        // `open`.
        if (m3_split_button(ui, 1, r, "Send", &open, &look))
                puts("sent");

        // The menu goes next to the button, and closes
        // itself after a choice.
        if (m3_menu(ui, 2, r, others, 2, &open, nullptr) == 0)
                puts("later");
}

/* Floating action button
 * It goes to the corner of an area. A `.label` makes it an extended one, that
 * `.collapsed` hides while a list goes down. */
EXAMPLE(fab, 120)
{
        M3Fab look = { .label = "Write", .color = M3_PRIMARY };

        // It finds its own place in the area. Draw it
        // after the page, to be over it.
        if (m3_fab(ui, 1, area, VULKUI_ICON_EDIT, &look))
                puts("write");
}

/* Menu of a floating button
 * Returns the item that was clicked, or -1. */
EXAMPLE(fab_menu, 300)
{
        const M3Item items[] = {
                { .label = "Photo", .icon = VULKUI_ICON_PHOTO_CAMERA },
                { .label = "Note", .icon = VULKUI_ICON_EDIT_NOTE },
                { .label = "Reminder", .icon = VULKUI_ICON_ALARM }
        };
        static bool open = true;

        // The button itself opens and closes it.
        if (m3_fab_menu(ui, 1, area, VULKUI_ICON_ADD, items, 3, &open) >= 0)
                open = false;
}

/* Floating toolbar
 * Icons over the end of an area, at the bottom or on the right. */
EXAMPLE(toolbar, 104)
{
        static int tool = 1;
        M3Item tools[] = { { .icon = VULKUI_ICON_EDIT },
                           { .icon = VULKUI_ICON_STAR },
                           { .icon = VULKUI_ICON_SHARE },
                           { .icon = VULKUI_ICON_DELETE } };

        // The items are made again in each frame, so
        // only this one is on.
        tools[tool].on = true;

        int hit = m3_floating_toolbar(ui, 1, area, tools, 4,
                                       &(M3Toolbar){ .vibrant = true });
        if (hit >= 0)
                tool = hit;
}

/* GROUP Selection */

/* Checkbox, radio button and switch
 * They change the variable and return true. With `.row`, a tap anywhere on the
 * line counts. */
EXAMPLE(selection, 200)
{
        static bool wifi = true, notify = true;
        static int often = 0;
        VulkUIColor ink = vulkui_theme(ui)->on_surface;
        float side = vulkui_dp(ui, 48);

        // A checkbox at the start of the line, and its
        // text after it.
        VulkUIRect row = vulkui_next(&page, side);
        VulkUIRect box = { row.x, row.y, side, side };
        VulkUIRect text = { row.x + side, row.y, row.w - side, side };

        m3_checkbox(ui, 1, box, &wifi, &(M3Toggle){ .row = row });
        vulkui_label(ui, VULKUI_BODY_LARGE, text, VULKUI_LEFT, ink,
                     "Only on Wi-Fi", false);

        // A radio button is one of many, so the program
        // changes the variable.
        row = vulkui_next(&page, side);
        box.y = text.y = row.y;
        if (m3_radio_button(ui, 2, box, often == 0, &(M3Toggle){ .row = row }))
                often = 0;
        vulkui_label(ui, VULKUI_BODY_LARGE, text, VULKUI_LEFT, ink, "Every day",
                     false);

        // A switch goes at the end of the line, 52 dp
        // wide.
        row = vulkui_next(&page, side);
        box.w = vulkui_dp(ui, 52);
        box.x = row.x + row.w - box.w;
        box.y = row.y;
        vulkui_label(ui, VULKUI_BODY_LARGE, row, VULKUI_LEFT, ink,
                     "Notifications", false);
        m3_switch(ui, 3, box, &notify,
                  &(M3Toggle){ .icon = VULKUI_ICON_CHECK, .row = row });
}

/* Chips
 * To filter, suggest, do something, or show what was typed. */
EXAMPLE(chips, 64)
{
        const char *names[] = { "Unread", "Photos", "Nearby" };
        static bool on[3] = { true };
        VulkUIRow row = { page.x, page.y, vulkui_dp(ui, 32), vulkui_dp(ui, 8),
                          page.w };

        for (int i = 0; i < 3; ++i) {
                M3Chip look = { .style = M3_CHIP_FILTER, .on = on[i] };

                // It changes little by little when the
                // chip turns on or off: that is why it
                // needs the id.
                float w = m3_chip_width(ui, 1 + i, names[i], &look);

                if (m3_chip(ui, 1 + i, vulkui_next_in_row(&row, w), names[i],
                            &look))
                        on[i] = !on[i];
        }
}

/* Sliders
 * The value goes from 0 to 1. They may have steps, start in the middle, be
 * vertical, or choose a range. */
EXAMPLE(sliders, 196)
{
        static float volume = 0.6f, balance = 0.7f, from = 0.2f, to = 0.8f;
        float h = m3_slider_height(ui, nullptr);

        // With 4 stops between the ends.
        m3_slider(ui, 1, vulkui_next(&page, h), &volume,
                  &(M3Slider){ .steps = 4 });

        // Filled from the middle, for what goes to
        // either side of it.
        m3_slider(ui, 2, vulkui_next(&page, h), &balance,
                  &(M3Slider){ .centered = true });

        // Two handles, for a range.
        m3_range_slider(ui, 3, vulkui_next(&page, h), &from, &to, nullptr);
}

/* GROUP Text and dates */

/* Text fields
 * They change the text in place, and a tap opens the keyboard of the system. */
EXAMPLE(text_fields, 196)
{
        // The text is yours, and never gets longer than
        // its array.
        static char name[64] = "Ada", mail[64] = "ada@";

        M3TextField plain = { .label = "Name", .icon = VULKUI_ICON_PERSON };
        float h = m3_text_field_height(ui, page.w, &plain);

        m3_text_field(ui, 1, vulkui_next(&page, h), name, sizeof name, &plain);

        // The height includes the line under the field,
        // so ask for each one.
        M3TextField wrong = { .label = "Mail",
                              .outlined = true,
                              .error = true,
                              .supporting = "It is not complete" };

        h = m3_text_field_height(ui, page.w, &wrong);
        m3_text_field(ui, 2, vulkui_next(&page, h), mail, sizeof mail, &wrong);
}

/* Select
 * A field that opens a menu to choose one of a few texts. */
EXAMPLE(select, 100)
{
        const char *cities[] = { "Lisbon", "Luanda", "Recife" };
        static int city = 2;

        // It looks like a text field, and is as high as
        // one.
        M3TextField look = { .label = "City", .outlined = true };
        float h = m3_text_field_height(ui, page.w, &look);

        // It changes `city`, and returns true when it
        // does.
        m3_select(ui, 1, vulkui_next(&page, h), cities, 3, &city, &look);
}

/* Search
 * A bar that opens to search when it is tapped. While it returns true, draw what
 * was found in `results`. */
EXAMPLE(search, 88)
{
        static char text[64];
        static bool open;
        M3Search look = { .placeholder = "Search the messages",
                          .icon = VULKUI_ICON_SEARCH };
        VulkUIRect results;

        // Only call m3_search_end() if this returned
        // true.
        if (m3_search_begin(ui, 1, vulkui_next(&page, vulkui_dp(ui, 56)), text,
                            sizeof text, &open, &look, &results)) {
                vulkui_label(ui, VULKUI_BODY_LARGE, results, VULKUI_CENTER,
                             vulkui_theme(ui)->on_surface, "Nothing yet",
                             false);
                m3_search_end(ui);
        }
}

/* Calendar
 * On the page or in a dialog, for a day or a range, with the texts in any
 * language. */
EXAMPLE(date_picker, 544)
{
        static M3Date date = { 2025, 8, 17 };

        // The library does not look at the clock: say
        // which day is today.
        M3DatePicker look = { .today = { 2025, 8, 21 } };

        // True when another day is chosen.
        if (m3_date_picker(ui, 1, vulkui_next(&page, vulkui_dp(ui, 512)), &date,
                           &look))
                printf("%d-%d-%d\n", date.year, date.month, date.day);
}

/* Clock
 * In a dialog the variable only changes with `M3_CONFIRMED`. */
EXAMPLE(time_dialog, 600)
{
        static M3Time alarm = { 10, 20 };
        static bool asking = true;

        VulkUIRect r = vulkui_next(&page, vulkui_dp(ui, 40));
        r.w = m3_button_width(ui, "Alarm", nullptr);
        if (m3_button(ui, 2, r, "Alarm", nullptr))
                asking = true;

        // Any answer closes it: the program just stops
        // drawing it.
        if (asking && m3_time_dialog(ui, 1, &alarm, nullptr) != M3_WAITING)
                asking = false;
}

/* GROUP Containers */

/* Cards
 * Only the box: draw what goes in it afterwards. For one that grows with its
 * contents, see `vulkui_card_begin()`. */
EXAMPLE(cards, 128)
{
        const char *names[] = { "Filled", "Elevated", "Outlined" };
        VulkUIRect line = vulkui_next(&page, vulkui_dp(ui, 96));

        for (int i = 0; i < 3; ++i) {
                // Part i of 3 of the line, with 8 dp
                // between them.
                VulkUIRect r = vulkui_split(line, i, 3, vulkui_dp(ui, 8));

                m3_card(ui, 1 + i, r, &(M3Card){ .style = (M3CardStyle)i });
                vulkui_label(ui, VULKUI_TITLE_SMALL, r, VULKUI_CENTER,
                             vulkui_theme(ui)->on_surface, names[i], false);
        }
}

/* Lists
 * With `.index` and `.count` the items are apart, and the first and the last one
 * have rounder corners. */
EXAMPLE(lists, 180)
{
        const struct {
                const char *avatar, *title, *text;
        } mails[] = { { "A", "Brunch this weekend",
                        "I'll be in the neighborhood" },
                      { "M", "Birthday gift", "Have any ideas about it?" } };

        // The items are lighter than what is behind
        // them, and close together.
        vulkui_draw_rect(ui, area, 0, vulkui_theme(ui)->surface_container);
        page.gap = vulkui_dp(ui, 2);

        for (int i = 0; i < 2; ++i) {
                M3ListItem look = { .supporting = mails[i].text,
                                    .avatar = mails[i].avatar,
                                    .trailing = "3 min",
                                    .index = i,
                                    .count = 2 };

                // The height depends on how many lines
                // the texts need.
                float h = m3_list_item_height(ui, page.w, mails[i].title,
                                              &look);

                if (m3_list_item(ui, 1 + i, vulkui_next(&page, h),
                                 mails[i].title, &look))
                        printf("opened %s\n", mails[i].title);
        }
}

/* Carousel
 * Items that change their size as they move. Only the ones that are seen are
 * drawn; never leave the loop before its end. */
EXAMPLE(carousel, 192)
{
        const VulkUITheme *t = vulkui_theme(ui);
        const VulkUIIcon icons[] = { VULKUI_ICON_FLIGHT, VULKUI_ICON_EXPLORE,
                                     VULKUI_ICON_WORK };
        const VulkUIColor colors[] = { t->primary_container,
                                       t->secondary_container,
                                       t->tertiary_container };
        float size = vulkui_dp(ui, 24);
        VulkUIRect r = vulkui_next(&page, vulkui_dp(ui, 160));
        M3Slides s = m3_carousel(ui, 1, r, 9, nullptr);

        // s.i is the item. s.whole is all of it, for a
        // picture that does not shrink, and s.seen the
        // part that shows, for what has to be inside.
        while (m3_next_slide(ui, &s)) {
                vulkui_draw_rect(ui, s.whole, 0, colors[s.i % 3]);
                vulkui_icon(ui, icons[s.i % 3],
                            vulkui_middle(s.seen, size, size), t->on_surface);
        }
}

/* Menu
 * Next to an anchor, for as long as the variable is true. */
EXAMPLE(menu, 236)
{
        const M3Item items[] = { { .label = "Edit", .icon = VULKUI_ICON_EDIT },
                                 { .label = "Share",
                                   .icon = VULKUI_ICON_SHARE },
                                 { .label = "Delete",
                                   .icon = VULKUI_ICON_DELETE,
                                   .divider = true } };
        static bool open = true;

        // The button that opens it is also where it
        // goes.
        VulkUIRect r = vulkui_next(&page, vulkui_dp(ui, 40));
        r.w = r.h;
        if (m3_icon_button(ui, 1, r, VULKUI_ICON_MORE_VERT, nullptr))
                open = true;

        // It returns the item, or -1. A choice or a tap
        // outside closes it.
        if (m3_menu(ui, 2, r, items, 3, &open,
                    &(M3Menu){ .expressive = true }) == 2)
                puts("deleted");
}

/* Dialog
 * Stop showing it after any answer but `M3_WAITING`. For your own contents, see
 * `vulkui_modal_begin()`. */
EXAMPLE(alert, 340)
{
        static bool asking = true;

        VulkUIRect r = vulkui_next(&page, vulkui_dp(ui, 40));
        r.w = m3_button_width(ui, "Delete", nullptr);
        if (m3_button(ui, 2, r, "Delete", nullptr))
                asking = true;

        if (asking) {
                M3Alert look = { .icon = VULKUI_ICON_DELETE,
                                 .title = "Delete the album?",
                                 .text = "The photos stay in the library.",
                                 .confirm = "Delete",
                                 .dismiss = "Cancel" };
                M3Answer answer = m3_alert(ui, 1, &look);

                if (answer == M3_CONFIRMED)
                        puts("deleted");

                // A tap outside and the back button are
                // answers too.
                asking = answer == M3_WAITING;
        }
}

/* GROUP Navigation */

/* App bar
 * Four sizes. The large ones shrink with the list under them, and the small ones
 * may leave. */
EXAMPLE(app_bar, 72)
{
        const M3Item actions[] = { { .icon = VULKUI_ICON_SEARCH },
                                   { .icon = VULKUI_ICON_MORE_VERT } };
        M3AppBar look = { .icon = VULKUI_ICON_MENU,
                          .actions = actions,
                          .n = 2 };

        // It returns the action, M3_NAVIGATION for the
        // icon on the left, or -1.
        if (m3_app_bar(ui, 1, area, "Inbox", &look) == M3_NAVIGATION)
                puts("menu");
}

/* Navigation bar
 * At the bottom of an area. On wide windows, use the rail or the drawer. */
EXAMPLE(navigation_bar, 88)
{
        const M3Item places[] = {
                { .label = "Mail", .icon = VULKUI_ICON_MAIL, .badge = "3" },
                { .label = "Chat", .icon = VULKUI_ICON_CHAT },
                { .label = "Explore", .icon = VULKUI_ICON_EXPLORE }
        };
        static int place;

        // It shows where the program is, and returns
        // where to go, or -1.
        int hit = m3_navigation_bar(ui, 1, area, places, 3, place, nullptr);
        if (hit >= 0)
                place = hit;
}

/* Tabs and pages
 * The line under the tabs follows the finger that changes the page. */
EXAMPLE(tabs, 184)
{
        const M3Item names[] = { { .label = "Overview" },
                                 { .label = "Details" },
                                 { .label = "Reviews" } };
        static int current;

        // Where the pages are, as 0.5 between the first
        // two. The tabs need it to follow the finger. 2
        // is the id of the pager.
        float position = vulkui_pager_position(ui, 2);
        M3Tabs look = { .position = &position };

        // A tap on a tab changes the page...
        float h = m3_tabs_height(ui, names, 3, &look);
        int hit =
                m3_tabs(ui, 1, vulkui_next(&page, h), names, 3, current, &look);
        if (hit >= 0)
                current = hit;

        // ... and so does a finger on the pages. Only
        // the ones that are seen come out of the loop.
        VulkUIRect r = vulkui_next(&page, vulkui_dp(ui, 88));
        VulkUIPages pages = vulkui_pager(ui, 2, r, 3, &current);

        while (vulkui_next_page(ui, &pages))
                vulkui_label(ui, VULKUI_BODY_LARGE, pages.area, VULKUI_CENTER,
                             vulkui_theme(ui)->on_surface, names[pages.i].label,
                             false);
}

/* GROUP Feedback */

/* Progress
 * Lines and circles, wavy or not. `M3_INDETERMINATE` is for when nobody knows
 * how long it takes. */
EXAMPLE(progress, 120)
{
        // From 0 to 1: this is at 60%.
        m3_linear_progress(ui, 1, vulkui_next(&page, vulkui_dp(ui, 12)), 0.6f,
                           &(M3Progress){ .wavy = true });

        // Two that know how much is done, and two that
        // only turn.
        VulkUIRect line = vulkui_next(&page, vulkui_dp(ui, 48));

        for (int i = 0; i < 4; ++i)
                m3_circular_progress(ui, 2 + i, vulkui_split(line, i, 4, 0),
                                     i < 2 ? 0.7f : M3_INDETERMINATE,
                                     &(M3Progress){ .wavy = i % 2 == 1 });
}

/* Loading
 * For short waits: a shape that becomes another. */
EXAMPLE(loading, 80)
{
        VulkUIRect line = vulkui_next(&page, vulkui_dp(ui, 48));

        // The last parameter puts it in a circle, to be
        // over other things.
        m3_loading(ui, 1, vulkui_split(line, 0, 2, 0), M3_INDETERMINATE, false);
        m3_loading(ui, 2, vulkui_split(line, 1, 2, 0), M3_INDETERMINATE, true);
}

/* Snackbar
 * A message at the bottom that leaves by itself. */
EXAMPLE(snackbar, 136)
{
        static bool archived = true;

        VulkUIRect r = vulkui_next(&page, vulkui_dp(ui, 40));
        r.w = m3_button_width(ui, "Archive", nullptr);
        if (m3_button(ui, 2, r, "Archive", nullptr))
                archived = true;

        // M3_WAITING while it is there. Then,
        // M3_CONFIRMED if "Undo" was clicked, or
        // M3_DISMISSED if the time ended.
        if (archived &&
            m3_snackbar(ui, 1, area, "The message was archived",
                        &(M3Snackbar){ .action = "Undo" }) != M3_WAITING)
                archived = false;
}

/* Badges
 * A dot, or a short text, on the corner of an icon. */
EXAMPLE(badges, 64)
{
        const VulkUIIcon icons[] = { VULKUI_ICON_MAIL, VULKUI_ICON_CHAT,
                                     VULKUI_ICON_NOTIFICATIONS };
        const char *texts[] = { "", "3", "99+" };
        VulkUIRect line = vulkui_next(&page, vulkui_dp(ui, 32));
        float size = vulkui_dp(ui, 24);

        for (int i = 0; i < 3; ++i) {
                VulkUIRect r = vulkui_split(line, i, 3, 0);

                r = vulkui_middle(r, size, size);

                vulkui_icon(ui, icons[i], r,
                            vulkui_theme(ui)->on_surface_variant);

                // After the icon, and with its
                // rectangle.
                m3_badge(ui, r, texts[i]);
        }
}

/* GROUP Style */

/* Shapes
 * The 35 of Material 3 Expressive. `t` is how far one is from becoming the
 * other. */
EXAMPLE(shapes, 292)
{
        const VulkUITheme *t = vulkui_theme(ui);
        const VulkUIColor colors[] = { t->primary, t->secondary, t->tertiary };

        // The side that makes 7 of them fill the width.
        float gap = vulkui_dp(ui, 8);
        float side = (page.w - 6 * gap) / 7;
        VulkUIRow row = { page.x, page.y, side, gap };

        for (int i = 0; i < VULKUI_SHAPE_COUNT; ++i) {
                // Every 7, another line under the last
                // one.
                if (i > 0 && i % 7 == 0)
                        row = (VulkUIRow){ page.x, row.y + side + gap, side,
                                           gap };

                // From one shape to the same one, so
                // nothing changes. After them, t and the
                // angle.
                VulkUIShape shape = (VulkUIShape)i;

                vulkui_draw_shape(ui, vulkui_next_in_row(&row, side), shape,
                                  shape, 0, 0, colors[i % 3]);
        }
}

/* Type scale
 * The 15 styles of Material 3; `vulkui_set_text_style()` changes them. */
EXAMPLE(type_scale, 300)
{
        const struct {
                VulkUIFont font;
                const char *name;
        } styles[] = { { VULKUI_DISPLAY_SMALL, "Display small" },
                       { VULKUI_HEADLINE_SMALL, "Headline small" },
                       { VULKUI_TITLE_LARGE, "Title large" },
                       { VULKUI_TITLE_MEDIUM, "Title medium" },
                       { VULKUI_BODY_LARGE, "Body large" },
                       { VULKUI_LABEL_LARGE, "Label large" } };

        for (int i = 0; i < 6; ++i) {
                // Each line is as high as its font asks
                // for.
                float h = vulkui_line_height(ui, styles[i].font);

                vulkui_label(ui, styles[i].font, vulkui_next(&page, h),
                             VULKUI_LEFT, vulkui_theme(ui)->on_surface,
                             styles[i].name, false);
        }
}

/* Colors
 * A whole theme from a single color, light or dark, in the styles of Material
 * You. */
EXAMPLE(colors, 168)
{
        // Red, green and blue, as 0xRRGGBB.
        const uint32_t seeds[] = { 0xE0402A, 0x2E7D32, 0x1565C0 };

        page.gap = vulkui_dp(ui, 8);
        for (int i = 0; i < 3; ++i) {
                // As light or dark as the theme in use.
                // To use this one, call
                // vulkui_set_theme().
                VulkUITheme t = vulkui_theme_from_color(vulkui_theme(ui)->dark,
                                                        seeds[i],
                                                        VULKUI_TONAL_SPOT);
                const VulkUIColor roles[] = {
                        t.primary,   t.primary_container,
                        t.secondary, t.secondary_container,
                        t.tertiary,  t.tertiary_container
                };
                VulkUIRect line = vulkui_next(&page, vulkui_dp(ui, 40));

                for (int j = 0; j < 6; ++j)
                        vulkui_draw_rect(ui, vulkui_split(line, j, 6, page.gap),
                                         vulkui_dp(ui, 12), roles[j]);
        }
}
