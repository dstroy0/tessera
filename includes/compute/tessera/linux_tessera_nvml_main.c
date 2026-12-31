// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_tessera_nvml_main.c: tessera_nvml, the helper of the daemon of Linux. It reads each ask from its input, calls
// NVML, and writes the answer to its output. It ends once its input ends, as the daemon closes it or dies.
//
// RULE: this program starts no thread, and each call of NVML comes from its first one. NVML loads the C library, which
// has thread storage for the first thread alone (platform_library_opened)
#include "platform/platform.h"
#include "tessera_measure_calls.h"
#include "tessera_nvml.h"

#if defined(__linux__)
#include "platform/posix/posix_kernel.h"
#include "memoria_operor/memoria_operor.h"

// the calls of NVML, each EMBED_NULL where the library lacks it, and the status of its start
typedef struct
{
    int status;
    TesseraNvmlCount count;
    TesseraNvmlHandleIndex handle_index;
    TesseraNvmlHandle handle;
    TesseraNvmlUuid uuid;
    TesseraNvmlMemoryInfo memory;
    TesseraNvmlProcesses processes;
} TesseraNvmlCalls;

// the processes of one answer, for the one thread of this program
static TesseraNvmlProcess s_nvml_rows[TESSERA_NVML_PROCESSES];

// `size` bytes of the input into `bytes`: 1, or 0 where the input ended before them
static int nvml_read(void *bytes, embed_word size)
{
    // Explicit cast reads the record as its bytes
    unsigned char *const into = (unsigned char *)bytes;
    embed_word got = 0u;
    while (got < size)
    {
        const kernel_ssize moved = kernel_read(0, into + got, size - got);
        if ((moved < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (moved <= 0)
        {
            return 0;
        }
        got += (embed_word)moved;
    }
    return 1;
}

// `size` bytes of `bytes` to the output: 1, or 0 where the daemon reads no more
static int nvml_written(const void *bytes, embed_word size)
{
    // Explicit cast reads the record as its bytes
    const unsigned char *const from = (const unsigned char *)bytes;
    embed_word sent = 0u;
    while (sent < size)
    {
        const kernel_ssize moved = kernel_write(1, from + sent, size - sent);
        if ((moved < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (moved <= 0)
        {
            return 0;
        }
        sent += (embed_word)moved;
    }
    return 1;
}

// NVML started, and its calls into `calls`. A machine whose library lacks one of them has a status that is no success
static void nvml_begun(TesseraNvmlCalls *calls)
{
    void *const library = platform_library_opened(TESSERA_NVML_LIBRARY);
    // the code converts each symbol back to the type that the library exports it with
    const TesseraNvmlInit init = (TesseraNvmlInit)platform_library_symbol(library, "nvmlInit_v2");
    // the code converts each symbol back to the type that the library exports it with
    calls->count = (TesseraNvmlCount)platform_library_symbol(library, "nvmlDeviceGetCount_v2");
    // the code converts each symbol back to the type that the library exports it with
    calls->handle_index = (TesseraNvmlHandleIndex)platform_library_symbol(library, "nvmlDeviceGetHandleByIndex_v2");
    // the code converts each symbol back to the type that the library exports it with
    calls->handle = (TesseraNvmlHandle)platform_library_symbol(library, "nvmlDeviceGetHandleByUUID");
    // the code converts each symbol back to the type that the library exports it with
    calls->uuid = (TesseraNvmlUuid)platform_library_symbol(library, "nvmlDeviceGetUUID");
    // the code converts each symbol back to the type that the library exports it with
    calls->memory = (TesseraNvmlMemoryInfo)platform_library_symbol(library, "nvmlDeviceGetMemoryInfo");
    // the code converts each symbol back to the type that the library exports it with
    calls->processes =
        (TesseraNvmlProcesses)platform_library_symbol(library, "nvmlDeviceGetComputeRunningProcesses_v3");
    const int whole = (init != EMBED_NULL) && (calls->count != EMBED_NULL) && (calls->handle_index != EMBED_NULL) &&
                      (calls->handle != EMBED_NULL) && (calls->uuid != EMBED_NULL) && (calls->memory != EMBED_NULL) &&
                      (calls->processes != EMBED_NULL);
    calls->status = whole ? init() : TESSERA_NVML_UNKNOWN;
}

// the answer to an ask about the one device that `ask` names
static void nvml_device_answered(const TesseraNvmlCalls *calls, const TesseraNvmlAsk *ask, TesseraNvmlAnswer *answer)
{
    void *device = EMBED_NULL;
    answer->status = calls->handle(ask->uuid, &device);
    if (answer->status != TESSERA_NVML_SUCCESS)
    {
        return;
    }
    if (ask->type == TESSERA_NVML_ASK_MEMORY)
    {
        answer->status = calls->memory(device, &answer->memory);
    }
    else if (ask->type == TESSERA_NVML_ASK_PROCESSES)
    {
        answer->count = (ask->room < TESSERA_NVML_PROCESSES) ? ask->room : TESSERA_NVML_PROCESSES;
        const int listed = answer->count != 0u;
        answer->status = calls->processes(device, &answer->count, listed ? s_nvml_rows : EMBED_NULL);
        answer->rows = (listed && (answer->status == TESSERA_NVML_SUCCESS)) ? answer->count : 0u;
    }
    else
    {
        // the ask is for the device itself, and its handle answers that
    }
}

static void nvml_answered(const TesseraNvmlCalls *calls, const TesseraNvmlAsk *ask, TesseraNvmlAnswer *answer)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answer, .bytes = EMBED_SIZEOF(*answer), .val = 0);
    answer->status = calls->status;
    if ((calls->status != TESSERA_NVML_SUCCESS) || (ask->type == TESSERA_NVML_ASK_OPEN))
    {
        return;
    }
    if (ask->type == TESSERA_NVML_ASK_COUNT)
    {
        answer->status = calls->count(&answer->count);
    }
    else if (ask->type == TESSERA_NVML_ASK_INDEX)
    {
        void *device = EMBED_NULL;
        answer->status = calls->handle_index(ask->index, &device);
        answer->status = (answer->status == TESSERA_NVML_SUCCESS)
                             ? calls->uuid(device, answer->uuid, TESSERA_NVML_UUID_BYTES)
                             : answer->status;
    }
    else
    {
        nvml_device_answered(calls, ask, answer);
    }
}

int program_main(int count, char **arguments)
{
    (void)count;
    (void)arguments;
    TesseraNvmlCalls calls;
    nvml_begun(&calls);
    TesseraNvmlAsk ask;
    while (nvml_read(&ask, EMBED_SIZEOF(ask)))
    {
        // the text of the UUID ends inside its room, whatever the pipe gave
        ask.uuid[TESSERA_NVML_UUID_BYTES - 1u] = '\0';
        TesseraNvmlAnswer answer;
        nvml_answered(&calls, &ask, &answer);
        if (!nvml_written(&answer, EMBED_SIZEOF(answer)) ||
            !nvml_written(s_nvml_rows, (embed_word)answer.rows * EMBED_SIZEOF(TesseraNvmlProcess)))
        {
            return 1;
        }
    }
    return 0;
}
#endif
