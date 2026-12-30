#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Waits until the phone has nothing to do: for some minutes after it is turned on, or
# after a program is installed, it is so busy that touches and keys are late or
# lost. Goes on after two minutes anyway. Needs adb.
set -eu
calm=0 before=0 idle_before=0
for ((i = 0; i < 60; ++i)); do
        read -r all idle < <(adb shell cat /proc/stat < /dev/null |
                awk '$1 == "cpu" { for (k = 2; k <= 9; ++k) s += $k; print s, $5 }')
        if [ "$before" -gt 0 ] && [ $((all - before)) -gt 0 ]; then
                free=$((100 * (idle - idle_before) / (all - before)))
                [ $free -ge 70 ] && calm=$((calm + 1)) || calm=0
                [ $calm -ge 3 ] && break
        fi
        before=$all idle_before=$idle
        sleep 2
done
echo "the phone is ${free:-0}% free after $((i * 2)) seconds"
