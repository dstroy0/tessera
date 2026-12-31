#!/usr/bin/env bash
# tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# The helper tessera_nvml of the daemon of Linux, against a stand-in of NVML and against no library. Then a daemon with
# the stand-in: its helper holds none of the daemon's files and sockets, and one that died starts anew.
#
# The first word is the folder of the four programs, and the second is the folder of the stand-in. The third is the
# endpoint, which no daemon has yet, and the last is a folder of the test
set -u

PROGRAMS="$1"
STAND_IN="$2"
ENDPOINT="$3"
SCRATCH="$4"
FAILED=0
mkdir -p "$SCRATCH/none" "$SCRATCH/state"
check()
{
    if [ "$2" -eq 0 ]; then
        echo "  ok   $1"
    else
        echo "  FAILED: $1"
        FAILED=1
    fi
}

LD_LIBRARY_PATH="$STAND_IN" "$PROGRAMS/tessera_nvml_test" stand_in
check "the measure through the helper" $?
# the driver of a machine that has one is not in this folder, and the loader finds it all the same
if ! ldconfig -p 2> /dev/null | grep -q 'libnvidia-ml.so.1'; then
    LD_LIBRARY_PATH="$SCRATCH/none" "$PROGRAMS/tessera_nvml_test" absent
    check "the measure with no library" $?
fi

# the helper of the daemon whose pid is DAEMON_PID, or no word
helper_of_daemon()
{
    local stat
    for stat in /proc/[0-9]*/stat; do
        # the parent is the second field after the name, which the last bracket ends
        [ "$(sed 's/.*) //' "$stat" 2> /dev/null | cut -d' ' -f2)" = "$DAEMON_PID" ] || continue
        basename "$(dirname "$stat")"
        return 0
    done
}
# The open files of the process $1. A file that this shell got from its own starter goes to each program under it, and it
# does not count
descriptors_of()
{
    local entry number
    for entry in "/proc/$1/fd"/*; do
        number="$(basename "$entry")"
        [ "$number" -gt 2 ] && [ "$(readlink "$entry")" = "$(readlink "/proc/$$/fd/$number")" ] && continue
        echo "$number"
    done | sort -n | tr '\n' ' '
}

LD_LIBRARY_PATH="$STAND_IN" "$PROGRAMS/tessera_daemon" --idle never --state "$SCRATCH/state" > "$SCRATCH/daemon.log" 2>&1 &
DAEMON_PID=$!
trap 'kill "$DAEMON_PID" 2> /dev/null' EXIT
TRIES=0
STATUS=125
while [ "$STATUS" -eq 125 ] && [ "$TRIES" -lt 50 ]; do
    sleep 0.1
    TRIES=$((TRIES + 1))
    "$PROGRAMS/tessera_run" --processors 1 --name nvml -- true > "$SCRATCH/run.log" 2>&1
    STATUS=$?
done
[ "$STATUS" -eq 0 ]
check "a daemon with a helper runs a job" $?
FIRST="$(helper_of_daemon)"
[ -n "$FIRST" ]
check "the daemon has a helper" $?
OPEN="$(descriptors_of "$FIRST")"
[ "$OPEN" = "0 1 2 " ]
check "the helper has its input, its output and its errors alone ($OPEN)" $?
kill -KILL "$FIRST" 2> /dev/null
"$PROGRAMS/tessera_run" --processors 1 --name nvml -- true > "$SCRATCH/run.log" 2>&1
check "a job runs after the helper died" $?
SECOND="$(helper_of_daemon)"
[ -n "$SECOND" ] && [ "$SECOND" != "$FIRST" ]
check "the daemon has a new helper" $?
OPEN="$(descriptors_of "$SECOND")"
[ "$OPEN" = "0 1 2 " ]
check "a helper that starts beside a client has none of its sockets ($OPEN)" $?
kill -KILL "$DAEMON_PID"
wait "$DAEMON_PID" 2> /dev/null
TRIES=0
while [ -d "/proc/$SECOND" ] && [ "$TRIES" -lt 50 ]; do
    sleep 0.1
    TRIES=$((TRIES + 1))
done
[ ! -d "/proc/$SECOND" ]
check "the helper ends where its daemon dies" $?
[ "$FAILED" -eq 0 ] || cat "$SCRATCH/daemon.log" "$SCRATCH/run.log"
rm -f "$ENDPOINT"
exit "$FAILED"
