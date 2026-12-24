# tools/bench/phase3: the phase 3 measurement (T609a)

Measures phase 3 of the port against the old code and writes `plan/wave5/phase3-measure.md`: the tables of
`plan/wave5/port.md` 4.9 (M1 to M4 and the prediction of M3b), filled, and nothing else. Contract: the T609a row of
port.md 11.1, section 4.9, rulings AW4, AY1, AZ1 and BA1.

Phase 6 (T695a) deleted the old half (`phase3_old`, its tests and `tests/data/small.dlog`) and the Python driver
that timed the two sides (`bench.py`, `eventfile.py`, `lines.py`, `report.py` and their tests): they ran
`tools/parity/old`. `cases.py` (the workloads, `tests/test_cases.py`) stays: `tools/bench/perf` uses it. The measurement stays in `plan/wave5/phase3-measure.md`; the driver is in the history before the
tag `wave5-old-final`. What stays is the new half, whose tests pin the club's plan and replay.

## Programs

| Program | Command | Prints |
|---|---|---|
| `phase3_new` | `plan` | `system <n> <name> step_bytes <b> inbox_inputs <i> bound <b>` per system (the largest static step bound of `evplan` over `rt.started`, the inputs, a routed refusal and the routed kinds, as `club_wiring_test`); `marks floor <F> step <S> drain <D> push <P>` (host 7.3's formulas over the declared budgets, as `club_host_test`); `tick <system> <subsystem>` per `clock.tick` input; `kind <system> <kind> <entry>` per kind of the plan |
| `phase3_new` | `replay <event file> verify\|fold\|refold <rounds>` | loads the file into `simfs` once and runs `evreplay_run` verifying (`verify`), `evreplay_run` with `fold_only` (`fold`) or `evhost_open` and `evhost_close` with the club's template (`refold`, the file cut back to its length after each round) `rounds` times; `replay <pass> rounds <k> bytes <b> records <n> result <code>` |
| `phase3_new` | `record <event file>` | runs `small.case` and writes the event file |
| `phase3_new` | `summary <event file>` | the lines of `small.summary` |
| `phase3_new` | `state <event file>` | folds the file and prints the lines of `small-prev.state` |

Exit 0, 1 when a round failed (the line is printed on standard error), 2 for usage or a file that cannot be read.
Files up to 16 MiB; at most 100,000 rounds. A program reads the clock nowhere: `bench.py` times it with and without
its rounds.

## Tests

C: `phase3_plan_test` (the pinned bounds and marks, twenty tick bindings, a name for every kind), `phase3_replay_test`,
`phase3_summary_test`, `phase3_new_program_test`.

No recording of the club's run is committed, so a changed word needs none. `phase3_record` runs `tests/data/small.case`
on the simulator in memory and gives the same bytes on every run, in release and san, on any machine (about 0.3 s in
release, 0.5 s in san). The replay tests verify, fold and refold that file.

Comparing a build with itself says nothing about a change, so what the run holds is committed as text,
`tests/data/small.summary`, and `phase3_summary_test` compares it:

| Line | Meaning |
|---|---|
| `kind <system> <event> <number> <records> <sum>` | every record of that kind; the sum chains each payload, its time and the kind of the record before it, so a changed byte, one record more and two records of different kinds that change places all show; two neighbouring rows that change places do not move the row lines |
| `row <system>.<slot> <row kind> <index> <name> <records> <sum>` | one declared row (a tool, family, action, server or endpoint); a changed word changes its row's line alone |
| `open <records> <sum>` | the OPEN record: systems, catalog heads and routes |

The row hash inside `endpoints.verdict` is zeroed before summing, so that two changed words do not meet on one line.
COMMIT records are left out. Nor does the text show `seq` and `cause` in any head, the origin (system, `seq`, offset)
of a RECEIVED record, or the 64-byte file header: a damaged file is caught by the verifying replay, a changed engine by
the `evstep` and `evtest` tests. A change that moves these lines states why in its PR; the lines are written by

    phase3_new record /tmp/small.raw
    phase3_new summary /tmp/small.raw > tools/bench/phase3/tests/data/small.summary

(`//tools/bench/phase3:phase3_new`, release).

`tests/data/small-prev.raw` is a file written by an older build and is committed. The new build folds it `SAME` with
every record, refolds it through `evhost_open` as production does on a deploy, and arrives at the state of
`tests/data/small-prev.state` (one sum per selector; `declare.table` is left out, it holds addresses). A change of
a selector's layout or of what a fold does moves a line there:

    phase3_new state tools/bench/phase3/tests/data/small-prev.raw > tools/bench/phase3/tests/data/small-prev.state

Because the old file stands still, a kind added after it was written is never folded from an older build's file.
`tests/data/small-prev.lacks` lists the kinds the run has and the old file lacks, and a test keeps it exact. Whoever
would add the eighth line to it, or changes the file format (`RAWFILE_VERSION`, the record or OPEN layout: the old
file then no longer folds), renews the old file from main's tip in a PR of its own, then writes the state and empties
the list:

    phase3_new record tools/bench/phase3/tests/data/small-prev.raw

## Layout

`phase3_new.h`, `phase3_new_program.h`: the interfaces. `src/phase3_plan.c`, `src/phase3_marks.c`: the plan.
`src/phase3_replay.c`: replay and refold. `src/phase3_state.c`: the state sums. `phase3_record.h`, `src/phase3_record.c`:
the run of `small.case`. `phase3_summary.h`, `src/phase3_summary.c`: the text of a file. `src/phase3_files.*`: reading and
writing a file and a count. `src/*_program.c`,
`src/*_main.c`: the programs. `cases.py`: the workloads of `tools/bench/perf`.
