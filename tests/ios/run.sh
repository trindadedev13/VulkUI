#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# run.sh BUILD OUTPUT: runs ios_test.app, and the gallery if it is there, in the
# simulator that is on, and puts pictures of the screen in OUTPUT.
set -u
build=$1 out=$2
sim="xcrun simctl"
bad=0
mkdir -p "$out"
log=$out/log.txt
: > "$log"

# waits until the program says it, more times than before
see() {
        local text=$1 times=${2:-1}
        for _ in $(seq 300); do # a busy simulator may need a minute
                if [ "$(grep -c -- "$text" "$log")" -ge "$times" ]; then
                        echo "ok $text"
                        return
                fi
                sleep 0.2
        done
        echo "FAIL $text"
        bad=1
        stuck
}

# what the program does when it does not answer, the first time
stuck() {
        [ -z "${asked-}" ] || return
        asked=1
        picture stuck
        sudo sample "$pid" 1 -mayDie -file "$PWD/$out/stuck.txt" > /dev/null 2>&1
        sed -n '/^Call graph/,/^Total number/p' "$out/stuck.txt"
        echo "what it had said:"
        grep -v $'^\\[mvk\\|^\t' "$log"
}

picture() {
        $sim io booted screenshot "$out/$1.png" > /dev/null 2>&1
}

$sim ui booted appearance light
$sim install booted "$build/ios_test.app" || exit 1
pid=$($sim launch --stdout="$PWD/$log" --stderr="$PWD/$log" booted dev.trindade.vulkui.test) ||
        exit 1
pid=${pid##* }

see "screen .* top [1-9].* bottom [1-9].* light"
see "tapped"
see "scrolled"
see "keyboard open"
see "typed all"
picture keyboard
see "keyboard closed"

see "window opened"
see "window open "
picture window
see "window lifted"
picture window-keyboard
see "window typed all"
see "window done"
# where it was each time: x, y, width and height
awk '
        $1 == "window" && NF == 6 { for (i = 3; i < 7; ++i) at[$2, i - 2] = $i }
        function check(what, ok) {
                print (ok ? "ok" : "FAIL"), what
                bad += !ok
        }
        function is(what, x, y, w, h) {
                return at[what, 1] == x && at[what, 2] == y && at[what, 3] == w &&
                       at[what, 4] == h
        }
        END {
                check("the window opens in its place", is("open", 40, 300, 160, 150))
                check("a finger moves the window", is("dragged", 100, 340, 160, 150))
                check("it changes its size, and stays on the screen",
                      at["moved", 3] == 240 && at["moved", 4] == 160 &&
                      at["moved", 1] > 100 && at["moved", 1] < 300 &&
                      at["moved", 2] > 340 && at["moved", 2] < 900)
                check("the keyboard does not cover it",
                      at["lifted", 2] < at["moved", 2] - 100)
                check("and it comes back", at["back", 2] == at["moved", 2] &&
                      at["back", 1] == at["moved", 1])
                exit bad > 0
        }' "$log" || bad=1
if [ "$(grep -c "window tapped" "$log")" != 1 ]; then
        echo "FAIL the window was not tapped once"
        bad=1
fi
picture test

$sim ui booted appearance dark
see "screen .* dark"
sleep 1
picture dark

# another program in front of it, and then it again, still running
$sim launch booted com.apple.Preferences > /dev/null
see "leaving"
sleep 1
$sim ui booted appearance light
$sim launch booted dev.trindade.vulkui.test
see "screen .* light" 2
see "window closed"
sleep 1
picture back
# with the screen on, nothing may have gone wrong
if grep -iE "failed|error|FAIL" "$log"; then
        echo "FAIL errors in the log"
        bad=1
fi

if [ -d "$build/gallery.app" ]; then
        $sim install booted "$build/gallery.app"
        $sim launch booted dev.trindade.vulkui.gallery
        sleep 4
        picture gallery
fi
cat "$log"
exit $bad
