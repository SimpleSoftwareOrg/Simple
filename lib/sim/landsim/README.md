# lib/sim/landsim

The landing order in simulation: a driver between `landline` (the line of changes), `landrule` (what to build, what may
land), `landblame` (whose fault a red is), `landbook` (what each run said) and an invented `landworld`, judged by `landscore`.

Start a world, fill a `landsim_setup` (log, capacity, slots of a machine, end, the three functions of the rules) and call
`landsim_run` once. It goes from event to event up to `ends_s` and closes the score. It says false when it had to stop
before: the log was full, the world refused an order, or `blame` gave an answer that does not fit its question. All storage
is the caller's. A `landsim` is about 101 KiB and a record about 330 bytes, so keep them in static storage.

- **Log.** Each step is a record, written before anything is done about it: a fact of the line, `run asked` or `run
  answered`. `landsim_fold` is the only thing that changes the state; the same log gives the same bytes again. Builds and
  runs share one count of numbers. A fact that the line refuses leaves no record.
- **Changes.** The line is compared with the world's open changes at every event, so what was refused is offered again.
  The last 16 of the 64 places are kept for repairs: a line full of others could not leave a red main again.
- **Landing.** `landing`, the move of main and `landed` happen in the same second.
- **Machines** do one job at a time. Runs of single checks come before builds. A job goes to the free machine whose last job
  is the oldest, a repeat first to one that was not asked for this check on this tree yet, or that has not tried this build.
  Which machine may get work: see below.
- **Void.** A run without an answer after 10 minutes, a build after 60. Both are asked for again. A build that is no longer
  current is stopped at once; the score counts its work in full. An answer that comes for it later changes nothing.
- **Questions.** One for each red check that is not marked on main, about the shortest current stack in which it is red. 8
  reds are needed when the book saw the check unsteady or a change of the stack was held before, otherwise 3. A question
  about a stack that is gone is dropped; its runs stay in the book. The reds of builds leave the last of the 8 places
  of a row to a run, because that one goes to a second machine.
- **Verdicts.** `CHANGE`: the change left, with the check and the one it was held behind. `TOGETHER`: held. `UNSTEADY`: red
  cleared. `MAIN`: main red.
- **Red main.** The marked checks run on main again every 10 minutes. One green takes the mark away. When a marked check is
  red in the build of all waiting repairs, it runs on that stack too: at once, then every 10 minutes, also when a new
  repair changes the stack. One green clears that red. So the repair of a check that is flaky as well lands in the end;
  reds alone blame nobody and never stop this. A repair can still be sent back wrongly through another flaky check; then
  main stays red until the next one arrives.
- **Repairs never wait for each other.** While main is red no repair is held behind another one: main may need both. A
  check that is red only with both runs on the stack of all repairs in the same way, at once and then every 10 minutes,
  until it is green. A repair that was held before main went red leaves the line and joins again with a new seat. Two
  repairs that really break a check together stand still until one is taken back.
- **Other rules.** A replaced `blame` must name a step of its question: at least 1 for `CHANGE` and `RUN_ALONE`, at least 2
  for `TOGETHER`. Any other answer, `NO_QUESTION` too, ends the run without a fact.

## Bad machines

This belongs to the simulation only. In real use it is the work of whoever places jobs on machines, not of the landing
order. All of it is folded from the log, so the same log gives the same again.

- **Doubts.** `landbook` counts the checks for which only this machine was contradicted. With 3 or more doubts a machine gets
  no work (`landsim_is_out`). Never more than half of the machines are out, those with the most doubts first, with equal
  doubts the lower number. One machine alone is never out.
- **Pauses.** After 2 answers `machine failed` in a row, or one void build or run, a machine gets its next job only after 1
  minute, then after 2, 4 and so on, at most 60. A red or green answer ends this. A build that is stopped because it is no
  longer current says nothing about its machine.
- **Witnesses.** A red needs 2 machines only while another one can tell. A machine that is out or in a pause is not waited
  for; the word of one that is out is checked by another one. When one machine has filled the 8 places of a row, its word
  is enough, because a second red could not be kept.

What the doubts cost when all machines are sound: three checks red in 3 of 19 runs, 40 worlds with 220 changes for each
line.

| Machines | Worlds in which one was out | Share of all machine time |
|---:|---:|---:|
| 2 | 3 | 1.7% |
| 3 | 1 | under 0.01% |
| 4 or 5 | 0 | 0 |

**Limits.** With two machines the wrong one can be out for good: the other one is then never contradicted, and if that one
is sick, main can stay red. When only one machine can tell, its word alone counts, so a sick one blames wrongly. Machines
that are red for the same checks do not contradict each other: they are not found and can blame wrongly too.

## Wrong blame through unsteady checks

40 worlds with 100 good changes and 4 machines, about 1 check in 20 unsteady:

| An unsteady check is red in | Changes sent back wrongly |
|---|---:|
| 3 of 19 runs | 0 of 4,000 |
| 7 of 11 runs | 56 of 4,000 |

Steady faults blamed nobody wrongly, and nothing landed that broke a check for good.

## A stop

`setup.stop` lets the driver lose its whole state once, at record number `record` (from 1; 0 is never) and one of three
moments: before the record is written, after that and before its action, or after the action. The stop lasts `lasts_s`
seconds, in which the world goes on. Then the state is folded from the log again. `lost`, when it is given, gets the state
that was lost: it is the fold of the log up to there, byte for byte.

- **An open landing** is settled by the whole history of main, not by its tip. The history holds our tree: `landed`, and then
  `main moved` if somebody came after it. Main is still the old one: main is moved now. Otherwise `main moved`; the changes
  stay in the line and every build begins again. `landing` is not written a second time. A change that its author takes
  back while its landing is open lands.
- **A change that was sent back** in the last record is closed in the world again; closing it twice does no harm. The score
  judges the verdict when its record is written, against the main of that moment, not after the stop.
- **Changes** that came or went in the meantime are found because the line is compared with the world's open changes.
- **Jobs** go on in the world. Their answers are waiting when the driver is back, also the one that was not written down yet.
  A job that was written down but never started has no answer: it is void after 10 or 60 minutes.

## Answers

`setup.post` makes answers bad: one in `late_one_in` jobs, drawn from its number, answers `late_s` later, and each answer
comes `repeats` times more, every `again_s` seconds. An answer carries the number of its job. It counts only while the
driver waits for that number, so a late or repeated one leaves no record. The world remembers 32 jobs; when there are
more, it forgets the oldest one that nobody waits for.

Main moves from outside through the `outside` rows of the plan, during a stop also while a landing is open.

Not here: repairing a machine, loads and sizes, a real log or disk, more than one stop in a run.

`tests/landsim_fold_test.c` covers the fold, `tests/landsim_faults_test.c` each planted fault,
`tests/landsim_flaky_test.c` unsteady checks and the table above, `tests/landsim_work_test.c` machines, void jobs, the full
line and the full log, `tests/landsim_bad_rules_test.c` three bad rules that the score sees
and answers that do not fit,
`tests/landsim_machines_test.c` bad machines and doubts, `tests/landsim_pause_test.c` the pauses,
`tests/landsim_every_place_test.c` a stop at each record and each moment of a world with all faults,
`tests/landsim_stop_test.c` what a stop must settle, and main moved from outside, `tests/landsim_post_test.c` old, late and
repeated answers, `tests/landsim_random_test.c` 100 random worlds, `tests/landsim_fuzz.c` any world, also with bad machines,
a stop and bad answers. Its worlds are
short (at most 49 changes and 9 hours), so that 20,000 inputs end in minutes.
