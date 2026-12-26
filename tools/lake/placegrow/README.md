# tools/lake/placegrow

Answers how much faster a recorded day of jobs becomes with one or two more machines, or with more memory, processors or disk
space in the present machines, including when the answer is `brings nothing`.

    placegrow MACHINES CLASSES JOBS SEEDS CHOICES

It uses `tools/lake/placereplay:read` and `tools/lake/placereplay:play` with the prognosis `statistics` and the rule
`placerule` (`PLACEREPLAY_LEAST_LOADED`). The readers, the simulation, the prognosis and the rule come from there. Four small helpers
are repeated, because the headers of `placereplay` do not offer them: the name check, the search for a machine by name, and the
loading and writing of files.

**Read the result as a direction, not a forecast in seconds.** A day laid over itself is not a busier day, and recorded times
already reflect how jobs slowed each other down under the old placement.

- **SEEDS** runs seeds `1, 2, ...` up to `SEEDS` (1 to 1,000). The same input and seed always produce the same bytes.
- **Loads** run `1, 2, 3, 4` and `6` copies of the day for `today` (no changes) and for each named choice.
- For each choice and load the output prints `mean_ms`, `ninety_ms`, `short_mean_ms`, `short_ninety_ms`, `longest_wait_ms`,
  `stopped`, `not_ended` and `gain_percent` against `today`.
- The first four count only jobs that ended. `short_mean_ms` is the mean answer time of ended jobs with
  `run_ms < PLACESIM_SHORT_MS` (60,000 ms), or `0` if none ended. `not_ended` counts the jobs that never ended: they
  fit no empty machine, or were stopped even with the memory or disk space of the largest one.
- These figures are means over the seeds, rounded up so that a rare stop does not show as 0. One copy of the day is the same for
  every seed, so load `1` runs once.

## How a choice is judged

A choice can let jobs run that fit no machine today. Then `mean_ms` of today and of the choice are over different jobs, and `mean_ms`
can rise although nothing became slower. So two things are compared:

- **The gain.** `gain_percent` compares the mean answer time of only those jobs that end both today and with the choice, summed over
  the seeds. It is a whole number, cut toward 0 without floating point. It is `0` when there is no such job or their mean today is 0.
- **The jobs that end.** The last lines say how many more or fewer jobs end at load `1`, for example `0%, 20 more jobs end`.

The summary has one line per choice, with the result at load `1` (the recorded load) and the first load that brings 20%:

| At load `1` | It says |
|---|---|
| as many jobs end, gain below 5% | `brings nothing` (never `small gain`) |
| as many jobs end, gain of 5% or more | the gain, such as `12%` |
| more jobs end | the gain, also when it is small or below 0, and how many more jobs end; never `brings nothing` |
| fewer jobs end | `brings nothing` and how many fewer jobs end, whatever the gain is |

The first 20% load is the first of `1, 2, 3, 4, 6` at which no fewer jobs end than today, and either the gain is at least 20% or
at least 20% more jobs end; or `none`.

At 4.9% gain (for example 1,000 ms to 951 ms) the choice says `brings nothing` and `gain_percent` is `4`. At 5.0% gain (1,000 ms to
950 ms) it says `5%`.

## How long it takes

The time grows with the queue: the same jobs take much longer on fewer machines. Measured with 5,000 invented jobs of
`tools/lake/farmmake`, 8 seeds, today and 2 choices, on a shared workstation with `-O2`:

| Farm | Time |
|---|---|
| 20 machines, a short queue | 6.5 s |
| 8 machines | 62 s |
| 4 machines, a long queue | 173 s |

So a farm with a long queue does not end within 60 s. Fewer seeds help: the time grows with SEEDS and with the number of choices.

## Choices file

Tab-separated text, header `choice\tchange\tvalue`, each line ending with `\n`. Every change applies to `today` for the named
choice; multiple lines with the same choice name apply together in order. Lines for different choices are independent.

| `change` | Line shape | Effect |
|---|---|---|
| `add` | `choice\tadd\t<machine line>` | adds a machine in the exact `placereplay` machines form (8 fields, validated by `placereplay_read_machines`) |
| `memory` | `choice\tmemory\t<machine>\t<factor>` | multiplies `memory_kib` of `<machine>` by whole number `factor` (>= 1) |
| `processors` | `choice\tprocessors\t<machine>\t<factor>` | multiplies `processor_milli` of `<machine>` by whole number `factor` (>= 1) |
| `disk` | `choice\tdisk\t<machine>\t<factor>` | multiplies `space_kib` of `<machine>` by whole number `factor` (>= 1); `disk_ops` stays unchanged |

Limits (all memory is static, no allocation):

- At most 24 machines (`PLACEREPLAY_MACHINES`), both in `MACHINES` and after any choice's `add` lines. More than 24 machines are
  refused with one clear line.
- At most 16 choices (`PLACEGROW_CHOICES`) and 64 change lines (`PLACEGROW_CHANGES`).
- Choice names follow the same rule as machine names (1 to 32 visible ASCII bytes) and may not be `today`.
- `factor` is a whole number >= 1 without sign or leading zero, and must keep the multiplied figure at most `DEMAND_LARGEST`.
- Adding a machine whose name already exists in `today` or earlier in the same choice is refused with its line number.
- Referencing an unknown machine in `memory`, `processors` or `disk` is refused with its line number.
- An empty `CHOICES` file (header only) is accepted and outputs `today`.

## Exit codes

| Exit code | Meaning |
|---|---|
| 0 | done |
| 1 | usage |
| 2 | an input file cannot be read or is too large, a line is refused, more than 24 machines, more than 65,536 jobs with 6 copies, or outside the limits of `placesim` |
| 6 | the output cannot be written |

## Not in it

Prices, a recommendation to buy, a screen, fractional multipliers, or changing `disk_ops`, `net_kib`, `speed` or `held_s` of
an existing machine.

## Tests

| Test | Covers |
|---|---|
| `placegrow_choices_test` | valid choices (`add`, `memory`, `processors`, `disk`, multi-line, interleaved, empty), unknown machine with line number, all refusal reasons with line numbers; at the limit and one above it: machines, choices, change lines, name length, factor, multiplied figure |
| `placegrow_run_test` | idle farm second machine brings nothing (load 1 vs load 6), memory vs processors bottleneck, more and fewer jobs that end, the gain over jobs that end both times, determinism, 4.9% vs 5.0%, first 20% load, the whole table, disclaimer, no `small gain`, `short_mean_ms`, 1,000 and 1,001 seeds, limit and write errors |
| `placegrow_choices_fuzz` | accepted choice files stay within all machine, choice, change and figure limits |
