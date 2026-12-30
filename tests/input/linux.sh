#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The mouse and the keyboard of X11, for drive.sh. Needs xdotool
# and xwininfo.
set -eu
export LC_ALL=C.UTF-8 # for the accents
place() { xwininfo -id "$window" | awk '/Absolute/ { print $NF }' | xargs; }
move() { # WINDOW X Y, inside of it
        window=$(xdotool search --name "^$1\$" | tail -n 1)
        xdotool mousemove --window "$window" "$2" "$3" sleep 0.1
}
what=$1
shift
case $what in
tap)
        move "$@"
        xdotool mousedown 1 sleep 0.1 mouseup 1
        ;;
drag | move)
        move "$@"
        before=$(place)
        xdotool mousedown 1 sleep 0.1
        for i in $(seq 10); do
                xdotool mousemove_relative --sync -- \
                        $((($4 - $2) * i / 10 - ($4 - $2) * (i - 1) / 10)) \
                        $((($5 - $3) * i / 10 - ($5 - $3) * (i - 1) / 10)) sleep 0.03
        done
        xdotool sleep 0.1 mouseup 1
        if [ "$what" = move ]; then
                read -r x y <<< "$before"
                [ "$(place)" = "$((x + $4 - $2)) $((y + $5 - $3))" ] ||
                        (echo "FAIL it went from $before to $(place)"; exit 1)
        fi
        ;;
scroll)
        move "$@"
        xdotool click --repeat "$4" --delay 50 5
        ;;
type) xdotool type --delay 60 -- "$1" ;;
key)
        case $1 in
        backspace) xdotool key BackSpace ;;
        done) xdotool key Return ;;
        left) xdotool key Left ;;
        esac
        ;;
esac
