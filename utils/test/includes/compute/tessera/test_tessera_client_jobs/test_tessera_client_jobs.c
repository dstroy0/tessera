// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tessera_client_jobs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/tessera/tessera_client_jobs.c
//
// The link to the daemon is a stand-in, which holds the frames that the daemon answers and the frames that the client
// sends. The device of a paravirtual driver is a stand-in too. The frames, their sends and the paths are those of
// tessera_frame.c, tessera_client_socket.c and tessera_paths.c
#include "compute/tessera/tessera_client_internal.h"
#include "platform/platform.h"
#include "utils/test/support/suite.h"

// ---- the stand-ins ----

#define FRAMES_MAX 8u
#define LINK 7ULL

// the daemon: how the join ends, whether the client trusts it, and how many frames the link takes before it fails
static TesseraConnect s_joins;
static int s_trusted;
static unsigned int s_takes;
static int s_closed;
// the frames that the daemon answers, and the last frame of a client by its type
static unsigned char s_answers[FRAMES_MAX][TESSERA_FRAME_BYTES];
static unsigned int s_answer_count;
static unsigned int s_answer_at;
static TesseraFrame s_sent;
static embed_atomic_word s_reports;

TesseraConnect tessera_link_joined(const char *endpoint, unsigned long long *link)
{
    TEST_ASSERT_NOT_NULL(endpoint);
    *link = (s_joins == TESSERA_CONNECT_MADE) ? LINK : TESSERA_LINK_NONE;
    return s_joins;
}

int tessera_link_trusted(unsigned long long link, const char *endpoint)
{
    (void)endpoint;
    return (link == LINK) && s_trusted;
}

int tessera_link_written(unsigned long long link, const unsigned char *bytes, unsigned int size)
{
    if ((link != LINK) || (size != TESSERA_FRAME_BYTES) || (s_takes == 0u))
    {
        return 0;
    }
    s_takes -= 1u;
    if (!tessera_frame_unpack(bytes, &s_sent))
    {
        return 0;
    }
    if (s_sent.type == TESSERA_REQUEST_MEASURED)
    {
        (void)EMBED_CALL(embed_atomic_word_table.fetch_add, EmbedAtomicWordFetchAddCfg, .word = &s_reports, .value = 1u);
    }
    return 1;
}

int tessera_link_read(unsigned long long link, unsigned char *bytes, unsigned int size)
{
    if ((link != LINK) || (s_answer_at == s_answer_count))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = bytes, .src = s_answers[s_answer_at], .bytes = size});
    s_answer_at += 1u;
    return 1;
}

int tessera_link_readable(unsigned long long link, unsigned long long deadline)
{
    (void)deadline;
    return (link == LINK) && (s_answer_at < s_answer_count);
}

int tessera_link_waiting(unsigned long long link, unsigned int bytes)
{
    (void)bytes;
    return (link == LINK) && (s_answer_at < s_answer_count);
}

void tessera_link_closed(unsigned long long link)
{
    s_closed += (link != TESSERA_LINK_NONE) ? 1 : 0;
}

// the device of a paravirtual driver, whose bytes the process of a job reads itself
static int s_paravirtual;
static int s_measures;

int tessera_self_paravirtual(void)
{
    return s_paravirtual;
}

int tessera_self_measure(unsigned long long luid, unsigned long long *used)
{
    *used = s_measures ? (luid + 5ULL) : 0ULL;
    return s_measures;
}

int tessera_device_names_host(const unsigned char device[TESSERA_DEVICE_BYTES])
{
    return memor.run(&(MemoriaCfg){.src = device, .bytes = TESSERA_DEVICE_BYTES, .val = 0u}) == TESSERA_DEVICE_BYTES;
}

#include "compute/tessera/tessera_client_jobs.c"
#include "compute/tessera/tessera_client_socket.c"
#include "compute/tessera/tessera_frame.c"
#include "compute/tessera/tessera_paths.c"

// ---- the fixture ----

#if defined(_WIN32)
#define STATE_VARIABLE "LOCALAPPDATA"
#else
#define STATE_VARIABLE "XDG_STATE_HOME"
#endif

static char s_state[PATH_MAX_LEN];
static EngineError s_error;
static TesseraJobSubmit s_submit;
static TesseraTicket s_ticket;
static TesseraClient *s_client;

// a frame of the daemon put after those that wait
static void answered(TesseraFrame frame)
{
    TEST_ASSERT_TRUE(s_answer_count < FRAMES_MAX);
    frame.magic = TESSERA_MAGIC;
    frame.version = TESSERA_VERSION;
    TEST_ASSERT_TRUE(tessera_frame_pack(&frame, s_answers[s_answer_count]));
    s_answer_count += 1u;
}

// a job admitted, which the case then holds
static void admitted(void)
{
    answered((TesseraFrame){.type = TESSERA_NOTICE_ADMITTED, .identity = 3ULL, .bytes = 100ULL, .declared = 140ULL});
    TEST_ASSERT_EQUAL_INT(0, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    TEST_ASSERT_NOT_NULL(s_client);
}

// a job past its budget, which the case then holds
static void over_budget(void)
{
    answered((TesseraFrame){.type = TESSERA_NOTICE_OVER_BUDGET, .identity = 4ULL});
    TEST_ASSERT_EQUAL_INT(0, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    TEST_ASSERT_EQUAL_UINT(1u, s_ticket.over_budget);
}

static void released(void)
{
    answered((TesseraFrame){.type = TESSERA_NOTICE_RELEASED, .bytes = 90ULL, .measured = 80ULL});
    TEST_ASSERT_EQUAL_INT(0, tessera_job_release(s_client, &s_ticket, &s_error));
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("tessera_client_jobs", s_state);
    (void)platform_environment_set(STATE_VARIABLE, s_state);
    (void)platform_environment_set(TESSERA_JOB_VARIABLE, "");
    s_joins = TESSERA_CONNECT_MADE;
    s_trusted = 1;
    s_takes = 1000000u;
    s_closed = 0;
    s_answer_count = 0u;
    s_answer_at = 0u;
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_reports, .value = 0u);
    s_paravirtual = 0;
    s_measures = 1;
    s_client = EMBED_NULL;
    memor.set(&(MemoriaCfg){.dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0u});
    memor.set(&(MemoriaCfg){.dst = &s_submit, .bytes = EMBED_SIZEOF(s_submit), .val = 0u});
    s_submit.device[0] = 1u;
    s_submit.luid = 30ULL;
    s_submit.declared = 100ULL;
    s_submit.sweep_microseconds = 1000ULL;
    s_submit.error = &s_error;
}

void tearDown(void)
{
}

// ---- tessera_job_submit and tessera_job_release ----

void test_an_admitted_job_holds_what_the_daemon_gives_until_its_release(void)
{
    TEST_ASSERT_TRUE(platform_environment_set(TESSERA_JOB_VARIABLE, "55"));
    // the growth of another job can come before the decision
    answered((TesseraFrame){.type = TESSERA_NOTICE_GREW, .measured = 70ULL});
    answered((TesseraFrame){.type = TESSERA_NOTICE_GREW, .measured = 60ULL});
    admitted();
    TEST_ASSERT_EQUAL_UINT(TESSERA_REQUEST_SUBMIT, s_sent.type);
    TEST_ASSERT_EQUAL_UINT64(55ULL, s_sent.identity);
    TEST_ASSERT_EQUAL_UINT64(100ULL, s_sent.declared);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_sent.measured);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_ticket.identity);
    TEST_ASSERT_EQUAL_UINT64(100ULL, s_ticket.granted);
    TEST_ASSERT_EQUAL_UINT64(40ULL, s_ticket.located);
    TEST_ASSERT_EQUAL_UINT64(70ULL, s_ticket.grown_to);
    answered((TesseraFrame){.type = TESSERA_NOTICE_GREW, .measured = 75ULL});
    answered((TesseraFrame){.type = TESSERA_NOTICE_GREW, .measured = 10ULL});
    released();
    TEST_ASSERT_EQUAL_UINT(TESSERA_REQUEST_RELEASE, s_sent.type);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_sent.identity);
    TEST_ASSERT_EQUAL_UINT64(75ULL, s_ticket.grown_to);
    TEST_ASSERT_EQUAL_UINT64(90ULL, s_ticket.granted);
    TEST_ASSERT_EQUAL_UINT64(80ULL, s_ticket.last_peak);
    TEST_ASSERT_EQUAL_INT(1, s_closed);
}

void test_a_request_that_is_not_whole_is_refused(void)
{
    s_submit.sweep_microseconds = 0ULL;
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    s_submit.sweep_microseconds = 1000ULL;
    s_submit.override_budget = 2u;
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    TEST_ASSERT_NULL(s_client);
    TEST_ASSERT_EQUAL_INT(0, s_closed);
}

void test_no_job_goes_to_a_daemon_that_is_absent_or_not_trusted(void)
{
    s_joins = TESSERA_CONNECT_ABSENT;
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    TEST_ASSERT_EQUAL_INT(0, s_closed);
    s_joins = TESSERA_CONNECT_MADE;
    s_trusted = 0;
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    TEST_ASSERT_EQUAL_INT(1, s_closed);
}

void test_no_job_is_made_where_the_pool_is_full(void)
{
    cli_unity_pool_filled(g_checks_owner);
    const long made = tessera_job_submit(&s_submit, &s_client, &s_ticket);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, made);
}

void test_a_link_that_fails_ends_the_job(void)
{
    s_takes = 0u;
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    // the daemon gives no answer, with and without a limit on the wait
    s_takes = 2u;
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    s_submit.waiting_microseconds = 10ULL;
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    TEST_ASSERT_EQUAL_INT(3, s_closed);
    s_takes = 1u;
    admitted();
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_release(s_client, &s_ticket, &s_error));
    s_takes = 2u;
    admitted();
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_release(s_client, &s_ticket, &s_error));
}

void test_a_job_past_the_whole_device_is_refused_with_its_need_and_the_room(void)
{
    answered((TesseraFrame){.type = TESSERA_NOTICE_REFUSED, .bytes = 900ULL, .measured = 800ULL});
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    TEST_ASSERT_EQUAL_UINT64(900ULL, s_ticket.needed);
    TEST_ASSERT_EQUAL_UINT64(800ULL, s_ticket.room);
}

void test_a_notice_that_decides_nothing_is_an_error(void)
{
    answered((TesseraFrame){.type = TESSERA_NOTICE_ERROR});
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    admitted();
    answered((TesseraFrame){.type = TESSERA_NOTICE_ERROR});
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_release(s_client, &s_ticket, &s_error));
}

// ---- tessera_job_override and tessera_job_wait ----

void test_a_job_over_its_budget_goes_on_by_an_override_or_a_wait(void)
{
    over_budget();
    answered((TesseraFrame){.type = TESSERA_NOTICE_OVER_BUDGET, .identity = 4ULL});
    TEST_ASSERT_EQUAL_INT(0, tessera_job_override(s_client, &s_ticket, &s_error));
    TEST_ASSERT_EQUAL_UINT(TESSERA_REQUEST_OVERRIDE, s_sent.type);
    TEST_ASSERT_EQUAL_UINT(1u, s_sent.override_budget);
    answered((TesseraFrame){.type = TESSERA_NOTICE_ADMITTED, .identity = 4ULL, .bytes = 100ULL, .declared = 100ULL});
    TEST_ASSERT_EQUAL_INT(0, tessera_job_wait(s_client, &s_ticket, &s_error));
    TEST_ASSERT_EQUAL_UINT(0u, s_ticket.over_budget);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_ticket.located);
    // a job in its budget has nothing to override and nothing to wait for
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_override(s_client, &s_ticket, &s_error));
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_wait(s_client, &s_ticket, &s_error));
    released();
}

void test_an_override_or_a_wait_with_no_answer_is_an_error(void)
{
    over_budget();
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_wait(s_client, &s_ticket, &s_error));
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_override(s_client, &s_ticket, &s_error));
    s_takes = 0u;
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_override(s_client, &s_ticket, &s_error));
    s_takes = 1u;
    released();
}

// ---- a lost job and tessera_job_precalc_saved ----

void test_a_lost_job_gets_a_folder_for_its_work_and_says_when_it_saved(void)
{
    answered((TesseraFrame){.type = TESSERA_NOTICE_LOST, .identity = 6ULL});
    TEST_ASSERT_EQUAL_INT(0, tessera_job_submit(&s_submit, &s_client, &s_ticket));
    TEST_ASSERT_EQUAL_UINT(1u, s_ticket.lost);
    CLI_TEST_ASSERT_CONTAINS("lostandfound", s_ticket.lost_path);
    CLI_TEST_ASSERT_CONTAINS("0000000000000006-", s_ticket.lost_path);
    answered((TesseraFrame){.type = TESSERA_NOTICE_RELEASED});
    TEST_ASSERT_EQUAL_INT(0, tessera_job_precalc_saved(s_client, &s_error));
    TEST_ASSERT_EQUAL_UINT(TESSERA_REQUEST_PRECALC_SAVED, s_sent.type);
    TEST_ASSERT_EQUAL_INT(1, s_closed);
}

void test_saved_work_that_the_daemon_does_not_confirm_is_an_error(void)
{
    admitted();
    answered((TesseraFrame){.type = TESSERA_NOTICE_ERROR});
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_precalc_saved(s_client, &s_error));
    admitted();
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_precalc_saved(s_client, &s_error));
    s_takes = 1u;
    admitted();
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_precalc_saved(s_client, &s_error));
}

// ---- tessera_job_report ----

void test_a_report_reads_each_growth_that_waits(void)
{
    admitted();
    answered((TesseraFrame){.type = TESSERA_NOTICE_GREW, .measured = 20ULL});
    answered((TesseraFrame){.type = TESSERA_NOTICE_GREW, .measured = 15ULL});
    TEST_ASSERT_EQUAL_INT(0, tessera_job_report(s_client, &s_ticket, 33ULL, &s_error));
    TEST_ASSERT_EQUAL_UINT64(33ULL, s_sent.measured);
    TEST_ASSERT_EQUAL_UINT64(20ULL, s_ticket.grown_to);
    answered((TesseraFrame){.type = TESSERA_NOTICE_RELEASED});
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_report(s_client, &s_ticket, 33ULL, &s_error));
    s_takes = 0u;
    TEST_ASSERT_EQUAL_INT(TESSERA_ERROR, tessera_job_report(s_client, &s_ticket, 33ULL, &s_error));
    s_takes = 1u;
    released();
}

// ---- the reports of a job on a paravirtual device ----

void test_a_job_on_a_paravirtual_device_reports_its_own_bytes_until_its_release(void)
{
    s_paravirtual = 1;
    admitted();
#if !defined(_WIN32)
    // the thread of the client reports at each sweep of a millisecond
    const unsigned long long until = platform_clock_ns() + 10000000000ULL;
    while ((EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_reports) < 3u) &&
           (platform_clock_ns() < until))
    {
        platform_paused(1ULL);
    }
    TEST_ASSERT_TRUE(EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_reports) >= 3u);
#endif
    released();
}

void test_a_job_whose_bytes_do_not_read_reports_none(void)
{
    s_paravirtual = 1;
    s_measures = 0;
    admitted();
    released();
    TEST_ASSERT_EQUAL_UINT64(0ULL,
                             EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_reports));
}
