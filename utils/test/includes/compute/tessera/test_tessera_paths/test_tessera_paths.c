// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tessera_paths.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/tessera/tessera_paths.c
//
// The variables of the environment are those of the process of the suite, which each case sets
#include "platform/platform.h"
#include "utils/test/support/suite.h"

#include "compute/tessera/tessera_paths.c"

#if defined(_WIN32)
#define STATE_VARIABLE "LOCALAPPDATA"
#define ROOT_OF_STATE "/state\\tessera"
#define SEPARATOR "\\"
#else
#define STATE_VARIABLE "XDG_STATE_HOME"
#define ROOT_OF_STATE "/state/tessera"
#define SEPARATOR "/"
#endif
#define DEVICE_TEXT "000102030405060708090a0b0c0d0eff"
#define SIGNUM_TEXT "abababababababababababababababababababababababababababababababab"

static const unsigned char s_device[TESSERA_DEVICE_BYTES] = {0u, 1u, 2u,  3u,  4u,  5u,  6u,  7u,
                                                             8u, 9u, 10u, 11u, 12u, 13u, 14u, 255u};

void setUp(void)
{
    cli_unity_begun();
    (void)platform_environment_set(STATE_VARIABLE, "/state");
}

void tearDown(void)
{
}

// ---- the hex calls ----

void test_bytes_and_their_digits_give_each_other(void)
{
    char text[40];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    tessera_bytes_hex(&line, s_device, TESSERA_DEVICE_BYTES);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(DEVICE_TEXT, text);
    unsigned char read[TESSERA_DEVICE_BYTES];
    TEST_ASSERT_TRUE(tessera_hex_bytes(text, read, TESSERA_DEVICE_BYTES));
    TEST_ASSERT_EQUAL_MEMORY(s_device, read, TESSERA_DEVICE_BYTES);
    TEST_ASSERT_TRUE(tessera_hex_bytes("0aff10", read, 3u));
    TEST_ASSERT_EQUAL_UINT8(0x0au, read[0]);
    TEST_ASSERT_EQUAL_UINT8(0x10u, read[2]);
}

void test_a_text_with_too_few_digits_writes_no_byte(void)
{
    unsigned char read[3] = {7u, 7u, 7u};
    TEST_ASSERT_FALSE(tessera_hex_bytes("0aFf10", read, 3u));
    TEST_ASSERT_EQUAL_UINT8(7u, read[0]);
    TEST_ASSERT_EQUAL_UINT64(2ULL, tessera_hex_span("0aFf10", 6u));
    TEST_ASSERT_EQUAL_HEX64(0x1ffULL, tessera_hex_value("1ff9", 3u));
}

// ---- tessera_text_staged ----

void test_a_text_goes_onto_a_line_or_fills_it_where_the_pool_is_full(void)
{
    char text[16];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    TEST_ASSERT_TRUE(tessera_text_staged(&line, "nine text"));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("nine text", text);
    line = mmgr_line_over(text, EMBED_SIZEOF(text));
    cli_unity_pool_filled(g_checks_owner);
    const int staged = tessera_text_staged(&line, "nine text");
    cli_unity_pool_emptied();
    TEST_ASSERT_FALSE(staged);
    TEST_ASSERT_EQUAL_UINT64(line.capacity, line.at);
}

// ---- the paths ----

void test_the_endpoint_is_the_one_of_the_system(void)
{
    char path[64];
    TEST_ASSERT_TRUE(tessera_path_endpoint(path, EMBED_SIZEOF(path)));
    TEST_ASSERT_EQUAL_STRING(TESSERA_ENDPOINT, path);
    TEST_ASSERT_FALSE(tessera_path_endpoint(path, 4u));
}

void test_the_root_is_the_folder_of_the_user(void)
{
    char path[128];
    TEST_ASSERT_TRUE(tessera_path_root(path, EMBED_SIZEOF(path)));
    TEST_ASSERT_EQUAL_STRING(ROOT_OF_STATE, path);
    TEST_ASSERT_TRUE(platform_environment_set(STATE_VARIABLE, ""));
#if !defined(_WIN32)
    char home[PLATFORM_ENVIRONMENT_BYTES];
    const unsigned long long held = platform_environment("HOME", home, EMBED_SIZEOF(home));
    TEST_ASSERT_TRUE(platform_environment_set("HOME", "/home/user"));
    const int named = tessera_path_root(path, EMBED_SIZEOF(path));
    TEST_ASSERT_TRUE(platform_environment_set("HOME", ""));
    char none[128];
    const int unnamed = tessera_path_root(none, EMBED_SIZEOF(none));
    TEST_ASSERT_TRUE(platform_environment_set("HOME", (held != 0ULL) ? home : ""));
    TEST_ASSERT_TRUE(named);
    TEST_ASSERT_EQUAL_STRING("/home/user/.local/state/tessera", path);
    TEST_ASSERT_FALSE(unnamed);
#else
    TEST_ASSERT_FALSE(tessera_path_root(path, EMBED_SIZEOF(path)));
#endif
}

void test_a_device_and_a_lost_job_have_a_folder_each(void)
{
    char path[256];
    EngineSignum signum;
    memor.set(&(MemoriaCfg){.dst = &signum, .bytes = EMBED_SIZEOF(signum), .val = 0xabu});
    TEST_ASSERT_TRUE(tessera_path_state("/r", s_device, path, EMBED_SIZEOF(path)));
    TEST_ASSERT_EQUAL_STRING("/r" SEPARATOR DEVICE_TEXT, path);
    TEST_ASSERT_TRUE(tessera_path_lost("/r", s_device, 0x2aULL, &signum, path, EMBED_SIZEOF(path)));
    TEST_ASSERT_EQUAL_STRING("/r" SEPARATOR DEVICE_TEXT SEPARATOR "lostandfound" SEPARATOR
                             "000000000000002a-" SIGNUM_TEXT,
                             path);
    TEST_ASSERT_FALSE(tessera_path_lost("/r", s_device, 0x2aULL, &signum, path, 16u));
    TEST_ASSERT_FALSE(tessera_path_lost("/r", s_device, 0x2aULL, &signum, path, 64u));
}
