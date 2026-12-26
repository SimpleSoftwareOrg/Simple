# tools/lake/farmmake

Invents machines, classes and days of jobs for `tools/lake/placereplay`, so that every placement rule is tried on the same farms
and the same days. **All of it is invented**: it shows whether one rule is better than another on the same farm, never how fast a
real farm is. The patterns follow no real record.

| Command | Writes to standard output |
|---|---|
| `farmmake machines SEED COUNT` | a machines file; COUNT is 1 to 24 |
| `farmmake machines twenty` | the named set: the same as seed 20 with 20 machines |
| `farmmake classes SEED CLASSES` | a classes file; CLASSES is 1 to 64 |
| `farmmake day SEED JOBS CLASSES [LEFT_OUT]` | a jobs file; JOBS is 1 to 65,536, LEFT_OUT 0 to 100 percent, 0 when not given |

Exit codes: 0 done, 1 usage, 6 the output cannot be written (then it is not complete). SEED is any 64-bit number.

- The same seed gives the same bytes, now and later: only whole numbers and `lib/sim/simrng`, and digests in the tests. A change
  that gives `twenty` other bytes needs another name for the set.
- Make the classes and the day with the same SEED and CLASSES. The machines may have any seed.
- **Machines** have 4, 8, 12, 16, 24, 32, 48 or 64 cores and a speed of 500 to 2,000 per mille. Memory is 4 GiB for a core. In
  each block of five (`m01` to `m05`, `m06` to `m10` and so on) one of the last four has only 1 GiB for a core, and one, perhaps the
  same, has a slow disk with 300 operations a second in place of 100,000. `m01` is always the reference machine (16 cores, speed 1,000), and every job says it ran there.
- **Days:** `SEED % 3` chooses the pattern: 0 even, 1 a morning peak with half of the jobs from 8:00 to 11:00, 2 waves of 40 jobs of
  one kind.
- **Kinds:** a class has seven short kinds and a long one. About 9 of 10 jobs, or of 10 waves, are short. A figure lies within 25% of
  the usual one of its kind; one job in 50 has four times its usual memory.
- **LEFT_OUT** empties this share of the figures for memory, disk space, disk operations, disk and network; all others stay the
  same. Run time and processor time always stay, because the replay leaves out a job without them.

## One replay

    farmmake machines twenty > machines
    farmmake classes 1 8 > classes
    farmmake day 1 5000 8 > jobs
    placereplay machines classes jobs 4 1

The last part of its output, with tabs shown as spaces:

    prognosis                    faster_percent  more_stopped  slower_seeds  goal
    fixed                        23              0             0             reached
    statistics                   33              -75           0             reached
    true memory and disk space   32              0             0             reached
    all true                     31              0             0             reached

So on this farm `placerule` is 23% to 33% faster in the mean than arrival order with the first machine that fits.

## Tests

| Test | Covers |
|---|---|
| `farmmake_bytes_test` | first rows and digests of all files, `twenty` and the largest day among them; the same seed, another seed |
| `farmmake_read_test` | `placereplay_read` takes 200 seeds; figures left out, much memory, patterns, waves, long jobs, poor machines |
| `farmmake_request_test` | the commands, the limits, an output that refuses |
| `farmmake_fuzz` | any seed and size is read back, sorted and within one day; an accepted command is within the limits |
