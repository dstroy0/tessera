// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tessera_self.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/tessera/tessera_self.c
//
// The release of the kernel, the library of dxcore and the cores of the processor are stand-ins
#include "compute/tessera/tessera.h"
#include "platform/platform.h"
#include "utils/test/support/suite.h"

// ---- the stand-ins ----

// the release of the kernel, or EMBED_NULL where its file does not open, and whether the file reads
static const char *s_release;
static int s_release_reads;
static int s_file;

EMBED_UNUSED static PlatformFile *file_open_given(const char *path, const char *mode)
{
    (void)path;
    (void)mode;
    // Explicit cast gives an address of the case as the file, which the source never reads itself
    return (s_release != EMBED_NULL) ? (PlatformFile *)(void *)&s_file : EMBED_NULL;
}

EMBED_UNUSED static char *file_text_given(char *out, int capacity, PlatformFile *file)
{
    (void)file;
    if (!s_release_reads)
    {
        return EMBED_NULL;
    }
    // Explicit cast takes the room, which is positive
    VerbaLinea line = {out, (embed_word)capacity, 0ULL};
    mmgr_line_put(&line, s_release);
    (void)mmgr_line_finish(&line);
    return out;
}

EMBED_UNUSED static int file_close_given(PlatformFile *file)
{
    (void)file;
    return 0;
}

// the library of dxcore: how many opens fail before one succeeds, and the symbol that it lacks
static int s_library;
static int s_opens_failed;
static const char *s_lacks;
static int s_closed;

EMBED_UNUSED static void *opened_given(const char *name)
{
    (void)name;
    if (s_opens_failed > 0)
    {
        s_opens_failed -= 1;
        return EMBED_NULL;
    }
    return &s_library;
}

EMBED_UNUSED static void *symbol_given(void *library, const char *name);

EMBED_UNUSED static void closed_given(void *library)
{
    (void)library;
    s_closed += 1;
}

// the cores of the processor, each the mask of its logical processors
static unsigned int s_core_count;
static unsigned long long s_cores[4];

static unsigned int cores_given(unsigned long long *cores, unsigned int capacity)
{
    TEST_ASSERT_TRUE(capacity >= s_core_count);
    memor.cpy(&(MemoriaCfg){.dst = cores, .src = s_cores, .bytes = s_core_count * EMBED_SIZEOF(s_cores[0])});
    return s_core_count;
}

// the processors that the system runs threads on
static unsigned int s_processors;

static unsigned int processors_given(void)
{
    return s_processors;
}

#define platform_processors processors_given
#define platform_file_open file_open_given
#define platform_file_text_read file_text_given
#define platform_file_close file_close_given
#define platform_library_opened opened_given
#define platform_library_symbol symbol_given
#define platform_library_closed closed_given
#define platform_processor_cores cores_given
#include "compute/tessera/tessera_self.c"
#undef platform_processors
#undef platform_file_open
#undef platform_file_text_read
#undef platform_file_close
#undef platform_library_opened
#undef platform_library_symbol
#undef platform_library_closed
#undef platform_processor_cores

// ---- the library of dxcore ----

static int s_enumerate_status;
static int s_query_status;
static unsigned int s_adapter_count;

static int enumerate_given(TesseraKmtAdapters *listed)
{
    for (unsigned int at = 0u; at < s_adapter_count; at += 1u)
    {
        listed->adapters[at].adapter = 100u + at;
        listed->adapters[at].luid = (TesseraKmtLuid){.low = 5u + at, .high = 1};
    }
    listed->count = s_adapter_count;
    return s_enumerate_status;
}

static int query_given(TesseraKmtVideoMemory *memory)
{
    memory->usage = memory->adapter * 10ULL;
    return s_query_status;
}

static void *symbol_given(void *library, const char *name)
{
    TEST_ASSERT_EQUAL_PTR(&s_library, library);
    if ((s_lacks != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = name, .cap = 64u, .other = s_lacks}))
    {
        return EMBED_NULL;
    }
    // Explicit casts give each function as the address that the system's loader gives
    return cellul.eq(&(CatenaFinitaCfg){.src = name, .cap = 64u, .other = "D3DKMTEnumAdapters2"})
               ? (void *)enumerate_given
               : (void *)query_given;
}

// ---- the fixture ----

#define RESERVED "TESSERA_HOST_RESERVED_CORES"

void setUp(void)
{
    cli_unity_begun();
    s_release = "6.8.0-generic";
    s_release_reads = 1;
    s_opens_failed = 0;
    s_lacks = EMBED_NULL;
    s_closed = 0;
    s_enumerate_status = 0;
    s_query_status = 0;
    s_adapter_count = 1u;
    s_processors = 8u;
    s_core_count = 4u;
    s_cores[0] = 0x11ULL;
    s_cores[1] = 0x22ULL;
    s_cores[2] = 0x44ULL;
    s_cores[3] = 0x88ULL;
    (void)platform_environment_set(RESERVED, "");
}

void tearDown(void)
{
}

// ---- tessera_self_paravirtual ----

void test_the_release_of_the_kernel_tells_a_paravirtual_device(void)
{
    TEST_ASSERT_FALSE(tessera_self_paravirtual());
#if !defined(_WIN32)
    s_release = "6.18.0-microsoft-standard";
    TEST_ASSERT_TRUE(tessera_self_paravirtual());
    s_release = "6.18.0-WSL2";
    TEST_ASSERT_TRUE(tessera_self_paravirtual());
    s_release_reads = 0;
    TEST_ASSERT_FALSE(tessera_self_paravirtual());
    s_release = EMBED_NULL;
    TEST_ASSERT_FALSE(tessera_self_paravirtual());
#endif
}

// ---- tessera_self_measure ----

void test_the_bytes_of_this_process_come_from_the_adapter_that_the_caller_names(void)
{
    unsigned long long used = 9ULL;
#if defined(_WIN32)
    TEST_ASSERT_FALSE(tessera_self_measure(0ULL, &used));
    TEST_ASSERT_EQUAL_UINT64(0ULL, used);
#else
    TEST_ASSERT_TRUE(tessera_self_measure(0ULL, &used));
    TEST_ASSERT_EQUAL_UINT64(1000ULL, used);
    s_adapter_count = 2u;
    TEST_ASSERT_TRUE(tessera_self_measure((1ULL << 32u) | 6ULL, &used));
    TEST_ASSERT_EQUAL_UINT64(1010ULL, used);
    // two adapters and no name, or a name that none has, choose none
    TEST_ASSERT_FALSE(tessera_self_measure(0ULL, &used));
    TEST_ASSERT_FALSE(tessera_self_measure(77ULL, &used));
    TEST_ASSERT_EQUAL_UINT64(0ULL, used);
    TEST_ASSERT_EQUAL_INT(4, s_closed);
#endif
}

void test_no_bytes_are_read_where_dxcore_fails(void)
{
    unsigned long long used = 9ULL;
#if !defined(_WIN32)
    s_opens_failed = 1;
    TEST_ASSERT_TRUE(tessera_self_measure(0ULL, &used));
    s_opens_failed = 2;
    TEST_ASSERT_FALSE(tessera_self_measure(0ULL, &used));
    s_query_status = 1;
    TEST_ASSERT_FALSE(tessera_self_measure(0ULL, &used));
    s_adapter_count = 0u;
    TEST_ASSERT_FALSE(tessera_self_measure(0ULL, &used));
    s_enumerate_status = 1;
    TEST_ASSERT_FALSE(tessera_self_measure(0ULL, &used));
    s_lacks = "D3DKMTQueryVideoMemoryInfo";
    TEST_ASSERT_FALSE(tessera_self_measure(0ULL, &used));
    s_lacks = "D3DKMTEnumAdapters2";
#endif
    TEST_ASSERT_FALSE(tessera_self_measure(0ULL, &used));
    TEST_ASSERT_EQUAL_UINT64(0ULL, used);
}

// ---- tessera_device_names_host ----

void test_a_device_of_zeros_names_the_host(void)
{
    unsigned char device[TESSERA_DEVICE_BYTES] = {0u};
    TEST_ASSERT_TRUE(tessera_device_names_host(device));
    device[TESSERA_DEVICE_BYTES - 1u] = 1u;
    TEST_ASSERT_FALSE(tessera_device_names_host(device));
}

// ---- tessera_self_host_mask ----

void test_the_last_two_cores_stay_with_the_host(void)
{
    TEST_ASSERT_EQUAL_HEX64(0x33ULL, tessera_self_host_mask());
}

void test_the_environment_names_the_cores_that_stay(void)
{
    TEST_ASSERT_TRUE(platform_environment_set(RESERVED, "1"));
    TEST_ASSERT_EQUAL_HEX64(0x77ULL, tessera_self_host_mask());
    TEST_ASSERT_TRUE(platform_environment_set(RESERVED, "0"));
    TEST_ASSERT_EQUAL_HEX64(0xffULL, tessera_self_host_mask());
    TEST_ASSERT_TRUE(platform_environment_set(RESERVED, "1x"));
    TEST_ASSERT_EQUAL_HEX64(0x33ULL, tessera_self_host_mask());
    // one core is always left to the jobs
    TEST_ASSERT_TRUE(platform_environment_set(RESERVED, "9"));
    TEST_ASSERT_EQUAL_HEX64(0x11ULL, tessera_self_host_mask());
}

void test_each_processor_is_a_core_where_the_system_names_no_cores(void)
{
    s_core_count = 0u;
    TEST_ASSERT_EQUAL_HEX64(0x3fULL, tessera_self_host_mask());
    s_processors = 1u;
    TEST_ASSERT_EQUAL_HEX64(0x1ULL, tessera_self_host_mask());
    // the mask holds sixty-four processors
    s_processors = 100u;
    TEST_ASSERT_EQUAL_HEX64(~0ULL >> 2u, tessera_self_host_mask());
    s_processors = 0u;
    TEST_ASSERT_EQUAL_HEX64(0ULL, tessera_self_host_mask());
}
