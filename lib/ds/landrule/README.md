# lib/ds/landrule

Two decisions about the line of changes in `lib/ds/landline`: what to build next, and what may land. Pure functions that
only read a `landline`; no state, no clock. A caller enters what follows as facts of the line and asks again.

`landrule_next_build(line, now_s)` answers with one step:

| Step | Meaning |
|---|---|
| `LANDRULE_START` | build main plus the first `depth` changes; `digest` is the one of that tree |
| `LANDRULE_VOID` | build `number` has no end 60 minutes after its start: enter it as ended, void. No change is blamed |
| `LANDRULE_NOTHING` | nothing to do now |

- **Stacks.** The first 4, the first 8 and the first 12 changes, or as many as wait. The shortest missing one comes first.
- **Three at once.** No start while three current builds run. Builds that are not current do not count.
- **Missing** is a tree without a build, or with one that ended but can neither land nor has an open red: the machine
  failed, it was void, it had more reds than were named and the named ones are cleared, it saw another number of checks
  than required, or it is a green repair that began before main went red.
- **Red main.** Only one stack: all waiting repairs, up to 16. Without a repair nothing is built.

`landrule_may_land(line)` answers with the depth of the deepest stack that may land, or with 0 and a reason. The reason is
the one of the shortest stack that has a build.

| Reason | Why nothing lands |
|---|---|
| `LANDRULE_LANDING_OPEN` | another landing is open |
| `LANDRULE_NO_BUILD` | no stack has a current build |
| `LANDRULE_BUILD_RUNS` | the build has no end yet |
| `LANDRULE_BUILD_FAILED` | the machine failed, or the build was void |
| `LANDRULE_RED_OPEN` | a named red is not cleared |
| `LANDRULE_REDS_UNNAMED` | there were more reds than were named |
| `LANDRULE_CHECKS_DIFFER` | checks seen are not the checks required, or none was required |
| `LANDRULE_MAIN_RED` | main is red and the stack holds no repair |
| `LANDRULE_BEFORE_RED` | the build did not begin after the newest red mark of main |

- **Whole seconds.** A build that began in the same second as a red mark of main does not count as after it. A caller
  that starts a repair in that second pays for a second build.
- **A repair that mends nothing** stays in the common stack. Its build keeps an open red and does not land. The next repair
  makes a new tree with both, and when that is green both land. So it blocks no later repair up to the limit below, and
  needs no blame.
- **Limit.** When all 16 builds the line remembers are current, `landline` refuses a further start (`LANDLINE_BUILDS_FULL`).
  `LANDRULE_START` for the same stack then comes again each time, and that stack waits until a built change leaves or main
  changes. The build of the tree that is main now is one of the 16. So when repairs join one by one after a landing and
  none mends main, 15 of them are built and the 16th waits.

Changing the batch size, predicting, urgent changes, choosing a machine and stopping a build: not here.

`tests/landrule_build_test.c` covers what is built, `tests/landrule_land_test.c` each reason, and `tests/landrule_fuzz.c`
random facts against a plain computation. It then follows the two answers with green builds until the line is empty;
a refused start is right only when all 16 builds are current, and then main moves. The empty input is such a full line.
