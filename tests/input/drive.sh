#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# drive.sh LOG COMMAND...: does what input_test asks for in LOG (see main.c), with
# COMMAND and what comes after "do".
set -u
log=$1
shift
done=0 idle=0
while [ $idle -lt 100 ]; do # 20 seconds without news
        news=$(tr -d '\r' < "$log" 2> /dev/null | grep -aE '^(do|FAIL|end)( |$)' | sed -n "$((done + 1))p")
        case $news in
        "do "*)
                echo "$news"
                read -ra words <<< "${news#do }"
                [ "${words[0]}" = type ] && words=(type "${news#do type }")
                "$@" "${words[@]}" || exit 1
                done=$((done + 1)) idle=0
                ;;
        end)
                grep -a '^ok' "$log"
                echo "all of it works"
                exit 0
                ;;
        FAIL*) break ;;
        *)
                idle=$((idle + 1))
                sleep 0.2
                ;;
        esac
done
cat "$log"
echo "FAIL ${news:-nothing came after this}"
exit 1
