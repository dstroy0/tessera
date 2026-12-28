# The workbook of the scheduler

**Purpose:** One place that gives every idea the scheduler rests on, beside what is behind it.
**Scope:** `theory/workbooks/tessera/`. [The guide](https://github.com/dstroy0/tessera/blob/main/includes/compute/tessera/README.md) shows how to use the daemon.

## How an entry is retained

Every claim carries one status, and the status says what backs it:

| status | what it means |
|---|---|
| **proved** | an exact check ran over the whole set and found no exception; the count is given |
| **measured** | a number was taken on named samples; the number is given, and whether it survived |
| **built** | the code exists and runs; no measurement yet says whether it helps |
| **theory** | stated, not built |
| **refuted** | measured, and the measurement went against it; retained with the number, and never tried again blind |
| **not so** | fails on its own arithmetic or in any machine, before anything is measured; retained, with the reason |

A claim changes status only when a run changes it, and the claim names the run. An idea that failed stays, with the number that failed it.

## Entries

| file | what it holds |
|---|---|
| [tessera_scheduler.md](tessera_scheduler.md) | the scheduler: how jobs from separate processes share one device by memory, the accounting and its invariant, measuring by pid on Linux and Windows, one daemon per host |
