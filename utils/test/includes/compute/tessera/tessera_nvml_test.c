// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_nvml_test.c: the measure of Linux through its helper tessera_nvml, which lies beside this program. The one
// argument names the library that the loader finds for the helper:
//
// - stand_in: tessera_nvml_stand_in.c, whose answers the test knows
// - absent: none
// - real: the driver of this machine, with one device at least
//
// The test reads the state of the calls, and so it holds their source
#include "compute/tessera/posix_tessera_nvml.c"

#include "compute/tessera/tessera_measure.h"
#include "compute/tessera/tessera_text.h"

#define NVML_TEST_DEVICES 8u

static unsigned long long s_checks;
static unsigned long long s_failed;

static void nvml_check(int ok, const char *what)
{
    s_checks += 1ULL;
    s_failed += ok ? 0ULL : 1ULL;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, ok ? "  ok   " : "  FAILED: ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

static void nvml_test_absent(void)
{
    unsigned char devices[NVML_TEST_DEVICES][TESSERA_DEVICE_BYTES];
    nvml_check(tessera_measure_devices(devices, NVML_TEST_DEVICES) == 0u, "with no library the helper lists no device");
    nvml_check(!s_nvml.running, "and no helper stays");
}

static void nvml_test_stand_in(void)
{
    unsigned char devices[NVML_TEST_DEVICES][TESSERA_DEVICE_BYTES];
    nvml_check(tessera_measure_devices(devices, NVML_TEST_DEVICES) == 2u, "the helper lists the two devices");
    nvml_check((devices[0][0] == 0x70u) && (devices[0][15] == 0xe1u) && (devices[1][15] == 0x02u),
               "each with the bytes of its UUID");
    nvml_check(!s_nvml.running, "the helper ends with the last measure");
    TesseraMeasure *const first = tessera_measure_open(devices[0], 0ULL);
    TesseraMeasure *const second = tessera_measure_open(devices[1], 0ULL);
    nvml_check((first != EMBED_NULL) && (second != EMBED_NULL), "both devices open");
    if ((first == EMBED_NULL) || (second == EMBED_NULL))
    {
        return;
    }
    unsigned long long capacity = 0ULL;
    unsigned long long in_use = 0ULL;
    nvml_check(tessera_measure_device(first, &capacity, &in_use) && (capacity == 800ULL) && (in_use == 300ULL),
               "the first device has its memory");
    nvml_check(tessera_measure_device(second, &capacity, &in_use) && (capacity == 8000ULL) && (in_use == 3000ULL),
               "and the second has its own");
    if (!tessera_measure_reported(first))
    {
        unsigned long long used = 0ULL;
        nvml_check(tessera_measure_process(first, 2ULL, &used) && (used == 42ULL), "a process has the sum of its rows");
        nvml_check(tessera_measure_process(first, 9ULL, &used) && (used == 0ULL), "a process with no row has 0 bytes");
        nvml_check(tessera_measure_process(second, 2ULL, &used) && (used == 0ULL), "a device with no process gives 0");
    }
    const unsigned long long before = s_nvml.program.id;
    platform_program_killed(&s_nvml.program);
    capacity = 0ULL;
    nvml_check(tessera_measure_device(first, &capacity, &in_use) && (capacity == 800ULL) && s_nvml.running &&
                   (s_nvml.program.id != before),
               "a helper that died starts anew, and the open measure goes on");
    tessera_measure_close(first);
    nvml_check(s_nvml.running, "the helper stays for the other measure");
    tessera_measure_close(second);
    nvml_check(!s_nvml.running, "and it ends with the last one");
}

static void nvml_test_real(void)
{
    unsigned char devices[NVML_TEST_DEVICES][TESSERA_DEVICE_BYTES];
    const unsigned int count = tessera_measure_devices(devices, NVML_TEST_DEVICES);
    nvml_check(count != 0u, "the driver lists a device");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        TesseraMeasure *const measure = tessera_measure_open(devices[at], 0ULL);
        unsigned long long capacity = 0ULL;
        unsigned long long in_use = 0ULL;
        nvml_check((measure != EMBED_NULL) && tessera_measure_device(measure, &capacity, &in_use) && (in_use != 0ULL) &&
                       (in_use <= capacity),
                   "a device has its memory");
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  device ");
        tessera_bytes_hex(output_line, devices[at], TESSERA_DEVICE_BYTES);
        mmgr_line_put(output_line, ": ");
        mmgr_line_decimal(output_line, in_use, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, capacity, 1u);
        mmgr_line_put(output_line, " bytes in use\n");
        platform_line_out_ended();
        tessera_measure_close(measure);
    }
}

int program_main(int count, char **arguments)
{
    const char *const mode = (count == 2) ? arguments[1] : "";
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .other = "stand_in", .cap = 16u))
    {
        nvml_test_stand_in();
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .other = "real", .cap = 16u))
    {
        nvml_test_real();
    }
    else
    {
        nvml_test_absent();
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  tessera nvml test ");
    mmgr_line_put(output_line, mode);
    mmgr_line_put(output_line, ": ");
    mmgr_line_decimal(output_line, s_checks, 1u);
    mmgr_line_put(output_line, " checks, ");
    mmgr_line_decimal(output_line, s_failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0ULL) ? 0 : 1;
}
