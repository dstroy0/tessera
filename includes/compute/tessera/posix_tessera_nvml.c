// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_tessera_nvml.c: the calls of NVML for the daemon of Linux. Each call goes through a pipe to the helper
// tessera_nvml, which links the library (linux_tessera_nvml_main.c). The helper lies in the folder of this program.
//
// A machine with no driver of NVIDIA has no library for the helper, and the helper ends as it starts. The daemon then has
// no device but the processors of the host. macOS has no NVML.
//
// One thread at a time makes these calls: the first thread as the daemon starts, and then the daemon's own
#include "platform/platform.h"
#include "tessera_measure_calls.h"
#include "tessera_nvml.h"

#if defined(__linux__)
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera.h"

#define TESSERA_NVML_HELPER "tessera_nvml"
// the devices whose UUIDs the daemon holds as handles
#define TESSERA_NVML_DEVICES 64u
// how long the daemon starts no helper again after one failed, in nanoseconds
#define TESSERA_NVML_PAUSE 10000000000ULL

// The helper, which runs from the first opened measure to the last closed one. `failed` is the time of the last failure,
// or 0
typedef struct
{
    PlatformProgram program;
    int running;
    unsigned int opened;
    unsigned long long failed;
    char uuids[TESSERA_NVML_DEVICES][TESSERA_NVML_UUID_BYTES];
    unsigned int uuid_count;
} TesseraNvmlHelper;

static TesseraNvmlHelper s_nvml;

// the path of the helper into `path`: 1, or 0 where the system gives no path of this program or the room is short
static int nvml_helper_path(char path[ENGINE_PATH_CAPACITY])
{
    const embed_word length = platform_program_path(path, ENGINE_PATH_CAPACITY);
    const char *const last =
        (length != 0u) ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = (embed_u8)'/')
                       : EMBED_NULL;
    if (last == EMBED_NULL)
    {
        return 0;
    }
    // the name goes after the last separator, which lies inside the path
    const embed_word folder = (embed_word)(last - path) + 1u;
    VerbaLinea line = mmgr_line_over(path + folder, ENGINE_PATH_CAPACITY - folder);
    mmgr_line_put(&line, TESSERA_NVML_HELPER);
    return mmgr_line_finish(&line) != 0ULL;
}

static int nvml_read(void *bytes, unsigned long long size)
{
    // Explicit cast reads the record as its bytes
    unsigned char *const into = (unsigned char *)bytes;
    unsigned long long got = 0ULL;
    while (got < size)
    {
        const unsigned long long moved = platform_program_read(s_nvml.program.out, into + got, size - got);
        if (moved == 0ULL)
        {
            return 0;
        }
        got += moved;
    }
    return 1;
}

// `ask` sent to the helper that runs, and its answer read, with `room` rows at max into `rows`. 1, or 0 where the pipe
// ended or an answer has more rows than the ask gave room for
static int nvml_exchanged(const TesseraNvmlAsk *ask, TesseraNvmlAnswer *answer, TesseraNvmlProcess *rows)
{
    return platform_program_written(s_nvml.program.in, ask, EMBED_SIZEOF(*ask)) &&
           nvml_read(answer, EMBED_SIZEOF(*answer)) && (answer->rows <= ask->room) &&
           nvml_read(rows, (unsigned long long)answer->rows * EMBED_SIZEOF(TesseraNvmlProcess));
}

// the helper ended by force where it runs, and its record let go
static void nvml_dropped(void)
{
    if (s_nvml.running)
    {
        platform_program_killed(&s_nvml.program);
        (void)platform_program_waited(&s_nvml.program);
        platform_program_closed(&s_nvml.program);
        s_nvml.running = 0;
    }
}

// 1 where a helper runs whose NVML started. The call starts one where none runs
static int nvml_running(void)
{
    if (s_nvml.running)
    {
        return 1;
    }
    char path[ENGINE_PATH_CAPACITY];
    char why[ENGINE_PATH_CAPACITY];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    const char *const words[2] = {path, EMBED_NULL};
    // Its errors go to nothing, since the loader writes one on each machine with no driver of NVIDIA. It heads a group of
    // its own, and a key that interrupts the daemon does not reach it
    const PlatformStart start = {.words = words,
                                 .priority = PLATFORM_PRIORITY_WORK,
                                 .output = PLATFORM_OUTPUT_ALONE,
                                 .detached = 1,
                                 .input_piped = 1,
                                 .err_msg = &err_msg};
    if (!nvml_helper_path(path) || !platform_program_started(&start, &s_nvml.program))
    {
        return 0;
    }
    s_nvml.running = 1;
    const TesseraNvmlAsk ask = {.type = TESSERA_NVML_ASK_OPEN};
    TesseraNvmlAnswer answer;
    if (!nvml_exchanged(&ask, &answer, EMBED_NULL) || (answer.status != TESSERA_NVML_SUCCESS))
    {
        nvml_dropped();
        return 0;
    }
    return 1;
}

// The status of `ask`, with its answer in `answer`. Where the helper ended on the way, the call starts one more helper and
// asks again. After a second failure no call starts a helper for a time, and each has the status of a failure
static int nvml_asked(const TesseraNvmlAsk *ask, TesseraNvmlAnswer *answer, TesseraNvmlProcess *rows)
{
    if (!s_nvml.running && (s_nvml.failed != 0ULL) && ((platform_clock_ns() - s_nvml.failed) < TESSERA_NVML_PAUSE))
    {
        return TESSERA_NVML_UNKNOWN;
    }
    for (unsigned int tried = 0u; tried < 2u; tried += 1u)
    {
        if (nvml_running() && nvml_exchanged(ask, answer, rows))
        {
            s_nvml.failed = 0ULL;
            return answer->status;
        }
        nvml_dropped();
    }
    s_nvml.failed = platform_clock_ns();
    return TESSERA_NVML_UNKNOWN;
}

// `type` asked about the device whose handle is `device`, the text of its UUID
static TesseraNvmlAsk nvml_ask_of(TesseraNvmlAskType type, const void *device, unsigned int room)
{
    // Explicit cast stores the type as the number that the record holds
    TesseraNvmlAsk ask = {.type = (unsigned int)type, .room = room};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ask.uuid, .src = device, .bytes = TESSERA_NVML_UUID_BYTES);
    return ask;
}

// the handle of the device of the UUID `uuid`: its own copy of the text, or EMBED_NULL where the table is full
static void *nvml_handle_of(const char *uuid)
{
    for (unsigned int at = 0u; at < s_nvml.uuid_count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_nvml.uuids[at], .other = uuid,
                       .cap = TESSERA_NVML_UUID_BYTES))
        {
            return s_nvml.uuids[at];
        }
    }
    if (s_nvml.uuid_count >= TESSERA_NVML_DEVICES)
    {
        return EMBED_NULL;
    }
    char *const kept = s_nvml.uuids[s_nvml.uuid_count];
    VerbaLinea line = mmgr_line_over(kept, TESSERA_NVML_UUID_BYTES);
    mmgr_line_put(&line, uuid);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return EMBED_NULL;
    }
    s_nvml.uuid_count += 1u;
    return kept;
}

// The calls below take the place of those of NVML, with their names in the table of tessera_nvml_symbol

// the helper started NVML before it answered its first ask
static int nvml_init(void)
{
    return TESSERA_NVML_SUCCESS;
}

// NVML stays up as long as the helper runs
static int nvml_shutdown(void)
{
    return TESSERA_NVML_SUCCESS;
}

static int nvml_count(unsigned int *count)
{
    const TesseraNvmlAsk ask = {.type = TESSERA_NVML_ASK_COUNT};
    TesseraNvmlAnswer answer;
    const int status = nvml_asked(&ask, &answer, EMBED_NULL);
    *count = (status == TESSERA_NVML_SUCCESS) ? answer.count : 0u;
    return status;
}

static int nvml_handle_index(unsigned int index, void **device)
{
    const TesseraNvmlAsk ask = {.type = TESSERA_NVML_ASK_INDEX, .index = index};
    TesseraNvmlAnswer answer;
    const int status = nvml_asked(&ask, &answer, EMBED_NULL);
    if (status != TESSERA_NVML_SUCCESS)
    {
        return status;
    }
    // the text ends inside its room, whatever the pipe gave
    answer.uuid[TESSERA_NVML_UUID_BYTES - 1u] = '\0';
    *device = nvml_handle_of(answer.uuid);
    return (*device != EMBED_NULL) ? TESSERA_NVML_SUCCESS : TESSERA_NVML_UNKNOWN;
}

static int nvml_uuid(void *device, char *uuid, unsigned int length)
{
    VerbaLinea line = mmgr_line_over(uuid, length);
    // Explicit cast reads the handle as the text that it is
    mmgr_line_put(&line, (const char *)device);
    return (mmgr_line_finish(&line) != 0ULL) ? TESSERA_NVML_SUCCESS : TESSERA_NVML_INSUFFICIENT_SIZE;
}

static int nvml_handle(const char *uuid, void **device)
{
    void *const kept = nvml_handle_of(uuid);
    if (kept == EMBED_NULL)
    {
        return TESSERA_NVML_UNKNOWN;
    }
    const TesseraNvmlAsk ask = nvml_ask_of(TESSERA_NVML_ASK_UUID, kept, 0u);
    TesseraNvmlAnswer answer;
    const int status = nvml_asked(&ask, &answer, EMBED_NULL);
    *device = (status == TESSERA_NVML_SUCCESS) ? kept : EMBED_NULL;
    return status;
}

static int nvml_memory(void *device, TesseraNvmlMemory *memory)
{
    const TesseraNvmlAsk ask = nvml_ask_of(TESSERA_NVML_ASK_MEMORY, device, 0u);
    TesseraNvmlAnswer answer;
    const int status = nvml_asked(&ask, &answer, EMBED_NULL);
    if (status == TESSERA_NVML_SUCCESS)
    {
        *memory = answer.memory;
    }
    return status;
}

static int nvml_processes(void *device, unsigned int *count, TesseraNvmlProcess *processes)
{
    const TesseraNvmlAsk ask = nvml_ask_of(TESSERA_NVML_ASK_PROCESSES, device, (processes != EMBED_NULL) ? *count : 0u);
    TesseraNvmlAnswer answer;
    const int status = nvml_asked(&ask, &answer, processes);
    if ((status == TESSERA_NVML_SUCCESS) || (status == TESSERA_NVML_INSUFFICIENT_SIZE))
    {
        *count = answer.count;
    }
    return status;
}

void *tessera_nvml_opened(void)
{
    if (!nvml_running())
    {
        return EMBED_NULL;
    }
    s_nvml.opened += 1u;
    return &s_nvml;
}

void *tessera_nvml_symbol(void *library, const char *name)
{
    // Explicit casts give each call as the address that a loader gives
    const struct
    {
        const char *name;
        void *call;
    } calls[] = {{"nvmlInit_v2", (void *)&nvml_init},
                 {"nvmlShutdown", (void *)&nvml_shutdown},
                 {"nvmlDeviceGetCount_v2", (void *)&nvml_count},
                 {"nvmlDeviceGetHandleByIndex_v2", (void *)&nvml_handle_index},
                 {"nvmlDeviceGetUUID", (void *)&nvml_uuid},
                 {"nvmlDeviceGetHandleByUUID", (void *)&nvml_handle},
                 {"nvmlDeviceGetMemoryInfo", (void *)&nvml_memory},
                 {"nvmlDeviceGetComputeRunningProcesses_v3", (void *)&nvml_processes}};
    for (unsigned int at = 0u; (library != EMBED_NULL) && (at < (EMBED_SIZEOF(calls) / EMBED_SIZEOF(calls[0]))); at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = calls[at].name, .other = name,
                       .cap = TESSERA_NVML_UUID_BYTES))
        {
            return calls[at].call;
        }
    }
    return EMBED_NULL;
}

void tessera_nvml_closed(void *library)
{
    if (library == EMBED_NULL)
    {
        return;
    }
    s_nvml.opened -= 1u;
    if ((s_nvml.opened == 0u) && s_nvml.running)
    {
        // the helper reads the end of its input, and it ends by itself
        platform_program_input_closed(&s_nvml.program);
        (void)platform_program_waited(&s_nvml.program);
        platform_program_closed(&s_nvml.program);
        s_nvml.running = 0;
    }
}
#elif !defined(_WIN32)

void *tessera_nvml_opened(void)
{
    return EMBED_NULL;
}

void *tessera_nvml_symbol(void *library, const char *name)
{
    (void)library;
    (void)name;
    return EMBED_NULL;
}

void tessera_nvml_closed(void *library)
{
    (void)library;
}
#endif
