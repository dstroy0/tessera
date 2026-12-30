// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_tessera_service.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/tessera_service/linux_tessera_service.c
//
// The programs that a job runs and the files of the system are stand-ins. No case runs systemctl, and none writes a
// file of the system. The source is for Linux, and each case passes over on another system
#include "compute/tessera_service/tessera_service.h"
#include "text/messages/messages.h"
#include "utils/test/support/suite.h"

#if defined(__linux__)

// ---- the stand-ins ----

// each program that the job ran, its words after a `|`, and each file that it removed after a `-`
static char s_ran[4096];
// the run that fails, counted from 1, and its code. 0 is none
static unsigned int s_fails_at;
static long long s_fails_with;
static unsigned int s_runs;

static void noted(char mark, const char *text)
{
    VerbaLinea line = {s_ran, EMBED_SIZEOF(s_ran), CLI_UNITY_LENGTH(s_ran)};
    mmgr_line_ch(&line, mark);
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

long long tessera_service_ran(const TesseraServiceRunCfg *args)
{
    noted('|', args->words[0]);
    for (unsigned int at = 1u; args->words[at] != EMBED_NULL; at += 1u)
    {
        noted(' ', args->words[at]);
    }
    s_runs += 1u;
    return (s_runs == s_fails_at) ? s_fails_with : 0LL;
}

// the part of the tree whose path is too long, or EMBED_NULL
static const char *s_long_part;

int tessera_service_path(const TesseraServicePathCfg *args)
{
    if ((s_long_part != EMBED_NULL) &&
        (cellul.find(&(CatenaFinitaCfg){
             .src = args->part, .cap = POOL_BYTES, .other = s_long_part, .other_cap = POOL_BYTES}) != EMBED_NULL))
    {
        return 0;
    }
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->job->root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->part);
    return mmgr_line_finish(&line) != 0ULL;
}

void tessera_service_said(const TesseraServiceCfg *job, const char *text)
{
    job->say(job->context, text);
}

int tessera_service_asked(const TesseraServiceCfg *args)
{
    return tessera_service_raised(args);
}

// whether the units are in place, and whether the tree has the daemon
static int s_installed;
static int s_built;

static int is_file_given(const QueryPathSecondsCtx *args)
{
    const int of_tree = cellul.starts(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES, .other = "/tree/"});
    return of_tree ? s_built : s_installed;
}

static int remove_given(const QueryPathSecondsCtx *args)
{
    noted('-', args->path);
    return 1;
}

static const QueryPathSecondsNs s_test_files = {.remove = remove_given, .is_file = is_file_given};

#define query_path_seconds_internal s_test_files
#include "compute/tessera_service/linux_tessera_service.c"
#undef query_path_seconds_internal

// ---- the fixture ----

#define PLACED                                                                                                         \
    "|install -m 0755 -o root -g root /tree/build/tessera_host/tessera_daemon /usr/local/bin/tessera_daemon"          \
    "|install -m 0644 -o root -g root -t /etc/systemd/system /tree/" TESSERA_SERVICE_FILES                             \
    "/tessera.socket /tree/" TESSERA_SERVICE_FILES "/tessera.service"                                                  \
    "|systemctl daemon-reload|systemctl enable --now tessera.socket"
#define STOPPED "|systemctl stop tessera.socket tessera.service"

static char s_said[1024];
static char s_why_buf[ERR_MSG_MAX_LEN];

static void say_given(void *context, const char *text)
{
    TEST_ASSERT_NULL(context);
    VerbaLinea line = {s_said, EMBED_SIZEOF(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

// the job `name` run: what it answers. The programs that it ran are in s_ran
static int raised(const char *name)
{
    s_ran[0] = '\0';
    s_said[0] = '\0';
    s_runs = 0u;
    VerbaLinea why = {s_why_buf, EMBED_SIZEOF(s_why_buf), 0ULL};
    const TesseraServiceCfg job = {.job = name, .root = "/tree", .say = say_given, .err_msg = &why};
    const int done = tessera_service_raised(&job);
    (void)mmgr_line_finish(&why);
    return done;
}

// the job `name` with its run `at` ended with `code`: what it answers
static int raised_failing(const char *name, unsigned int at, long long code)
{
    s_fails_at = at;
    s_fails_with = code;
    return raised(name);
}
#endif

void setUp(void)
{
    cli_unity_begun();
#if defined(__linux__)
    s_fails_at = 0u;
    s_long_part = EMBED_NULL;
    s_installed = 1;
    s_built = 1;
#endif
}

void tearDown(void)
{
}

// ---- tessera_service_raised ----

void test_an_install_places_the_daemon_and_its_units_once(void)
{
#if defined(__linux__)
    TEST_ASSERT_FALSE(raised("install"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("tessera-service.already-installed"), s_why_buf);
    s_installed = 0;
    TEST_ASSERT_TRUE(raised("install"));
    TEST_ASSERT_EQUAL_STRING(PLACED, s_ran);
#endif
}

void test_an_install_with_no_daemon_or_a_path_too_long_places_nothing(void)
{
#if defined(__linux__)
    static const char *const s_parts[3] = {"tessera_daemon", "tessera.socket", "tessera.service"};
    s_installed = 0;
    s_built = 0;
    TEST_ASSERT_FALSE(raised("install"));
    CLI_TEST_ASSERT_CONTAINS("/tree/build/tessera_host/tessera_daemon", s_why_buf);
    TEST_ASSERT_EQUAL_STRING("", s_ran);
    s_built = 1;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_long_part = s_parts[at];
        TEST_ASSERT_FALSE(raised("install"));
        TEST_ASSERT_EQUAL_STRING("", s_ran);
    }
#endif
}

void test_an_install_ends_at_the_first_program_that_fails(void)
{
#if defined(__linux__)
    s_installed = 0;
    for (unsigned int at = 1u; at <= 4u; at += 1u)
    {
        TEST_ASSERT_FALSE(raised_failing("install", at, 3LL));
        TEST_ASSERT_EQUAL_UINT(at, s_runs);
        TEST_ASSERT_EQUAL_STRING((at <= 2u) ? "install ended 3" : "systemctl ended 3", s_why_buf);
    }
    TEST_ASSERT_FALSE(raised_failing("install", 1u, -1LL));
    TEST_ASSERT_EQUAL_STRING("install ended 0", s_why_buf);
#endif
}

void test_a_reinstall_stops_the_service_first(void)
{
#if defined(__linux__)
    TEST_ASSERT_TRUE(raised("reinstall"));
    TEST_ASSERT_EQUAL_STRING(STOPPED PLACED, s_ran);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("tessera-service.stopping"), s_said);
    TEST_ASSERT_FALSE(raised_failing("reinstall", 1u, 1LL));
    TEST_ASSERT_EQUAL_STRING(STOPPED, s_ran);
    s_fails_at = 0u;
    s_installed = 0;
    TEST_ASSERT_TRUE(raised("reinstall"));
    TEST_ASSERT_EQUAL_STRING(PLACED, s_ran);
#endif
}

void test_a_clean_removes_each_file_of_the_service(void)
{
#if defined(__linux__)
    TEST_ASSERT_TRUE(raised("clean"));
    TEST_ASSERT_EQUAL_STRING(STOPPED "|systemctl disable tessera.socket|systemctl clean --what=state tessera.service"
                                     "-/etc/systemd/system/tessera.socket-/etc/systemd/system/tessera.service"
                                     "-/usr/local/bin/tessera_daemon|systemctl daemon-reload",
                             s_ran);
    CLI_TEST_ASSERT_CONTAINS("  removed /usr/local/bin/tessera_daemon", s_said);
    for (unsigned int at = 1u; at <= 4u; at += 1u)
    {
        TEST_ASSERT_FALSE(raised_failing("clean", at, 1LL));
        TEST_ASSERT_EQUAL_UINT(at, s_runs);
    }
    s_fails_at = 0u;
    s_installed = 0;
    TEST_ASSERT_TRUE(raised("clean"));
    TEST_ASSERT_EQUAL_STRING("|systemctl daemon-reload", s_ran);
#endif
}

void test_a_service_starts_and_stops_where_it_is_installed(void)
{
#if defined(__linux__)
    TEST_ASSERT_TRUE(raised("start"));
    TEST_ASSERT_EQUAL_STRING("|systemctl start tessera.socket", s_ran);
    TEST_ASSERT_TRUE(raised("stop"));
    TEST_ASSERT_EQUAL_STRING(STOPPED, s_ran);
    s_installed = 0;
    TEST_ASSERT_FALSE(raised("start"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("tessera-service.not-installed"), s_why_buf);
#endif
}

void test_an_unknown_job_names_the_jobs(void)
{
#if defined(__linux__)
    TEST_ASSERT_FALSE(raised("dance"));
    CLI_TEST_ASSERT_CONTAINS(TESSERA_SERVICE_JOBS, s_why_buf);
#endif
}
