#!/usr/bin/env bash
# tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The daemon and tessera_run as the binaries workflow packs them. The daemon starts at the endpoint of the system, and
# tessera_run runs one command through it as a job. The command ends with a code of its own, which tessera_run passes on.
#
# The folder of the endpoint is the user's before this test starts, on Linux and macOS. The machine has no other
# daemon: a runner has none, and this test is for a runner alone.
#
# The words: the folder of the two programs, and a folder for the state of the daemon
set -u

PROGRAMS="$1"
STATE="$2"
case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*) SUFFIX=.exe ;;
    *) SUFFIX= ;;
esac
mkdir -p "$STATE"
NAMED_STATE="$(cygpath -w "$STATE" 2> /dev/null || echo "$STATE")"
"$PROGRAMS/tessera_daemon$SUFFIX" --idle never --state "$NAMED_STATE" > "$STATE/daemon.log" 2>&1 &
DAEMON_PID=$!
trap 'kill "$DAEMON_PID" 2> /dev/null' EXIT
STATUS=125
TRIES=0
# the daemon opens its endpoint a moment after it starts, and tessera_run ends with 125 before that
while [ "$STATUS" -eq 125 ] && [ "$TRIES" -lt 20 ]; do
    sleep 0.5
    TRIES=$((TRIES + 1))
    "$PROGRAMS/tessera_run$SUFFIX" --processors 1 --name binaries -- bash -c "exit 7" > "$STATE/run.log" 2>&1
    STATUS=$?
done
cat "$STATE/daemon.log" "$STATE/run.log"
echo "  tessera_run exit $STATUS after $TRIES tries"
[ "$STATUS" -eq 7 ] && grep -q "released after" "$STATE/run.log"
