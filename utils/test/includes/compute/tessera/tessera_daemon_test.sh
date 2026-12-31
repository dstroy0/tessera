#!/usr/bin/env bash
# tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The start and the stop of the daemon, on Linux and macOS. The daemon refuses words that it does not know, a folder
# that it cannot make and a history that does not verify. A second daemon leaves the lock and the endpoint of the first
# as they are. A child tessera_run runs no command for a parent that does not name it. The run's daemon hears SIGTERM,
# admits no new job, and ends once the job that it holds ends. This test thus comes last.
#
# The words: the daemon, tessera_run, tessera_burn, the folder of the run's daemon, its pid, and a folder for this test
set -u

DAEMON="$1"
RUN="$2"
BURN="$3"
STATE="$4"
HELD_PID="$5"
SCRATCH="$6"
rm -rf "$SCRATCH"
mkdir -p "$SCRATCH/records"
export TESSERA_RUN_RECORDS="$SCRATCH/records"
CHECKS=0
FAILED=0

check()
{
    CHECKS=$((CHECKS + 1))
    if [ "$2" -eq 0 ]; then
        echo "  ok   $1"
    else
        echo "  FAILED: $1"
        FAILED=$((FAILED + 1))
    fi
}

# the daemon with the words after the first two ends with the code $1 and says $2
ends()
{
    local code="$1" said="$2" status
    shift 2
    timeout 20 "$DAEMON" "$@" > "$SCRATCH/said.txt" 2>&1
    status=$?
    [ "$status" -eq "$code" ] && { [ -z "$said" ] || grep -q "$said" "$SCRATCH/said.txt"; } && return 0
    echo "  ended $status and said: $(cat "$SCRATCH/said.txt")"
    return 1
}

ends 2 "idle <microseconds" && ends 2 "idle <microseconds" --service && ends 2 "" --idle 5 --folder x \
    && ends 2 "" --wait 5 --state x && ends 2 "" --idle 5x --state x && ends 2 "" --idle 5 --state ""
check "words that the daemon does not know give its usage" $?

touch "$SCRATCH/file"
ends 1 "no state directory" --idle 5 --state "$SCRATCH/file/state"
check "a state folder that it cannot make ends it" $?

mkdir -p "$SCRATCH/broken"
echo "not a history" > "$SCRATCH/broken/history"
ends 1 "could not be read" --idle never --state "$SCRATCH/broken"
check "a history that does not verify ends it" $?

ends 0 "" --idle 5 --state "$STATE"
check "a second daemon on the same folder finds the lock taken, and ends with no error" $?

ends 1 "another daemon already answers" --idle 5 --state "$SCRATCH/second"
check "a second daemon on another folder leaves the endpoint to the first" $?

# The processor time of the run's daemon in ticks, a hundred a second. Linux gives it in /proc, and the check is for Linux
# alone. A daemon with no job sleeps. A wait that returns at once makes it use a whole processor
ticks()
{
    awk '{ print $14 + $15 }' "/proc/$HELD_PID/stat"
}
if [ -r "/proc/$HELD_PID/stat" ]; then
    BEFORE="$(ticks)"
    sleep 2
    SPENT=$(($(ticks) - BEFORE))
    [ "$SPENT" -lt 20 ]
    check "a daemon with no job sleeps ($SPENT ticks of 200)" $?
fi

"$RUN" --processors > "$SCRATCH/usage.txt" 2>&1
[ $? -eq 125 ] && grep -q "processors <count>" "$SCRATCH/usage.txt"
check "words that tessera_run does not know give its usage" $?

# a record of a parent holds its state, the pid that it launched, the pid of its child, and its keepalive
echo "launched 1 child 1 keepalive 1" > "$SCRATCH/other.parent"
"$RUN" --parent "$SCRATCH/other" --name other -- touch "$SCRATCH/other.ran" > "$SCRATCH/other.txt" 2>&1
[ $? -eq 125 ] && [ ! -e "$SCRATCH/other.ran" ] && grep -q "not this process" "$SCRATCH/other.log"
check "a child that its parent's record does not name runs nothing" $?

echo "launching 1 keepalive 1" > "$SCRATCH/silent.parent"
TESSERA_RUN_SILENT_MS=500 "$RUN" --parent "$SCRATCH/silent" --name silent -- touch "$SCRATCH/silent.ran" \
    > "$SCRATCH/silent.txt" 2>&1
[ $? -eq 124 ] && [ ! -e "$SCRATCH/silent.ran" ] && grep -q "did not record this pid" "$SCRATCH/silent.log"
check "a child that its parent never confirms runs nothing" $?

"$RUN" --processors 1 --name last -- "$BURN" 1 3000 6 > "$SCRATCH/last.txt" 2>&1 &
LAST=$!
sleep 1
kill -TERM "$HELD_PID"
sleep 0.5
"$RUN" --processors 1 --name late -- touch "$SCRATCH/late.ran" > "$SCRATCH/late.txt" 2>&1
[ $? -eq 125 ] && [ ! -e "$SCRATCH/late.ran" ]
check "the daemon asked to stop admits no new job" $?
wait "$LAST"
STATUS=$?
[ "$STATUS" -eq 6 ] && grep -q "released after" "$SCRATCH/last.txt"
check "the job that it holds runs to its end (exit $STATUS)" $?

echo "  tessera daemon test: $CHECKS checks, $FAILED failed"
[ "$FAILED" -eq 0 ]
