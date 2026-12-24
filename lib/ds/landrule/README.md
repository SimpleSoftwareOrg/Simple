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
  makes a new tree with both, and when that is green both land. So it blocks no later one of the 16 repairs in the stack,
  and needs no blame.
- **A place for every build.** The line remembers 17 builds in its 3,216 bytes: main and the stacks of 1 to 16 changes. No
  stack asked for here is longer, so `landline` never refuses such a start for want of a place. A caller that starts longer
  stacks of its own can fill all places; then `LANDRULE_START` comes again until one is free.

Changing the batch size, predicting, urgent changes, choosing a machine and stopping a build: not here.

`tests/landrule_build_test.c` covers what is built, `tests/landrule_land_test.c` each reason, and `tests/landrule_fuzz.c`
random facts against a plain computation: every start that is asked for finds a place. It then follows the two answers with
green builds until the line is empty. The empty input is the sixteenth repair after a landing.
