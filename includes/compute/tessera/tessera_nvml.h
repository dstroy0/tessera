// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_nvml.h: the calls of NVML that the measure makes, and the records that the daemon of Linux and its helper pass.
//
// The daemon of Linux is a static program and opens no library. A program of its own, tessera_nvml, links NVML and calls
// it on its first thread. The daemon asks it through a pipe (posix_tessera_nvml.c and linux_tessera_nvml_main.c)
#ifndef TESSERA_NVML_H
#define TESSERA_NVML_H

#define TESSERA_NVML_SUCCESS 0
#define TESSERA_NVML_INSUFFICIENT_SIZE 7
#define TESSERA_NVML_UNKNOWN 999
#define TESSERA_NVML_NOT_AVAILABLE 0xFFFFFFFFFFFFFFFFULL

// the bytes of a UUID's text as NVML writes it, its terminator among them
#define TESSERA_NVML_UUID_BYTES 96u

// the most processes of one device that the helper lists
#define TESSERA_NVML_PROCESSES 4096u

typedef struct
{
    unsigned long long total;
    unsigned long long free;
    unsigned long long used;
} TesseraNvmlMemory;

typedef struct
{
    unsigned int pid;
    unsigned long long used;
    unsigned int gpu_instance;
    unsigned int compute_instance;
} TesseraNvmlProcess;

typedef int (*TesseraNvmlInit)(void);
typedef int (*TesseraNvmlShutdown)(void);
typedef int (*TesseraNvmlHandle)(const char *uuid, void **device);
typedef int (*TesseraNvmlCount)(unsigned int *count);
typedef int (*TesseraNvmlHandleIndex)(unsigned int index, void **device);
typedef int (*TesseraNvmlUuid)(void *device, char *uuid, unsigned int length);
typedef int (*TesseraNvmlMemoryInfo)(void *device, TesseraNvmlMemory *memory);
typedef int (*TesseraNvmlProcesses)(void *device, unsigned int *count, TesseraNvmlProcess *processes);

// What the daemon asks its helper:
//
// - OPEN: the status of the start of NVML
// - COUNT: the count of the devices
// - INDEX: the UUID of the device at `index`
// - UUID: the status of the device whose UUID the ask names
// - MEMORY: the memory of that device
// - PROCESSES: the processes on that device, `room` of them at max
typedef enum
{
    TESSERA_NVML_ASK_OPEN = 0,
    TESSERA_NVML_ASK_COUNT = 1,
    TESSERA_NVML_ASK_INDEX = 2,
    TESSERA_NVML_ASK_UUID = 3,
    TESSERA_NVML_ASK_MEMORY = 4,
    TESSERA_NVML_ASK_PROCESSES = 5
} TesseraNvmlAskType;

// Each ask names its device by the UUID. A helper that starts anew thus answers the next ask as the last one did
typedef struct
{
    unsigned int type;
    unsigned int index;
    unsigned int room;
    unsigned int reserved;
    char uuid[TESSERA_NVML_UUID_BYTES];
} TesseraNvmlAsk;

// The answer. `rows` records of TesseraNvmlProcess follow it in the pipe
typedef struct
{
    int status;
    unsigned int count;
    unsigned int rows;
    unsigned int reserved;
    TesseraNvmlMemory memory;
    char uuid[TESSERA_NVML_UUID_BYTES];
} TesseraNvmlAnswer;

#endif
