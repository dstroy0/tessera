#!/usr/bin/env bash
# tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The crash of a command and the crash of the daemon, on Linux and macOS. A command that ends by a signal leaves the
# recorded peak of its job as it was. A daemon that starts after another died gives no processor out while the job that
# holds it still runs. The test starts daemons of its own, and no other daemon may hold the endpoint of the run.
#
# The words: the daemon, tessera_run, tessera_burn, the endpoint, and a folder for this test
set -u

DAEMON="$1"
RUN="$2"
BURN="$3"
ENDPOINT="$4"
SCRATCH="$5"
rm -rf "$SCRATCH"
mkdir -p "$SCRATCH/records" "$SCRATCH/state"
export TESSERA_RUN_RECORDS="$SCRATCH/records"
CHECKS=0
FAILED=0
DAEMON_PID=""
trap '[ -z "$DAEMON_PID" ] || kill "$DAEMON_PID" 2> /dev/null' EXIT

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

# the daemon started, and its endpoint waited for: a job that needs nothing gets through
started()
{
    "$DAEMON" --idle never --state "$SCRATCH/state" >> "$SCRATCH/daemon.log" 2>&1 &
    DAEMON_PID=$!
    local tries=0
    while [ "$tries" -lt 100 ]; do
        kill -0 "$DAEMON_PID" 2> /dev/null && [ -S "$ENDPOINT" ] && return 0
        sleep 0.1
        tries=$((tries + 1))
    done
    return 1
}

# the thousandths of a processor that the job of the log $1 got as its reservation, or 0 where it got none
reserved()
{
    local text
    text="$(sed -n 's/.* s, \([0-9]*\)\.\([0-9][0-9][0-9]\) of [0-9]* processors reserved.*/\1\2/p' "$1" | head -1)"
    echo $((10#${text:-0}))
}

# ---- the peak of a command that crashed ----

# One command line with three ends, which the file mode names. The signum of a job comes from its command line, and the
# three runs are thus one job to the daemon
printf '%s\n' '#!/usr/bin/env bash' 'mode="$(cat "$1/mode")"' \
    '[ "$mode" = whole ] && exec "$2" 2 2600 0' \
    '[ "$mode" = crash ] && { sleep 1.3; kill -SEGV $$; }' 'exit 0' > "$SCRATCH/step.sh"
step()
{
    echo "$1" > "$SCRATCH/mode"
    "$RUN" --processors 1 --name step -- bash "$SCRATCH/step.sh" "$SCRATCH" "$BURN" > "$SCRATCH/$2.txt" 2>&1
}

started
check "the daemon starts" $?
step whole first
step crash second
CRASHED=$?
BEFORE="$(reserved "$SCRATCH/second.txt")"
[ "$BEFORE" -gt 1300 ]
check "the run after a whole one reserves its peak ($BEFORE thousandths)" $?
[ "$CRASHED" -ne 0 ]
check "the crash of the command passes on as a code that is not 0 ($CRASHED)" $?
step short third
AFTER="$(reserved "$SCRATCH/third.txt")"
[ "$AFTER" -gt 1300 ]
check "the crash leaves the recorded peak as it was ($AFTER thousandths, $BEFORE before it)" $?

# ---- the crash of the daemon under a job that runs ----

GIVEN="$(sed -n 's/.* of \([0-9]*\) processors reserved.*/\1/p' "$SCRATCH/first.txt" | head -1)"
"$RUN" --processors "$GIVEN" --name holder -- bash -c "sleep 7; touch '$SCRATCH/holder.ended'" > "$SCRATCH/holder.txt" 2>&1 &
HOLDER=$!
sleep 1.5
grep -q "holder admitted" "$SCRATCH/holder.txt"
check "a job holds each of the $GIVEN processors" $?
kill -9 "$DAEMON_PID"
wait "$DAEMON_PID" 2> /dev/null
rm -f "$ENDPOINT"
started
check "a new daemon starts after the crash of the first" $?
"$RUN" --processors "$GIVEN" --name second -- bash -c "[ -e '$SCRATCH/holder.ended' ]" > "$SCRATCH/next.txt" 2>&1
STATUS=$?
# 0 where the command ran after the holder ended, 1 where it ran beside it, 125 where the daemon refused the job
[ "$STATUS" -ne 1 ]
check "the new daemon does not give the processors of a job that still runs to another (exit $STATUS)" $?
wait "$HOLDER"

cat "$SCRATCH/daemon.log"
grep -h 'tessera_run:' "$SCRATCH"/{first,second,third,holder,next}.txt
echo "  tessera crash test: $CHECKS checks, $FAILED failed"
[ "$FAILED" -eq 0 ]
