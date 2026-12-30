// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_tessera_link.c: the cases of three sources, named below.
// Each function of the sources gets a case that shows what it does. The sources:
// includes/compute/tessera/posix_tessera_link.c
// includes/compute/tessera/posix_tessera_serve.c
// includes/compute/tessera/posix_tessera_measure.c
//
// The two ends of a link join over a local socket in the folder of the case, both in the process of the suite. The
// sources are for Linux and macOS, and each case passes over on Windows
#include "platform/platform.h"
#include "utils/test/support/suite.h"

#if !defined(_WIN32)
#include "compute/tessera/posix_tessera_link.c"
#include "compute/tessera/posix_tessera_measure.c"
#include "compute/tessera/posix_tessera_serve.c"

// ---- the fixture ----

// A local socket takes a short path alone, and the endpoint of a case is thus a path from the folder of the run
#define FOLDER "link_case/held"
#define ENDPOINT FOLDER "/s"
#define LOCK FOLDER "/lock"
#define OTHER_LOCK FOLDER "/other"

static TesseraServe s_serve;
static TesseraPeerLink s_peer;
static unsigned long long s_link;

// the endpoint opened, and a client joined to it
static void joined(void)
{
    TEST_ASSERT_EQUAL_INT(TESSERA_SERVE_OPENED, tessera_serve_opened(&s_serve, ENDPOINT, LOCK));
    TEST_ASSERT_EQUAL_INT(TESSERA_CONNECT_MADE, tessera_link_joined(ENDPOINT, &s_link));
    unsigned long long pid = 0ULL;
    TEST_ASSERT_EQUAL_INT(TESSERA_ACCEPT_PEER, tessera_serve_accepted(&s_serve, &s_peer, &pid));
    TEST_ASSERT_EQUAL_UINT64(platform_process_id(), pid);
}

// the endpoint closed, as the end of the daemon's process closes it
static void ended(void)
{
    tessera_serve_closed(&s_serve);
    kernel_close(tessera_serve_descriptor(s_serve.listening));
}
#endif

void setUp(void)
{
    char folder[PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("link_case", folder);
    cli_unity_folder("link_case/held", folder);
#if !defined(_WIN32)
    memor.set(&(MemoriaCfg){.dst = &s_serve, .bytes = EMBED_SIZEOF(s_serve), .val = 0u});
    s_link = TESSERA_LINK_NONE;
#endif
}

void tearDown(void)
{
}

// ---- the link of a client ----

void test_bytes_go_both_ways_over_a_link(void)
{
#if !defined(_WIN32)
    joined();
    unsigned char got[8];
    unsigned int moved = 0u;
    TEST_ASSERT_FALSE(tessera_link_waiting(s_link, 4u));
    TEST_ASSERT_EQUAL_INT(0, tessera_link_readable(s_link, (platform_clock_ns() / 1000ULL) + 2000ULL));
    // Explicit casts read the letters as bytes
    TEST_ASSERT_TRUE(tessera_link_written(s_link, (const unsigned char *)"ask", 4u));
    TEST_ASSERT_TRUE(tessera_peer_reading_begun(&s_peer));
    TEST_ASSERT_EQUAL_INT(TESSERA_PEER_READ, tessera_peer_waited(&s_peer, got, EMBED_SIZEOF(got), &moved));
    TEST_ASSERT_EQUAL_UINT(4u, moved);
    TEST_ASSERT_EQUAL_MEMORY("ask", got, 4u);
    TEST_ASSERT_TRUE(tessera_peer_written(&s_peer, (const unsigned char *)"answer", 7u));
    TEST_ASSERT_TRUE(tessera_link_waiting(s_link, 7u));
    TEST_ASSERT_EQUAL_INT(1, tessera_link_readable(s_link, (platform_clock_ns() / 1000ULL) + 1000000ULL));
    TEST_ASSERT_TRUE(tessera_link_read(s_link, got, 7u));
    TEST_ASSERT_EQUAL_MEMORY("answer", got, 7u);
    tessera_peer_reading_ended(&s_peer);
    tessera_link_closed(s_link);
    TEST_ASSERT_EQUAL_INT(TESSERA_PEER_ENDED, tessera_peer_waited(&s_peer, got, EMBED_SIZEOF(got), &moved));
    TEST_ASSERT_FALSE(tessera_peer_written(&s_peer, got, 4u));
    tessera_peer_closed(&s_peer);
    ended();
#endif
}

void test_a_read_ends_where_the_daemon_goes(void)
{
#if !defined(_WIN32)
    joined();
    unsigned char got[8];
    tessera_peer_closed(&s_peer);
    TEST_ASSERT_FALSE(tessera_link_read(s_link, got, 4u));
    // a write to a daemon that went fails, and no signal ends the process of the client
    TEST_ASSERT_FALSE(tessera_link_written(s_link, got, 4u));
    tessera_link_closed(s_link);
    // no link closes, writes or reads nothing
    tessera_link_closed(TESSERA_LINK_NONE);
    TEST_ASSERT_FALSE(tessera_link_written(TESSERA_LINK_NONE, got, 4u));
    TEST_ASSERT_FALSE(tessera_link_read(TESSERA_LINK_NONE, got, 4u));
    ended();
#endif
}

void test_a_client_joins_no_endpoint_that_is_absent_or_too_long(void)
{
#if !defined(_WIN32)
    char far_path[256];
    memor.set(&(MemoriaCfg){.dst = far_path, .bytes = EMBED_SIZEOF(far_path), .val = 'x'});
    far_path[255] = '\0';
    TEST_ASSERT_EQUAL_INT(TESSERA_CONNECT_ABSENT, tessera_link_joined(ENDPOINT, &s_link));
    TEST_ASSERT_EQUAL_INT(TESSERA_CONNECT_FAILED, tessera_link_joined(far_path, &s_link));
    TEST_ASSERT_EQUAL_UINT64(TESSERA_LINK_NONE, s_link);
    TEST_ASSERT_EQUAL_INT(TESSERA_SERVE_LONG, tessera_serve_opened(&s_serve, far_path, LOCK));
#endif
}

void test_a_client_trusts_an_endpoint_that_no_other_user_writes(void)
{
#if !defined(_WIN32)
    joined();
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod("link_case", 0700u));
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod(FOLDER, 0700u));
    TEST_ASSERT_TRUE(tessera_link_trusted(s_link, ENDPOINT));
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod(FOLDER, 0770u));
    TEST_ASSERT_FALSE(tessera_link_trusted(s_link, ENDPOINT));
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod(FOLDER, 0700u));
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod("link_case", 0770u));
    TEST_ASSERT_FALSE(tessera_link_trusted(s_link, ENDPOINT));
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod("link_case", 0700u));
    // an endpoint with no folder, or in a folder that is not there, has no owner to read
    TEST_ASSERT_FALSE(tessera_link_trusted(s_link, "s"));
    TEST_ASSERT_FALSE(tessera_link_trusted(s_link, "link_case/none/s"));
    TEST_ASSERT_FALSE(tessera_link_trusted(TESSERA_LINK_NONE, ENDPOINT));
    tessera_link_closed(s_link);
    tessera_peer_closed(&s_peer);
    ended();
#endif
}

// ---- the endpoint of the daemon ----

void test_one_daemon_holds_the_lock_and_the_endpoint(void)
{
#if !defined(_WIN32)
    joined();
    TesseraServe second;
    memor.set(&(MemoriaCfg){.dst = &second, .bytes = EMBED_SIZEOF(second), .val = 0u});
    TEST_ASSERT_EQUAL_INT(TESSERA_SERVE_LOCKED, tessera_serve_opened(&second, ENDPOINT, LOCK));
    TEST_ASSERT_EQUAL_INT(TESSERA_SERVE_LOCKED, tessera_serve_opened(&second, ENDPOINT, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(TESSERA_SERVE_ANSWERED, tessera_serve_opened(&second, ENDPOINT, OTHER_LOCK));
    // the close of a daemon that did not bind the endpoint leaves it
    second.endpoint_inode = s_serve.endpoint_inode + 1ULL;
    tessera_serve_closed(&second);
    KernelFacts facts;
    TEST_ASSERT_EQUAL_INT(0, kernel_stat(ENDPOINT, &facts));
    tessera_link_closed(s_link);
    tessera_peer_closed(&s_peer);
    ended();
    TEST_ASSERT_NOT_EQUAL_INT(0, kernel_stat(ENDPOINT, &facts));
#endif
}

void test_an_endpoint_in_no_folder_does_not_bind(void)
{
#if !defined(_WIN32)
    TEST_ASSERT_EQUAL_INT(TESSERA_SERVE_UNBOUND, tessera_serve_opened(&s_serve, "link_case/none/s", LOCK));
#endif
}

void test_a_socket_that_the_service_manager_handed_over_is_refused_whole(void)
{
#if !defined(_WIN32)
    tessera_serve_handed(&s_serve);
    TEST_ASSERT_FALSE(s_serve.handed);
    tessera_serve_refused(&s_serve);
    TEST_ASSERT_EQUAL_INT(TESSERA_SERVE_OPENED, tessera_serve_opened(&s_serve, ENDPOINT, LOCK));
    TEST_ASSERT_EQUAL_INT(TESSERA_CONNECT_MADE, tessera_link_joined(ENDPOINT, &s_link));
    s_serve.handed = 1;
    tessera_serve_refused(&s_serve);
    unsigned char got[4];
    TEST_ASSERT_FALSE(tessera_link_read(s_link, got, 4u));
    tessera_link_closed(s_link);
    // no connection waits, and the accept drops
    unsigned long long pid = 9ULL;
    TEST_ASSERT_EQUAL_INT(TESSERA_ACCEPT_DROPPED, tessera_serve_accepted(&s_serve, &s_peer, &pid));
    TEST_ASSERT_EQUAL_UINT64(0ULL, pid);
    // a socket that the service manager handed over needs the lock alone
    TesseraServe handed = {.handed = 1};
    TEST_ASSERT_EQUAL_INT(TESSERA_SERVE_OPENED, tessera_serve_opened(&handed, ENDPOINT, OTHER_LOCK));
    s_serve.handed = 0;
    ended();
#endif
}

void test_a_peer_has_its_user_and_wakes(void)
{
#if !defined(_WIN32)
    joined();
    char tag[TESSERA_PEER_USER_TAG];
    unsigned char name[TESSERA_PEER_USER_BYTES];
    unsigned int bytes = 0u;
    TEST_ASSERT_TRUE(tessera_peer_user(&s_peer, tag, name, &bytes));
    TEST_ASSERT_EQUAL_STRING("uid", tag);
    TEST_ASSERT_EQUAL_UINT(4u, bytes);
    TEST_ASSERT_EQUAL_UINT64(kernel_getuid(),
                             parva_extremitas.rd(&(EndianCfg){.src = name, .width = MMGR_ENDIAN_32}));
    tessera_peer_woken(&s_peer);
    unsigned char got[4];
    unsigned int moved = 9u;
    TEST_ASSERT_EQUAL_INT(TESSERA_PEER_WOKEN, tessera_peer_waited(&s_peer, got, EMBED_SIZEOF(got), &moved));
    TEST_ASSERT_EQUAL_UINT(0u, moved);
    tessera_link_closed(s_link);
    tessera_peer_closed(&s_peer);
    TEST_ASSERT_FALSE(tessera_peer_user(&(TesseraPeerLink){.stream = TESSERA_LINK_NONE}, tag, name, &bytes));
    ended();
#endif
}

void test_no_service_manager_of_this_system_dispatches_the_daemon(void)
{
#if !defined(_WIN32)
    char name[] = "tessera";
    TEST_ASSERT_EQUAL_INT(-1, tessera_service_dispatched(name, 0, EMBED_NULL, EMBED_NULL, EMBED_NULL));
    tessera_service_told(TESSERA_SERVICE_RUNNING, 0ULL);
#endif
}

// ---- the processes that the daemon watches ----

// The watch reads a descriptor of the process or its file in /proc, and macOS has neither
void test_a_process_is_watched_while_it_lives(void)
{
#if defined(__linux__)
    TesseraProcess *const own = tessera_process_open(platform_process_id());
    TEST_ASSERT_NOT_NULL(own);
    TEST_ASSERT_TRUE(tessera_process_lives(own));
    // the start time tells a process where the kernel gave no descriptor
    const int descriptor = own->descriptor;
    own->descriptor = -1;
    TEST_ASSERT_TRUE(tessera_process_lives(own));
    own->started += 1ULL;
    TEST_ASSERT_FALSE(tessera_process_lives(own));
    own->descriptor = descriptor;
    tessera_process_release(own);
    tessera_process_release(EMBED_NULL);
    // no process has a pid past the bound of the kernel
    TEST_ASSERT_NULL(tessera_process_open(0x7ffffffeULL));
    cli_unity_pool_filled(g_checks_owner);
    TesseraProcess *const none = tessera_process_open(platform_process_id());
    cli_unity_pool_emptied();
    TEST_ASSERT_NULL(none);
#endif
}

void test_this_system_has_no_counters_of_its_own(void)
{
#if !defined(_WIN32)
    unsigned long long used = 9ULL;
    TEST_ASSERT_NULL(tessera_counters_open());
    TEST_ASSERT_FALSE(tessera_counters_read(EMBED_NULL, 1ULL, 1ULL, &used));
    tessera_counters_close(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT64(9ULL, used);
#endif
}
