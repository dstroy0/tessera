// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_tessera_measure.c: the calls of tessera's measure on Linux and macOS. The time that a process started tells it
// from a later process with the same pid. The system gives no counters of device memory here, and NVML lists each process
// instead
#include "platform/platform.h"
#include "tessera_measure_calls.h"

#if (!defined(_WIN32))

struct TesseraProcess
{
    unsigned long long pid;
    unsigned long long started;
};

TesseraProcess *tessera_process_open(unsigned long long pid)
{
    // The daemon watches a process across many calls until tessera_process_release, and no call holds that life. The
    // record thus goes on the persistent tier
    TesseraProcess *const process = (TesseraProcess *)platform_cell_cleared(
        1u, EMBED_SIZEOF(TesseraProcess), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (process == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    process->pid = pid;
    process->started = platform_process_start_time(pid);
    if (process->started == 0ULL)
    {
        platform_cell_released(process, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    return process;
}

int tessera_process_lives(const TesseraProcess *process)
{
    return platform_process_start_time(process->pid) == process->started;
}

void tessera_process_release(TesseraProcess *process)
{
    platform_cell_released(process, platform_place_g_program_owner);
}

TesseraCounters *tessera_counters_open(void)
{
    return EMBED_NULL;
}

int tessera_counters_read(TesseraCounters *counters, unsigned long long pid, unsigned long long luid,
                          unsigned long long *used)
{
    (void)counters;
    (void)pid;
    (void)luid;
    (void)used;
    return 0;
}

void tessera_counters_close(TesseraCounters *counters)
{
    (void)counters;
}
#endif
