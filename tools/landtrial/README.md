# tools/landtrial

Is the landing order of `lib/sim/landsim` better than the simplest rules, and where is it not? One command prints a table.

    landtrial SEED

It reads no file and opens no socket. The same seed prints the same bytes. The whole table takes about a second. Exit code 0 means that the
table was printed, whatever it says; 1 means a wrong `SEED`, or a run that ended too early.

**Worlds.** Six cases, each with 8 seeds from `SEED` on: 200 changes, 600 checks in 64 packages, 4 machines with 8 slots. All rules get the same
worlds. In every case 1% of the changes make a check red now and then, 0.5% of the checks are so from the start (3 of 19 runs), and 2% of the
changes are taken back. A seventh case has checks that are red in 7 of 11 runs. It is only shown and is no condition. All numbers are invented;
they stand in `src/landtrial_cases.c`.

**Rules.** `one`: one change after another. `8`: batches of 8 with halving. `same` and `other`: red checks are repeated on the same machine or on
another one. `the order` is the landing order. The one build of a simple rule gets the slots of all machines, a build of the order those of one.

**Numbers** are means over the seeds, `worst seed` is the largest one. Build work and builds are divided by the landed changes.
- Waits go from the arrival to the landing; a wrongly returned change waits until the end of the run. `none`: in at least one seed nothing landed.
- `left over`: changes that neither landed nor went back. They have no wait, so no case with one of them counts as reached.
- Build work does not hold the runs of single checks. A build of the order that was stopped counts in full.
- `waited for a red main they do not touch`: the minutes that the changes of a world waited together while a check was always red on main that they
  do not touch. Changes that landed count up to then, those that were taken back up to then, those left over or wrongly returned up to the end.
  Changes that were rightly sent back are not counted, because the score does not keep when they went. Only shown. It helps to decide later
  whether such changes may land in the meantime.

**Comparison.** With the simple rule that has the least wrong blame, and when equal the shortest 90th wait. The last line is `reached`, or `not
reached` with each case and condition that failed. In every case:

| Condition | Name when it fails |
|---|---|
| no wrong landing | `wrongly landed` |
| at most 1 wrong blame in 200 changes | `wrong blame` |
| the 90th wait of 100 is not longer | `90th wait` |
| at most 1.25 times the build work for each landing | `build work` |
| something landed in every seed, and nothing is left over | `nothing landed or changes left over` |

**With a broken main the wait can be longer.** The order notices the red main and lets innocent changes wait for the repair. A simple rule sends
them back at once: they are no longer in its way, and those that land have waited less. There is no exception for this case.

**Limits.**
- A build of the order is void after 60 minutes, and a void build leaves no green results. When the first build of all checks takes longer on one
  machine, nothing ever lands. The slow cases are chosen below that; `tests/landtrial_run_test.c` holds them there.
- Machine 0 is the sick one, the machine on which the simple rules build.

`tests/landtrial_judge_test.c` covers each condition at its limit and the choice of the simple rule, `tests/landtrial_cases_test.c` that each
case is what its name says, `tests/landtrial_text_test.c` every cell and word of a table, `tests/landtrial_table_test.c` the last line and two planted
bad rules, `tests/landtrial_run_test.c` the sums, `tests/landtrial_untouched_test.c` the last number, `tests/landtrial_fuzz.c` any small world.
