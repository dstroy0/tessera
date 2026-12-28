# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# tessera_sources.sh: sourced by a build script after exact_types.sh of base. It holds the sources of tessera that each
# system has, for a program that links the client, the measure or the daemon.
TESSERA_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# tessera_run: a job's records and its parent's life, over the programs of the platform. A build that links the tessera
# client takes the programs with the client, and the files of tessera_run's own alone
PLATFORM_TESSERA_RUN_OWN=("$TESSERA_TOP/windows_tessera_run.c" "$TESSERA_TOP/posix_tessera_run.c")
PLATFORM_TESSERA_RUN=("${PLATFORM_TESSERA_RUN_OWN[@]}" "${PLATFORM_PROGRAMS[@]}")

# the link of a tessera client to the system's daemon: its named pipe or its local socket
PLATFORM_TESSERA_LINK=("$TESSERA_TOP/windows_tessera_link.c" "$TESSERA_TOP/posix_tessera_link.c")

# the measure of the tessera daemon: the processes that it watches, and the system's counters of device memory
PLATFORM_TESSERA_MEASURE=("$TESSERA_TOP/windows_tessera_measure.c" "$TESSERA_TOP/posix_tessera_measure.c")

# the system's side of the tessera daemon: its endpoint, its peers' links, the users of its peers, and the service
PLATFORM_TESSERA_SERVE=("$TESSERA_TOP/windows_tessera_serve.c" "$TESSERA_TOP/posix_tessera_serve.c")

# the seal of the device and its job, which link with the hash of base (codecs/obsignatio/obsignatio_hash.cu)
TESSERA_SEAL_SOURCES=("$TESSERA_TOP/obsignatio_seal.cu" "$TESSERA_TOP/obsignatio_job.cu")

# exact_types_device_line: exact_types_device_platform with the job interface of tessera (tessera_job.cu). The interface
# of tessera crosses the bytes of a job in and out of the pool of the device. 0, or 1 where a source did not compile
exact_types_device_line()
{
    exact_types_device_platform "$TESSERA_TOP/tessera_job.cu"
}
