# Tessera

[![build](https://github.com/dstroy0/tessera/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/dstroy0/tessera/actions/workflows/build.yml)
[![sonarcloud](https://github.com/dstroy0/tessera/actions/workflows/sonarcloud.yml/badge.svg?branch=main)](https://github.com/dstroy0/tessera/actions/workflows/sonarcloud.yml)
[![bounds](https://github.com/dstroy0/tessera/actions/workflows/bounds.yml/badge.svg?branch=main)](https://github.com/dstroy0/tessera/actions/workflows/bounds.yml)
[![codeql](https://github.com/dstroy0/tessera/actions/workflows/codeql.yml/badge.svg?branch=main)](https://github.com/dstroy0/tessera/actions/workflows/codeql.yml)
[![docs](https://github.com/dstroy0/tessera/actions/workflows/docs.yml/badge.svg?branch=main)](https://github.com/dstroy0/tessera/actions/workflows/docs.yml)
[![quality gate](https://sonarcloud.io/api/project_badges/measure?project=dstroy0_tessera&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=dstroy0_tessera)
[![coverage](https://sonarcloud.io/api/project_badges/measure?project=dstroy0_tessera&metric=coverage)](https://sonarcloud.io/component_measures?id=dstroy0_tessera&metric=coverage)

Tessera shares the memory of a GPU and the processors of its host between programs. Each program asks for what it needs, and a daemon admits it when that fits. A job that does not fit waits for its turn, and does not fail halfway for want of memory.

- **One daemon for a system.** Every job of every user goes through it. The daemon learns each user from the kernel, and not from the job.
- **It measures each job.** The daemon reads what a job holds as it runs, and keeps the job's peak. It judges the next run of the same job on that peak.
- **A job past its request runs on.** Its reservation grows with it, and the daemon admits nothing new until the device has room again.
- **Lost work has a place.** A job that waits too long for an answer gets a folder where it can save its work.

It runs on Windows, Linux and macOS. On Linux it runs on x86-64, on arm64 with the Raspberry Pi among them, and on POWER in both byte orders (ppc64le and ppc64). It gates processor jobs on each of them.

It gates GPU jobs on NVIDIA devices, on Windows and Linux. The daemon reads each GPU through NVML of NVIDIA. NVML needs a C library, and the daemon of Linux links none and loads no library. A small program beside it, `tessera_nvml`, reads NVML for it. Its tests use a stand-in of NVML, and no test covers a Linux machine with a GPU of its own. The daemon of macOS gates no GPU.

## Run a command as a job

`tessera_run` gives a command its processors, and waits until they are free:

```sh
tessera_run --processors 4 -- make -j4
```

It exits with the command's own code. The variable `TESSERA_RUN_PROCESSORS` tells the command how many processors it has. The last two cores of the host stay with the desktop.

## Submit a GPU job from C

```c
#include "compute/tessera/tessera.h"

TesseraJobAsk ask = {0};              // set the device, and the signum that names this job
ask.declared = bytes_needed;          // the device memory that the job needs
ask.sweep_microseconds = 20000;       // how often the daemon measures the job
ask.error = &error;

TesseraClient *client = NULL;
TesseraTicket ticket;
tessera_job_submit(&ask, &client, &ticket);     // returns once the daemon decides
/* the job runs */
tessera_job_release(client, &ticket, &error);
```

[The guide](includes/compute/tessera/README.md) gives each field, each answer of the daemon, and what to do with it.

## Build

```sh
git clone --recurse-submodules https://github.com/dstroy0/tessera.git && cd tessera
includes/compute/tessera/build.sh                    # the daemon and tessera_run, in build/tessera_host
utils/test/includes/compute/tessera/run.sh           # the same, with the tests
```

Where nvcc is on the path, the build takes it. On Windows the build needs nvcc and MSVC. A Linux machine with no CUDA toolchain builds the daemon and `tessera_run` with its C++ compiler.

The submodules are MMgr, embedded_types, export and base.

## Install the service

No client starts the daemon. The system's service does: systemd on Linux, launchd on macOS and the service manager on Windows. The program `imp` of [tabvla](https://github.com/dstroy0/tabvla) installs it:

```sh
imp file tessera install        # start, stop, reinstall and clean are the other words
```

The system asks for its rights first. Until the service runs, a client finds no daemon and stops with an error.

## In this repository

- **The daemon, the client and `tessera_run`** ([`includes/compute/tessera/`](includes/compute/tessera)).
- **The service** ([`includes/compute/tessera_service/`](includes/compute/tessera_service)). It has a file for each system.
- **The tests** ([`utils/test/includes/compute/tessera/`](utils/test/includes/compute/tessera)). They run against a daemon of their own, apart from the system's.

The [workbook](theory/workbooks/tessera/tessera_scheduler.md) gives the theory of the scheduler.

## Licensing

Tessera is free to use under the AGPL, always. The commercial contract and the educator's license each bind the signer to each condition of use. [Licensing](docs/licensing.md) says which one governs a use.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
