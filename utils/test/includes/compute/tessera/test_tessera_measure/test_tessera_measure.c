// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tessera_measure.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/tessera/tessera_measure.c
//
// The library of NVML is a stand-in, and so are the processors of the host and the counters of Windows. The hex calls
// are those of includes/compute/tessera/tessera_paths.c
#include "compute/tessera/tessera_measure.h"
#include "platform/platform.h"
#include "utils/test/support/suite.h"

// ---- the stand-ins ----

// the library: whether it opens, the one symbol that it lacks, and how many times it closed
static int s_library;
static int s_opens;
static const char *s_lacks;
static int s_closed;

static void *opened_given(const char *name)
{
    TEST_ASSERT_EQUAL_STRING(TESSERA_NVML_LIBRARY, name);
    return s_opens ? &s_library : EMBED_NULL;
}

static void *symbol_given(void *library, const char *name);

static void closed_given(void *library)
{
    TEST_ASSERT_EQUAL_PTR(&s_library, library);
    s_closed += 1;
}

// the host: whether its driver is paravirtual, and the processors that jobs get
static int s_paravirtual;
static unsigned long long s_host_mask;

int tessera_self_paravirtual(void)
{
    return s_paravirtual;
}

unsigned long long tessera_self_host_mask(void)
{
    return s_host_mask;
}

int tessera_device_names_host(const unsigned char device[TESSERA_DEVICE_BYTES])
{
    return memor.run(&(MemoriaCfg){.src = device, .bytes = TESSERA_DEVICE_BYTES, .val = 0u}) == TESSERA_DEVICE_BYTES;
}

// the counters of Windows: whether they open and read, and the bytes that they give
static int s_counters;
static int s_counters_open;
static int s_counters_read;
static int s_counters_closed;

TesseraCounters *tessera_counters_open(void)
{
    // Explicit cast gives an address of the case as the counters, which the source never reads itself
    return s_counters_open ? (TesseraCounters *)(void *)&s_counters : EMBED_NULL;
}

int tessera_counters_read(TesseraCounters *counters, unsigned long long pid, unsigned long long luid,
                          unsigned long long *used)
{
    TEST_ASSERT_NOT_NULL(counters);
    *used += s_counters_read ? (pid + luid) : 0ULL;
    return s_counters_read;
}

void tessera_counters_close(TesseraCounters *counters)
{
    s_counters_closed += (counters != EMBED_NULL) ? 1 : 0;
}

#define platform_library_opened opened_given
#define platform_library_symbol symbol_given
#define platform_library_closed closed_given
#include "compute/tessera/tessera_measure.c"
#undef platform_library_opened
#undef platform_library_symbol
#undef platform_library_closed
#include "compute/tessera/tessera_paths.c"

// ---- the library of NVML ----

#define DEVICES_MAX 4u
#define PROCESSES_MAX 4u

static int s_init_status;
static int s_shutdowns;
static int s_count_status;
static unsigned int s_device_count;
static const char *s_uuids[DEVICES_MAX];
static int s_handle_status;
static int s_uuid_status;
static int s_memory_status;
static char s_handle_uuid[TESSERA_NVML_UUID_BYTES];
static int s_list_first;
static int s_list_second;
static unsigned int s_process_count;
static TesseraNvmlProcess s_processes[PROCESSES_MAX];

static int init_given(void)
{
    return s_init_status;
}

static int shutdown_given(void)
{
    s_shutdowns += 1;
    return TESSERA_NVML_SUCCESS;
}

static int count_given(unsigned int *count)
{
    *count = s_device_count;
    return s_count_status;
}

static int handle_index_given(unsigned int index, void **device)
{
    *device = &s_uuids[index];
    return (s_uuids[index] != EMBED_NULL) ? TESSERA_NVML_SUCCESS : 1;
}

static int uuid_given(void *device, char *uuid, unsigned int length)
{
    const char *const text = *(const char **)device;
    mmgr_line_put(&(VerbaLinea){uuid, length, 0ULL}, text);
    uuid[CLI_UNITY_LENGTH(text)] = '\0';
    return s_uuid_status;
}

static int handle_uuid_given(const char *uuid, void **device)
{
    memor.cpy(&(MemoriaCfg){.dst = s_handle_uuid, .src = uuid, .bytes = CLI_UNITY_LENGTH(uuid) + 1ULL});
    *device = (s_handle_status == TESSERA_NVML_SUCCESS) ? &s_library : EMBED_NULL;
    return s_handle_status;
}

static int memory_given(void *device, TesseraNvmlMemory *memory)
{
    TEST_ASSERT_EQUAL_PTR(&s_library, device);
    *memory = (TesseraNvmlMemory){.total = 800ULL, .free = 500ULL, .used = 300ULL};
    return s_memory_status;
}

static int processes_given(void *device, unsigned int *count, TesseraNvmlProcess *processes)
{
    TEST_ASSERT_EQUAL_PTR(&s_library, device);
    if (processes == EMBED_NULL)
    {
        *count = s_process_count;
        return s_list_first;
    }
    TEST_ASSERT_TRUE(*count > s_process_count);
    memor.cpy(&(MemoriaCfg){
        .dst = processes, .src = s_processes, .bytes = s_process_count * EMBED_SIZEOF(TesseraNvmlProcess)});
    *count = s_process_count;
    return s_list_second;
}

static void *symbol_given(void *library, const char *name)
{
    // Explicit casts give each function as the address that the system's loader gives
    const struct
    {
        const char *name;
        void *symbol;
    } symbols[] = {{"nvmlInit_v2", (void *)init_given},
                   {"nvmlShutdown", (void *)shutdown_given},
                   {"nvmlDeviceGetCount_v2", (void *)count_given},
                   {"nvmlDeviceGetHandleByIndex_v2", (void *)handle_index_given},
                   {"nvmlDeviceGetUUID", (void *)uuid_given},
                   {"nvmlDeviceGetHandleByUUID", (void *)handle_uuid_given},
                   {"nvmlDeviceGetMemoryInfo", (void *)memory_given},
                   {"nvmlDeviceGetComputeRunningProcesses_v3", (void *)processes_given}};
    if ((library == EMBED_NULL) || ((s_lacks != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){
                                                                   .src = name, .cap = 64u, .other = s_lacks})))
    {
        return EMBED_NULL;
    }
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(symbols) / EMBED_SIZEOF(symbols[0])); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .cap = 64u, .other = symbols[at].name}))
        {
            return symbols[at].symbol;
        }
    }
    TEST_FAIL_MESSAGE(name);
    return EMBED_NULL;
}

// ---- the fixture ----

#define UUID_TEXT "GPU-70fc945b-d257-269d-3ffd-b316ae03ace1"
static const unsigned char s_device[TESSERA_DEVICE_BYTES] = {0x70u, 0xfcu, 0x94u, 0x5bu, 0xd2u, 0x57u, 0x26u, 0x9du,
                                                             0x3fu, 0xfdu, 0xb3u, 0x16u, 0xaeu, 0x03u, 0xacu, 0xe1u};
static const unsigned char s_host[TESSERA_DEVICE_BYTES];

void setUp(void)
{
    cli_unity_begun();
    s_opens = 1;
    s_lacks = EMBED_NULL;
    s_closed = 0;
    s_paravirtual = 0;
    s_host_mask = 0xfULL;
    s_counters_open = 1;
    s_counters_read = 1;
    s_counters_closed = 0;
    s_init_status = TESSERA_NVML_SUCCESS;
    s_shutdowns = 0;
    s_count_status = TESSERA_NVML_SUCCESS;
    s_device_count = 1u;
    memor.set(&(MemoriaCfg){.dst = s_uuids, .bytes = EMBED_SIZEOF(s_uuids), .val = 0u});
    s_uuids[0] = UUID_TEXT;
    s_handle_status = TESSERA_NVML_SUCCESS;
    s_uuid_status = TESSERA_NVML_SUCCESS;
    s_memory_status = TESSERA_NVML_SUCCESS;
    s_handle_uuid[0] = '\0';
    s_list_first = TESSERA_NVML_INSUFFICIENT_SIZE;
    s_list_second = TESSERA_NVML_SUCCESS;
    s_process_count = 0u;
}

void tearDown(void)
{
}

// ---- tessera_measure_devices ----

void test_each_device_that_nvml_lists_gives_the_bytes_of_its_uuid(void)
{
    unsigned char devices[DEVICES_MAX][TESSERA_DEVICE_BYTES];
    s_device_count = 4u;
    s_uuids[1] = "GPU-70fc945b-d257";
    s_uuids[3] = "GPU-70fc945bd257269d3ffdb316ae03ace1";
    TEST_ASSERT_EQUAL_UINT(2u, tessera_measure_devices(devices, DEVICES_MAX));
    TEST_ASSERT_EQUAL_MEMORY(s_device, devices[0], TESSERA_DEVICE_BYTES);
    TEST_ASSERT_EQUAL_MEMORY(s_device, devices[1], TESSERA_DEVICE_BYTES);
    TEST_ASSERT_EQUAL_INT(1, s_shutdowns);
    TEST_ASSERT_EQUAL_INT(1, s_closed);
}

void test_the_devices_stop_at_the_room(void)
{
    unsigned char devices[1][TESSERA_DEVICE_BYTES];
    s_device_count = 2u;
    s_uuids[1] = UUID_TEXT;
    TEST_ASSERT_EQUAL_UINT(1u, tessera_measure_devices(devices, 1u));
}

void test_no_device_is_listed_where_nvml_fails(void)
{
    unsigned char devices[DEVICES_MAX][TESSERA_DEVICE_BYTES];
    s_uuid_status = 1;
    TEST_ASSERT_EQUAL_UINT(0u, tessera_measure_devices(devices, DEVICES_MAX));
    s_count_status = 1;
    TEST_ASSERT_EQUAL_UINT(0u, tessera_measure_devices(devices, DEVICES_MAX));
    TEST_ASSERT_EQUAL_INT(2, s_shutdowns);
    s_init_status = 1;
    TEST_ASSERT_EQUAL_UINT(0u, tessera_measure_devices(devices, DEVICES_MAX));
    TEST_ASSERT_EQUAL_INT(2, s_shutdowns);
    s_init_status = TESSERA_NVML_SUCCESS;
    static const char *const lacked[] = {"nvmlInit_v2", "nvmlShutdown", "nvmlDeviceGetCount_v2",
                                         "nvmlDeviceGetHandleByIndex_v2", "nvmlDeviceGetUUID"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(lacked) / EMBED_SIZEOF(lacked[0])); at += 1u)
    {
        s_lacks = lacked[at];
        TEST_ASSERT_EQUAL_UINT(0u, tessera_measure_devices(devices, DEVICES_MAX));
    }
    TEST_ASSERT_EQUAL_INT(8, s_closed);
    s_opens = 0;
    TEST_ASSERT_EQUAL_UINT(0u, tessera_measure_devices(devices, DEVICES_MAX));
    TEST_ASSERT_EQUAL_INT(8, s_closed);
}

// ---- tessera_measure_open and tessera_measure_close ----

void test_the_host_opens_with_the_processors_that_jobs_get(void)
{
    TesseraMeasure *const measure = tessera_measure_open(s_host, 0ULL);
    TEST_ASSERT_NOT_NULL(measure);
    TEST_ASSERT_TRUE(tessera_measure_host(measure));
    TEST_ASSERT_TRUE(tessera_measure_reported(measure));
    unsigned long long capacity = 0ULL;
    unsigned long long in_use = 9ULL;
    TEST_ASSERT_TRUE(tessera_measure_device(measure, &capacity, &in_use));
    TEST_ASSERT_EQUAL_UINT64(4ULL * TESSERA_HOST_PROCESSOR, capacity);
    TEST_ASSERT_EQUAL_UINT64(0ULL, in_use);
    unsigned long long used = 9ULL;
    TEST_ASSERT_FALSE(tessera_measure_process(measure, 1ULL, &used));
    TEST_ASSERT_EQUAL_UINT64(0ULL, used);
    tessera_measure_close(measure);
    TEST_ASSERT_EQUAL_INT(0, s_closed);
}

void test_a_host_with_no_processor_does_not_open(void)
{
    s_host_mask = 0ULL;
    TEST_ASSERT_NULL(tessera_measure_open(s_host, 0ULL));
}

void test_a_device_opens_by_its_uuid_and_reads_its_memory(void)
{
    TesseraMeasure *const measure = tessera_measure_open(s_device, 1ULL);
    TEST_ASSERT_NOT_NULL(measure);
    TEST_ASSERT_EQUAL_STRING(UUID_TEXT, s_handle_uuid);
    TEST_ASSERT_FALSE(tessera_measure_host(measure));
    TEST_ASSERT_FALSE(tessera_measure_reported(measure));
    unsigned long long capacity = 0ULL;
    unsigned long long in_use = 0ULL;
    TEST_ASSERT_TRUE(tessera_measure_device(measure, &capacity, &in_use));
    TEST_ASSERT_EQUAL_UINT64(800ULL, capacity);
    TEST_ASSERT_EQUAL_UINT64(300ULL, in_use);
    s_memory_status = 1;
    TEST_ASSERT_FALSE(tessera_measure_device(measure, &capacity, &in_use));
    tessera_measure_close(measure);
    TEST_ASSERT_EQUAL_INT(1, s_shutdowns);
    TEST_ASSERT_EQUAL_INT(1, s_closed);
}

void test_a_device_does_not_open_where_nvml_lacks_a_part_of_it(void)
{
    static const char *const lacked[] = {"nvmlInit_v2", "nvmlShutdown", "nvmlDeviceGetHandleByUUID",
                                         "nvmlDeviceGetMemoryInfo", "nvmlDeviceGetComputeRunningProcesses_v3"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(lacked) / EMBED_SIZEOF(lacked[0])); at += 1u)
    {
        s_lacks = lacked[at];
        TEST_ASSERT_NULL(tessera_measure_open(s_device, 0ULL));
    }
    TEST_ASSERT_EQUAL_INT(5, s_closed);
    s_lacks = EMBED_NULL;
    s_handle_status = 1;
    TEST_ASSERT_NULL(tessera_measure_open(s_device, 0ULL));
    s_init_status = 1;
    TEST_ASSERT_NULL(tessera_measure_open(s_device, 0ULL));
    TEST_ASSERT_EQUAL_INT(7, s_closed);
    s_opens = 0;
    TEST_ASSERT_NULL(tessera_measure_open(s_device, 0ULL));
    TEST_ASSERT_EQUAL_INT(7, s_closed);
}

void test_no_measure_opens_where_the_pool_is_full(void)
{
    cli_unity_pool_filled(g_checks_owner);
    TesseraMeasure *const measure = tessera_measure_open(s_host, 0ULL);
    cli_unity_pool_emptied();
    TEST_ASSERT_NULL(measure);
}

void test_the_close_of_no_measure_does_nothing(void)
{
    tessera_measure_close(EMBED_NULL);
    TEST_ASSERT_EQUAL_INT(0, s_closed);
}

// ---- tessera_measure_process ----

void test_a_paravirtual_device_reads_no_process_from_outside(void)
{
    s_paravirtual = 1;
    TesseraMeasure *const measure = tessera_measure_open(s_device, 0ULL);
    TEST_ASSERT_NOT_NULL(measure);
    unsigned long long used = 9ULL;
    TEST_ASSERT_TRUE(tessera_measure_reported(measure));
    TEST_ASSERT_FALSE(tessera_measure_process(measure, 1ULL, &used));
    tessera_measure_close(measure);
}

void test_the_bytes_of_a_process_are_read(void)
{
    TesseraMeasure *const measure = tessera_measure_open(s_device, 1ULL);
    TEST_ASSERT_NOT_NULL(measure);
    unsigned long long used = 9ULL;
#if defined(_WIN32)
    // the counters of Windows name the device by the LUID that the first job reports
    tessera_measure_luid_set(measure, 40ULL);
    TEST_ASSERT_TRUE(tessera_measure_process(measure, 2ULL, &used));
    TEST_ASSERT_EQUAL_UINT64(42ULL, used);
    s_counters_read = 0;
    TEST_ASSERT_FALSE(tessera_measure_process(measure, 2ULL, &used));
    tessera_measure_close(measure);
    TEST_ASSERT_EQUAL_INT(1, s_counters_closed);
    s_counters_open = 0;
    TEST_ASSERT_NULL(tessera_measure_open(s_device, 1ULL));
#else
    tessera_measure_luid_set(measure, 40ULL);
    // the call gives the sum of the bytes of each row of the process
    s_process_count = 3u;
    s_processes[0] = (TesseraNvmlProcess){.pid = 2u, .used = 30ULL};
    s_processes[1] = (TesseraNvmlProcess){.pid = 3u, .used = 500ULL};
    s_processes[2] = (TesseraNvmlProcess){.pid = 2u, .used = 12ULL};
    TEST_ASSERT_TRUE(tessera_measure_process(measure, 2ULL, &used));
    TEST_ASSERT_EQUAL_UINT64(42ULL, used);
    // a row with no reading fails the call
    s_processes[2].used = TESSERA_NVML_NOT_AVAILABLE;
    TEST_ASSERT_FALSE(tessera_measure_process(measure, 2ULL, &used));
    s_list_second = 1;
    TEST_ASSERT_FALSE(tessera_measure_process(measure, 2ULL, &used));
    // a list that fits in no room holds no process
    s_list_first = TESSERA_NVML_SUCCESS;
    TEST_ASSERT_TRUE(tessera_measure_process(measure, 2ULL, &used));
    TEST_ASSERT_EQUAL_UINT64(0ULL, used);
    s_list_first = 1;
    TEST_ASSERT_FALSE(tessera_measure_process(measure, 2ULL, &used));
    s_list_first = TESSERA_NVML_INSUFFICIENT_SIZE;
    cli_unity_pool_filled(g_checks_owner);
    const int read = tessera_measure_process(measure, 2ULL, &used);
    cli_unity_pool_emptied();
    TEST_ASSERT_FALSE(read);
    tessera_measure_close(measure);
#endif
}
