#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The finger and the keys of Android, for drive.sh. Needs adb.
set -eu
what=$1
shift
case $what in
tap) adb shell input tap "$2" "$3" ;;
drag | move) adb shell input swipe "$2" "$3" "$4" "$5" 600 ;; # the next tap looks for it there
type)
        # what is typed before the keyboard is there may be lost, and in a phone that
        # was just turned on it takes seconds
        for _ in {1..40}; do
                adb logcat -d -s ImeTracker | grep onShown > /dev/null && break
                sleep 0.5
        done
        adb shell input text "${1// /%s}"
        ;;
key)
        case $1 in
        backspace) adb shell input keyevent KEYCODE_DEL ;;
        done) adb shell input keyevent KEYCODE_BACK ;; # closes the keyboard
        left) adb shell input keyevent KEYCODE_DPAD_LEFT ;;
        esac
        ;;
esac < /dev/null
