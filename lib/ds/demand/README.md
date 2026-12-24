# lib/ds/demand

What a job is expected to need, and what it claims from a machine. Pure, whole numbers only; `DEMAND_UNKNOWN` (all ones)
is "not known" and is never read as 0.

| Part | Content |
|---|---|
| `demand` | 36 bytes: expected run time, processor time, peak memory, disk space left behind, disk operations, disk KiB, network KiB; safe memory and safe disk space |
| `demand_claim_of` | the five figures a machine is asked for; false, and nothing written, when a safe value is unknown: the caller must give a first value |
| `demand_session_of` | a session claims its rest; the burst is the safe peak memory less the rest, 0 when the peak is below it; false when the peak is unknown |

| Figure | Claim |
|---|---|
| Memory, disk space | the safe value; only these two are hard limits |
| Processor | processor time / run time x 2/3, in thousandths of a core, so that 1.5 times the real cores can be booked |
| Disk operations a second | the larger of operations and KiB / 128, divided by the run time |
| Network KiB a second | KiB / run time |

A figure of the last three that cannot be computed is 0 and has its bit in `unknown`. That is so when one of its inputs is
unknown, also when only one of disk operations and disk KiB is, and when the run time is 0. Results are rounded down, so
18 jobs of one core fit 12 cores, and stop at `DEMAND_LARGEST`.

`tests/demand_test.c` has the hand-computed claims, `tests/demand_fuzz.c` compares any record with a second computation.
