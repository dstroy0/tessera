// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// tessera_seal_test.c: the calls of the seal (includes/compute/tessera/obsignatio_seal.cu) that need no device. A seal of
// bytes verifies, and a seal of other bytes does not. The lanes and the bits seal on the host. Each call refuses a
// request that is not whole. No request here reaches a kernel, and a build with nvcc and one without it give the same
// answers.
#include "obsignatio.h"

#include "platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static unsigned long long s_seal_checks;
static unsigned long long s_seal_failed;

static void seal_check(int passed, const char *what)
{
    s_seal_checks += 1ULL;
    s_seal_failed += passed ? 0ULL : 1ULL;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, passed ? "  ok   " : "  FAIL ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

static void seal_test_bytes(EngineError *error)
{
    unsigned char bytes[100];
    unsigned char signum[OBSIGNATIO_SIGNUM_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bytes, .bytes = EMBED_SIZEOF(bytes), .val = 7u);
    const ObsignatioSealRequest seal = {bytes, EMBED_SIZEOF(bytes), signum, error};
    seal_check((obsignatio_seal(&seal) == 0L) && (obsignatio_seal_verify(&seal) == 1L), "a seal of its bytes verifies");
    bytes[99] ^= 1u;
    seal_check(obsignatio_seal_verify(&seal) == 0L, "a seal of other bytes does not verify");
    const ObsignatioSealRequest no_signum = {bytes, EMBED_SIZEOF(bytes), EMBED_NULL, error};
    const ObsignatioSealRequest no_error = {bytes, EMBED_SIZEOF(bytes), signum, EMBED_NULL};
    seal_check((obsignatio_seal(&no_signum) == OBSIGNATIO_ERROR) && (obsignatio_seal(&no_error) == OBSIGNATIO_ERROR) &&
                   (obsignatio_seal(EMBED_NULL) == OBSIGNATIO_ERROR),
               "a seal with no room for its signum or its error is refused");
    seal_check((obsignatio_seal_verify(&no_signum) == OBSIGNATIO_ERROR) &&
                   (obsignatio_seal_verify(&no_error) == OBSIGNATIO_ERROR) &&
                   (obsignatio_seal_verify(EMBED_NULL) == OBSIGNATIO_ERROR),
               "a verification with no signum or no error is refused");
}

static void seal_test_levels(EngineError *error)
{
    unsigned char row[OBSIGNATIO_KEY_BYTES];
    unsigned char plane[OBSIGNATIO_KEY_BYTES];
    seal_check((obsignatio_level_context(OBSIGNATIO_LEVEL_ROW) != EMBED_NULL) &&
                   (obsignatio_level_key(OBSIGNATIO_LEVEL_ROW, row, error) == 0L) &&
                   (obsignatio_level_key(OBSIGNATIO_LEVEL_PLANE, plane, error) == 0L) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = row, .other = plane, .bytes = OBSIGNATIO_KEY_BYTES) != 0),
               "each level has a key of its own");
}

static void seal_test_lanes(EngineError *error)
{
    // two volumes of one plane of two rows of three lanes: 4 rows, 2 planes, 2 volumes and the lanes
    static const unsigned short s_lanes[12] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u};
    static const unsigned long long s_extent[4] = {2ULL, 1ULL, 2ULL, 3ULL};
    static const unsigned long long s_empty[4] = {2ULL, 0ULL, 2ULL, 3ULL};
    unsigned char nodes[9u * OBSIGNATIO_SIGNUM_BYTES];
    seal_check((obsignatio_lanes_nodes(s_extent) == 9ULL) && (obsignatio_lanes_nodes(s_empty) == 0ULL),
               "the nodes of the lanes count each level");
    const ObsignatioLanesJobRequest host = {s_lanes, s_extent, nodes, error};
    unsigned char row_key[OBSIGNATIO_KEY_BYTES];
    unsigned char row[OBSIGNATIO_SIGNUM_BYTES];
    // the seal takes each lane with its low byte first, in both byte orders
    static const unsigned char s_first_row[6] = {1u, 0u, 2u, 0u, 3u, 0u};
    const ObsignatioSignumRequest first = {
        s_first_row, EMBED_SIZEOF(s_first_row), row_key, OBSIGNATIO_MODE_KEYED, row, OBSIGNATIO_SIGNUM_BYTES, error};
    seal_check((obsignatio_lanes_host(&host) == 0L) &&
                   (obsignatio_level_key(OBSIGNATIO_LEVEL_ROW, row_key, error) == 0L) &&
                   (obsignatio_signum(&first) == 0L) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = row, .other = nodes, .bytes = OBSIGNATIO_SIGNUM_BYTES) == 0),
               "the first node of the lanes on the host is the seal of the first row");
    const ObsignatioLanesRequest no_lanes = {EMBED_NULL, s_extent, nodes, error};
    const ObsignatioLanesRequest no_nodes = {s_lanes, s_extent, EMBED_NULL, error};
    const ObsignatioLanesRequest no_extent = {s_lanes, s_empty, nodes, error};
    const ObsignatioLanesRequest no_error = {s_lanes, s_extent, nodes, EMBED_NULL};
    seal_check((obsignatio_lanes(&no_lanes) == OBSIGNATIO_ERROR) && (obsignatio_lanes(&no_nodes) == OBSIGNATIO_ERROR) &&
                   (obsignatio_lanes(&no_extent) == OBSIGNATIO_ERROR) &&
                   (obsignatio_lanes(&no_error) == OBSIGNATIO_ERROR) &&
                   (obsignatio_lanes(EMBED_NULL) == OBSIGNATIO_ERROR),
               "lanes of the device that are not whole are refused");
}

static void seal_test_bits(EngineError *error)
{
    static const unsigned int s_limbs[2] = {0x01020304u, 0x05060708u};
    static const unsigned long long s_offsets[1] = {0ULL};
    static const unsigned long long s_past[1] = {64ULL};
    unsigned char signum[OBSIGNATIO_SIGNUM_BYTES];
    const ObsignatioBitsJobRequest host = {s_limbs, s_offsets, 1ULL, 32ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, signum, error};
    const ObsignatioBitsJobRequest past = {s_limbs, s_past, 1ULL, 32ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, signum, error};
    seal_check((obsignatio_bits_host(&host) == 0L) && (obsignatio_bits_host(&past) == OBSIGNATIO_ERROR),
               "a stream of bits seals on the host, and an offset past it is refused");
    const ObsignatioBitsRequest bits = {EMBED_NULL, EMBED_NULL, 1ULL, 32ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, EMBED_NULL, error};
    const ObsignatioBitsRequest bits_no_error = {EMBED_NULL,           EMBED_NULL, 1ULL,      32ULL, EMBED_NULL,
                                                 OBSIGNATIO_MODE_HASH, EMBED_NULL, EMBED_NULL};
    const ObsignatioManyRequest many = {EMBED_NULL, 1ULL, 4ULL, 4ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, EMBED_NULL, error};
    const ObsignatioManyRequest many_no_error = {EMBED_NULL,           1ULL,       4ULL,      4ULL, EMBED_NULL,
                                                 OBSIGNATIO_MODE_HASH, EMBED_NULL, EMBED_NULL};
    seal_check((obsignatio_bits(&bits) == OBSIGNATIO_ERROR) && (obsignatio_bits(&bits_no_error) == OBSIGNATIO_ERROR) &&
                   (obsignatio_bits(EMBED_NULL) == OBSIGNATIO_ERROR),
               "bits of the device with no memory are refused");
    seal_check((obsignatio_many(&many) == OBSIGNATIO_ERROR) && (obsignatio_many(&many_no_error) == OBSIGNATIO_ERROR) &&
                   (obsignatio_many(EMBED_NULL) == OBSIGNATIO_ERROR),
               "messages of the device with no memory are refused");
}

int program_main(int count, char **arguments)
{
    (void)count;
    (void)arguments;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    seal_test_bytes(&error);
    seal_test_levels(&error);
    seal_test_lanes(&error);
    seal_test_bits(&error);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  tessera seal test: ");
    mmgr_line_decimal(output_line, s_seal_checks, 1u);
    mmgr_line_put(output_line, " checks, ");
    mmgr_line_decimal(output_line, s_seal_failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (s_seal_failed == 0ULL) ? 0 : 1;
}
