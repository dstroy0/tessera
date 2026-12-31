// tessera - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_nvml_header_check.c: the records and the numbers of tessera_nvml.h against nvml.h of NVIDIA. A difference stops
// the compile. The program links the library of NVIDIA, and a name that the library lacks stops the link. No one runs it
#include <nvml.h>
#include <stddef.h>

#include "compute/tessera/tessera_nvml.h"

#define CHECK_FIELD(ours_, our_field_, theirs_, their_field_)                                                          \
    _Static_assert((offsetof(ours_, our_field_) == offsetof(theirs_, their_field_)) &&                                 \
                       (sizeof(((ours_ *)0)->our_field_) == sizeof(((theirs_ *)0)->their_field_)),                     \
                   #ours_ "." #our_field_)

_Static_assert(sizeof(TesseraNvmlMemory) == sizeof(nvmlMemory_t), "the memory of a device");
CHECK_FIELD(TesseraNvmlMemory, total, nvmlMemory_t, total);
CHECK_FIELD(TesseraNvmlMemory, free, nvmlMemory_t, free);
CHECK_FIELD(TesseraNvmlMemory, used, nvmlMemory_t, used);
_Static_assert(sizeof(TesseraNvmlProcess) == sizeof(nvmlProcessInfo_t), "a process on a device");
CHECK_FIELD(TesseraNvmlProcess, pid, nvmlProcessInfo_t, pid);
CHECK_FIELD(TesseraNvmlProcess, used, nvmlProcessInfo_t, usedGpuMemory);
CHECK_FIELD(TesseraNvmlProcess, gpu_instance, nvmlProcessInfo_t, gpuInstanceId);
CHECK_FIELD(TesseraNvmlProcess, compute_instance, nvmlProcessInfo_t, computeInstanceId);
_Static_assert(TESSERA_NVML_SUCCESS == NVML_SUCCESS, "the success");
_Static_assert(TESSERA_NVML_INSUFFICIENT_SIZE == NVML_ERROR_INSUFFICIENT_SIZE, "the short room");
_Static_assert(TESSERA_NVML_UNKNOWN == NVML_ERROR_UNKNOWN, "the unknown failure");
_Static_assert(TESSERA_NVML_NOT_AVAILABLE == (unsigned long long)NVML_VALUE_NOT_AVAILABLE, "a use that no one knows");
_Static_assert(sizeof(nvmlDevice_t) == sizeof(void *), "the handle of a device");
_Static_assert(TESSERA_NVML_UUID_BYTES >= NVML_DEVICE_UUID_V2_BUFFER_SIZE, "the text of a UUID");

int main(void)
{
    nvmlDevice_t device = NULL;
    unsigned int count = 0u;
    char uuid[TESSERA_NVML_UUID_BYTES];
    nvmlMemory_t memory;
    int failed = (int)nvmlInit_v2();
    failed |= (int)nvmlDeviceGetCount_v2(&count);
    failed |= (int)nvmlDeviceGetHandleByIndex_v2(0u, &device);
    failed |= (int)nvmlDeviceGetUUID(device, uuid, TESSERA_NVML_UUID_BYTES);
    failed |= (int)nvmlDeviceGetHandleByUUID(uuid, &device);
    failed |= (int)nvmlDeviceGetMemoryInfo(device, &memory);
    count = 0u;
    failed |= (int)nvmlDeviceGetComputeRunningProcesses_v3(device, &count, NULL);
    return failed | (int)nvmlShutdown();
}
