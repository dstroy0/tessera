// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera.h"

#if defined(__linux__)
#include "platform/posix/posix_kernel.h"
#endif

#define TESSERA_SELF_CORES 64u
#define TESSERA_SELF_RESERVED_CORES 2ULL

#if defined(__linux__)
// the most adapters that one enumeration takes
#define TESSERA_SELF_ADAPTERS 16u
// the group of the segments of the device's own memory
#define TESSERA_SELF_LOCAL_SEGMENTS 0u
#define TESSERA_SELF_DRIVER "/dev/dxg"

// The records of the driver of a paravirtual device of WSL, as d3dkmthk.h of the kernel of WSL lays them
typedef struct
{
    unsigned int low;
    unsigned int high;
} TesseraDxgLuid;

typedef struct
{
    unsigned int adapter;
    TesseraDxgLuid luid;
    unsigned int sources;
    unsigned int move_regions;
} TesseraDxgAdapter;

typedef struct
{
    unsigned int count;
    unsigned int reserved;
    unsigned long long adapters;
} TesseraDxgAdapters;

typedef struct
{
    unsigned long long process;
    unsigned int adapter;
    unsigned int segment_group;
    unsigned long long budget;
    unsigned long long usage;
    unsigned long long reservation;
    unsigned long long available;
    unsigned int physical_adapter;
} TesseraDxgMemory;

// A request of the driver, which reads its record and writes it. Its number holds the size of the record, the type 0x47
// of the driver and the number of the call
#define TESSERA_DXG_REQUEST(call_, type_)                                                                              \
    ((3UL << 30u) | ((unsigned long)EMBED_SIZEOF(type_) << 16u) | (0x47UL << 8u) | (call_))
#define TESSERA_DXG_ADAPTERS TESSERA_DXG_REQUEST(0x14UL, TesseraDxgAdapters)
#define TESSERA_DXG_MEMORY TESSERA_DXG_REQUEST(0x0aUL, TesseraDxgMemory)
#define TESSERA_DXG_CLOSE TESSERA_DXG_REQUEST(0x15UL, unsigned int)

_Static_assert((EMBED_SIZEOF(TesseraDxgAdapter) == 20u) && (EMBED_SIZEOF(TesseraDxgAdapters) == 16u) &&
                   (EMBED_SIZEOF(TesseraDxgMemory) == 56u),
               "tessera: the records of the driver have the sizes that the kernel of WSL gives them");
#endif

int tessera_self_paravirtual(void)
{
#if defined(_WIN32)
    return 0;
#else
    // WSL runs the device through the Windows driver: its NVML lists no process's memory, and its dxg driver answers
    // a process only about itself
    char release[256];
    PlatformFile *const kernel = platform_file_open("/proc/sys/kernel/osrelease", "r");
    const int read =
        (kernel != EMBED_NULL) && (platform_file_text_read(release, EMBED_SIZEOF(release), kernel) != EMBED_NULL);
    if (kernel != EMBED_NULL)
    {
        platform_file_close(kernel);
    }
    return read &&
           ((EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = release, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "microsoft", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .ci = EMBED_FALSE) != EMBED_NULL) ||
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = release, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "WSL", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL));
#endif
}

#if defined(__linux__)
// The place in `adapters` of the adapter whose LUID is `luid`, or of the only one where `luid` is 0. -1 where none is it
static int tessera_self_chosen(const TesseraDxgAdapter *adapters, unsigned int count, unsigned long long luid)
{
    if (luid == 0ULL)
    {
        return (count == 1u) ? 0 : -1;
    }
    int chosen = -1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long named = ((unsigned long long)adapters[at].luid.high << 32u) | adapters[at].luid.low;
        // a place below the most adapters fits an int
        chosen = (named == luid) ? (int)at : chosen;
    }
    return chosen;
}
#endif

int tessera_self_measure(unsigned long long luid, unsigned long long *used)
{
    *used = 0ULL;
#if defined(__linux__)
    // The dedicated bytes of this process on the adapter: the adapter whose LUID the caller gives, or the only adapter
    // there is. The driver answers a process about itself alone, and it answers each thread of the process
    const int driver = kernel_open(TESSERA_SELF_DRIVER, KERNEL_O_RDWR | KERNEL_O_CLOEXEC, 0u);
    if (driver < 0)
    {
        return 0;
    }
    TesseraDxgAdapter adapters[TESSERA_SELF_ADAPTERS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = adapters, .bytes = EMBED_SIZEOF(adapters), .val = 0);
    // Explicit casts give the driver the address of the records as the number that it takes
    TesseraDxgAdapters listed = {TESSERA_SELF_ADAPTERS, 0u, (unsigned long long)(embed_address)adapters};
    const int enumerated = kernel_ioctl(driver, TESSERA_DXG_ADAPTERS, &listed) >= 0;
    const unsigned int count =
        !enumerated ? 0u : ((listed.count < TESSERA_SELF_ADAPTERS) ? listed.count : TESSERA_SELF_ADAPTERS);
    const int chosen = tessera_self_chosen(adapters, count, luid);
    int ok = 0;
    if (chosen >= 0)
    {
        TesseraDxgMemory memory;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &memory, .bytes = EMBED_SIZEOF(memory), .val = 0);
        memory.adapter = adapters[chosen].adapter;
        memory.segment_group = TESSERA_SELF_LOCAL_SEGMENTS;
        ok = kernel_ioctl(driver, TESSERA_DXG_MEMORY, &memory) >= 0;
        *used = ok ? memory.usage : 0ULL;
    }
    // the enumeration opened each adapter for this process, and a sweep leaves none open
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)kernel_ioctl(driver, TESSERA_DXG_CLOSE, &adapters[at].adapter);
    }
    (void)kernel_close(driver);
    return ok;
#else
    (void)luid;
    return 0;
#endif
}

int tessera_device_names_host(const unsigned char device[TESSERA_DEVICE_BYTES])
{
    return EMBED_CALL(memor.run, MemoriaCfg, .src = device, .bytes = TESSERA_DEVICE_BYTES, .val = 0u) ==
           TESSERA_DEVICE_BYTES;
}

// The cores of the host into `cores`, each as the mask of its logical processors. The answer is their count. macOS
// names no cores, and each processor then counts as a core of its own
static unsigned int tessera_self_cores(unsigned long long cores[TESSERA_SELF_CORES])
{
    const unsigned int named = platform_processor_cores(cores, TESSERA_SELF_CORES);
    if (named != 0u)
    {
        return named;
    }
    const unsigned int processors = platform_processors();
    const unsigned int count = (processors < TESSERA_SELF_CORES) ? processors : TESSERA_SELF_CORES;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        cores[at] = 1ULL << at;
    }
    return count;
}

unsigned long long tessera_self_host_mask(void)
{
    unsigned long long cores[TESSERA_SELF_CORES];
    const unsigned int count = tessera_self_cores(cores);
    if (count == 0u)
    {
        return 0ULL;
    }
    unsigned long long reserved = TESSERA_SELF_RESERVED_CORES;
    char named_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *const named =
        (platform_environment("TESSERA_HOST_RESERVED_CORES", named_text, EMBED_SIZEOF(named_text)) != 0ULL)
            ? named_text
            : EMBED_NULL;
    if ((named != EMBED_NULL) && (named[0] != '\0'))
    {
        const char *end = EMBED_NULL;
        const unsigned long long value =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = named, .end = &end, .base = 10);
        reserved = (*end == '\0') ? value : reserved;
    }
    // one core at least is always left to the jobs
    reserved = (reserved < count) ? reserved : (count - 1u);
    unsigned long long affinity = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        affinity |= cores[at];
    }
    // the reserved cores are the last ones, by their lowest logical processor
    for (unsigned long long taken = 0ULL; taken < reserved; taken += 1ULL)
    {
        unsigned int last = 0u;
        unsigned long long last_lowest = 0ULL;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const unsigned long long lowest = cores[at] & (~cores[at] + 1ULL);
            if (lowest > last_lowest)
            {
                last = at;
                last_lowest = lowest;
            }
        }
        affinity &= ~cores[last];
        cores[last] = 0ULL;
    }
    return affinity;
}
