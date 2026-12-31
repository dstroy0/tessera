// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// tessera_host_job_test.c: the jobs of the host's processors, from the client to the daemon of the run and back. The
// test needs no device, as the daemon counts the processors that a job reports.
//
// A job that reports more than its declaration grows, and the daemon records its peak under its signum. The next job
// of that signum that declares more than the peak is over its budget. The override admits it. With no override, the
// daemon counts it lost at the end of its grace time, and the job says when it saved its work. The daemon refuses a job
// that needs more than the host has, and a request that is not whole
#include "compute/tessera/tessera.h"

#include "platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define HOST_TEST_SWEEP 100000ULL
#define HOST_TEST_GRACE 300000ULL

static unsigned long long s_host_checks;
static unsigned long long s_host_failed;
static unsigned long long s_host_began;
static EngineError s_host_error;
static TesseraTicket s_host_ticket;

static void host_check(int passed, const char *what)
{
    s_host_checks += 1ULL;
    s_host_failed += passed ? 0ULL : 1ULL;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, passed ? "  ok   " : "  FAILED: ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// A job of the host's processors, submitted: its client, or EMBED_NULL. Its signum starts with the time that the run
// began, and holds `seed` in each byte past it. The daemon keeps the peaks of an earlier run, and none judges this one
static TesseraClient *host_submitted(unsigned char seed, unsigned long long declared, unsigned long long grace)
{
    TesseraJobSubmit submit;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &submit, .bytes = EMBED_SIZEOF(submit), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &submit.signum, .bytes = EMBED_SIZEOF(submit.signum), .val = seed);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &submit.signum, .src = &s_host_began, .bytes = EMBED_SIZEOF(s_host_began));
    submit.declared = declared;
    submit.grace_microseconds = grace;
    submit.sweep_microseconds = HOST_TEST_SWEEP;
    submit.error = &s_host_error;
    TesseraClient *client = EMBED_NULL;
    return (tessera_job_submit(&submit, &client, &s_host_ticket) == 0L) ? client : EMBED_NULL;
}

static void host_test_growth(void)
{
    TesseraClient *const client = host_submitted(0x31u, 100ULL, 0ULL);
    host_check((client != EMBED_NULL) && (s_host_ticket.granted == 100ULL), "a job gets what it declares");
    if (client == EMBED_NULL)
    {
        return;
    }
    int ok = tessera_job_report(client, &s_host_ticket, 60ULL, &s_host_error) == 0L;
    ok = ok && (tessera_job_report(client, &s_host_ticket, 200ULL, &s_host_error) == 0L);
    ok = (tessera_job_release(client, &s_host_ticket, &s_host_error) == 0L) && ok;
    host_check(ok && (s_host_ticket.grown_to == 200ULL) && (s_host_ticket.last_peak == 200ULL),
               "a report past the declaration grows the job, and its release gives the peak");
}

static void host_test_override(void)
{
    TesseraClient *const client = host_submitted(0x31u, 400ULL, 60000000ULL);
    host_check((client != EMBED_NULL) && (s_host_ticket.over_budget == 1u) && (s_host_ticket.last_peak == 200ULL),
               "a job past the peak of its signum is over its budget");
    if (client == EMBED_NULL)
    {
        return;
    }
    host_check((tessera_job_override(client, &s_host_ticket, &s_host_error) == 0L) &&
                   (s_host_ticket.over_budget == 0u) && (s_host_ticket.granted == 400ULL),
               "the override admits it");
    host_check(tessera_job_release(client, &s_host_ticket, &s_host_error) == 0L, "it releases");
}

// a job of the signum `seed` that reports `used` and then releases as whole, or as crashed: 1 where each step went
static int host_ran(unsigned char seed, unsigned long long used, int crashed)
{
    TesseraClient *const client = host_submitted(seed, 100ULL, 60000000ULL);
    if (client == EMBED_NULL)
    {
        return 0;
    }
    const int reported = tessera_job_report(client, &s_host_ticket, used, &s_host_error) == 0L;
    const long released = crashed ? tessera_job_release_crashed(client, &s_host_ticket, &s_host_error)
                                  : tessera_job_release(client, &s_host_ticket, &s_host_error);
    return reported && (released == 0L);
}

static void host_test_crashed(void)
{
    host_check(host_ran(0x35u, 300ULL, 0) && host_ran(0x35u, 5ULL, 1), "a whole job releases, and then one that crashed");
    TesseraClient *const client = host_submitted(0x35u, 200ULL, 60000000ULL);
    host_check((client != EMBED_NULL) && (s_host_ticket.over_budget == 0u) && (s_host_ticket.granted == 300ULL),
               "the peak of the whole job stays, and that of the crashed one is not recorded");
    if (client != EMBED_NULL)
    {
        (void)tessera_job_release_crashed(client, &s_host_ticket, &s_host_error);
    }
    host_check(host_ran(0x36u, 5ULL, 1), "a job that no whole run went before crashes");
    TesseraClient *const next = host_submitted(0x36u, 200ULL, 60000000ULL);
    host_check((next != EMBED_NULL) && (s_host_ticket.over_budget == 0u) && (s_host_ticket.last_peak == 0ULL),
               "the next one has no recorded peak");
    if (next != EMBED_NULL)
    {
        (void)tessera_job_release_crashed(next, &s_host_ticket, &s_host_error);
    }
}

static void host_test_lost(void)
{
    TesseraClient *client = host_submitted(0x32u, 100ULL, 0ULL);
    host_check((client != EMBED_NULL) && (tessera_job_report(client, &s_host_ticket, 50ULL, &s_host_error) == 0L) &&
                   (tessera_job_release(client, &s_host_ticket, &s_host_error) == 0L),
               "a job of another signum records its peak");
    client = host_submitted(0x32u, 400ULL, HOST_TEST_GRACE);
    host_check((client != EMBED_NULL) && (s_host_ticket.over_budget == 1u), "the next job of it is over its budget");
    if (client == EMBED_NULL)
    {
        return;
    }
    host_check((tessera_job_wait(client, &s_host_ticket, &s_host_error) == 0L) && (s_host_ticket.lost == 1u) &&
                   (s_host_ticket.lost_path[0] != '\0'),
               "with no override the daemon counts it lost at the end of its grace time");
    host_check(tessera_job_precalc_saved(client, &s_host_error) == 0L, "its saved work ends it");
}

static void host_test_refused(void)
{
    const TesseraClient *const wide = host_submitted(0x33u, 1000ULL * TESSERA_HOST_PROCESSOR, 0ULL);
    host_check((wide == EMBED_NULL) && (s_host_ticket.needed == (1000ULL * TESSERA_HOST_PROCESSOR)) &&
                   (s_host_ticket.room != 0ULL) && (s_host_ticket.room < s_host_ticket.needed),
               "a job past the host is refused with its need and the room");
    TesseraClient *const held = host_submitted(0x34u, 100ULL, 0ULL);
    host_check((held != EMBED_NULL) && (tessera_job_precalc_saved(held, &s_host_error) == TESSERA_ERROR),
               "a job that is not lost has no saved work to confirm");
    TesseraJobSubmit unknown;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &unknown, .bytes = EMBED_SIZEOF(unknown), .val = 0);
    unknown.device[0] = 0xeeu;
    unknown.declared = 1ULL;
    unknown.sweep_microseconds = HOST_TEST_SWEEP;
    unknown.error = &s_host_error;
    TesseraClient *client = EMBED_NULL;
    host_check(tessera_job_submit(&unknown, &client, &s_host_ticket) == TESSERA_ERROR,
               "a job of a device that the system has not is refused");
}

int program_main(int count, char **arguments)
{
    (void)count;
    (void)arguments;
    s_host_began = platform_epoch_seconds();
    host_test_growth();
    host_test_override();
    host_test_crashed();
    host_test_lost();
    host_test_refused();
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  tessera host job test: ");
    mmgr_line_decimal(output_line, s_host_checks, 1u);
    mmgr_line_put(output_line, " checks, ");
    mmgr_line_decimal(output_line, s_host_failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (s_host_failed == 0ULL) ? 0 : 1;
}
