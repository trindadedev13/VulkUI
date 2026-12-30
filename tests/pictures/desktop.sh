#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# desktop.sh COMMAND...: runs it in a desktop of Linux (Xfce) without a screen.
set -u
export XDG_CONFIG_HOME=$(mktemp -d) XDG_CURRENT_DESKTOP=XFCE
exec xvfb-run -a -s "-screen 0 1280x900x24" dbus-run-session bash -c '
        xfsettingsd &
        xfwm4 --compositor=on &
        xfce4-panel &
        xfdesktop &
        for _ in $(seq 100); do
                [ "$(xprop -root _NET_CLIENT_LIST_STACKING 2> /dev/null |
                        grep -o 0x | wc -l)" -ge 2 ] && break
                sleep 0.2
        done
        sleep 2
        "$@"' - "$@"
