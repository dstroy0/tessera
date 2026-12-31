// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_nvml_stand_in.c: a library with the name and the calls of NVML, for a machine with no GPU. It lists two devices
// and three processes. The link names the C library, which the loader then starts for it as for NVML
#include "compute/tessera/tessera_nvml.h"

#define STAND_IN_DEVICES 2u
#define STAND_IN_PROCESSES 3u
#define STAND_IN_INVALID 2

static const char *const s_uuids[STAND_IN_DEVICES] = {"GPU-70fc945b-d257-269d-3ffd-b316ae03ace1",
                                                      "GPU-00000000-0000-0000-0000-000000000002"};
static const TesseraNvmlProcess s_processes[STAND_IN_PROCESSES] = {{2u, 30ULL, 0u, 0u}, {3u, 500ULL, 0u, 0u}, {2u, 12ULL, 0u, 0u}};
static int s_begun;

int nvmlInit_v2(void)
{
    s_begun = 1;
    return TESSERA_NVML_SUCCESS;
}

int nvmlDeviceGetCount_v2(unsigned int *count)
{
    *count = STAND_IN_DEVICES;
    return s_begun ? TESSERA_NVML_SUCCESS : STAND_IN_INVALID;
}

int nvmlDeviceGetHandleByIndex_v2(unsigned int index, void **device)
{
    if (index >= STAND_IN_DEVICES)
    {
        return STAND_IN_INVALID;
    }
    // Explicit cast gives the entry of the table as the handle, which no caller writes through
    *device = (void *)&s_uuids[index];
    return TESSERA_NVML_SUCCESS;
}

// each byte of the two texts is one step of the comparison
int nvmlDeviceGetHandleByUUID(const char *uuid, void **device)
{
    for (unsigned int index = 0u; index < STAND_IN_DEVICES; index += 1u)
    {
        unsigned int at = 0u;
        while ((uuid[at] != '\0') && (uuid[at] == s_uuids[index][at]))
        {
            at += 1u;
        }
        if (uuid[at] == s_uuids[index][at])
        {
            return nvmlDeviceGetHandleByIndex_v2(index, device);
        }
    }
    return STAND_IN_INVALID;
}

int nvmlDeviceGetUUID(void *device, char *uuid, unsigned int length)
{
    const char *const text = *(const char *const *)device;
    unsigned int at = 0u;
    for (; (at + 1u < length) && (text[at] != '\0'); at += 1u)
    {
        uuid[at] = text[at];
    }
    uuid[at] = '\0';
    return TESSERA_NVML_SUCCESS;
}

int nvmlDeviceGetMemoryInfo(void *device, TesseraNvmlMemory *memory)
{
    const int first = device == (const void *)&s_uuids[0];
    memory->total = first ? 800ULL : 8000ULL;
    memory->used = first ? 300ULL : 3000ULL;
    memory->free = memory->total - memory->used;
    return TESSERA_NVML_SUCCESS;
}

int nvmlDeviceGetComputeRunningProcesses_v3(void *device, unsigned int *count, TesseraNvmlProcess *processes)
{
    const unsigned int room = *count;
    // the first device has the three processes, and the second has none
    *count = (device == (const void *)&s_uuids[0]) ? STAND_IN_PROCESSES : 0u;
    if (room < *count)
    {
        return TESSERA_NVML_INSUFFICIENT_SIZE;
    }
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        processes[at] = s_processes[at];
    }
    return TESSERA_NVML_SUCCESS;
}
