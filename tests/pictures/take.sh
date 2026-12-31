#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# take.sh LOG FOLDER COMMAND...: a picture of each thing that is shown by a program
# that goes through all of itself: see view.h. It says them in LOG, and COMMAND
# writes what is on the screen in the .png that is added to it. With $TOUR_TAKEN,
# the same for both, the program waits for each picture.
set -u
log=$1 out=$2
shift 2
mkdir -p "$out"
taken=0 idle=0
current() { grep -a -o '^view [0-9][0-9]-[0-9a-z-]*\|^view end' "$log" 2> /dev/null | tail -n 1; }
while [ $idle -lt 300 ]; do # a minute without news
        view=$(current)
        if [ -z "$view" ] || [ "$view" = "${last-}" ]; then
                idle=$((idle + 1))
                sleep 0.2
                continue
        fi
        if [ "$view" = "view end" ]; then
                echo "$taken pictures"
                exit 0
        fi
        idle=0
        last=$view
        name=${view#view }
        if ! "$@" "$out/$name.png" || [ ! -s "$out/$name.png" ]; then
                echo "FAIL there is no picture of $name"
                exit 1
        fi
        if [ "$(current)" != "$view" ]; then
                echo "FAIL $name was gone before its picture"
                exit 1
        fi
        echo "ok $name"
        if [ -n "${TOUR_TAKEN-}" ]; then
                echo "$view" > "$TOUR_TAKEN"
        fi
        taken=$((taken + 1))
done
echo "FAIL it stopped after ${last-nothing}"
exit 1
