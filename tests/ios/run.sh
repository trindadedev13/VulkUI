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
        for _ in $(seq 100); do
                if [ "$(grep -c -- "$text" "$log")" -ge "$times" ]; then
                        echo "ok $text"
                        return
                fi
                sleep 0.2
        done
        echo "FAIL $text"
        bad=1
}

picture() {
        $sim io booted screenshot "$out/$1.png" > /dev/null 2>&1
}

$sim ui booted appearance light
$sim install booted "$build/ios_test.app" || exit 1
$sim launch --stdout="$PWD/$log" --stderr="$PWD/$log" booted dev.trindade.vulkui.test || exit 1

see "screen .* top [1-9].* bottom [1-9].* light"
see "tapped"
see "scrolled"
see "keyboard open"
see "typed all"
picture keyboard
see "keyboard closed"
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
sleep 1
picture back
# with the screen on, nothing may have gone wrong
if grep -iE "failed|error" "$log"; then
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
