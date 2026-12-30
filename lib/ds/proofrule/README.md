# lib/ds/proofrule

Is a new check proven? Pure: the runs of one check go in, `PROOFRULE_PROVEN` or the first reason why not comes out. It runs
nothing, chooses no versions and keeps no state. A proof (rule R10) has five parts:

| Part | Needs |
|---|---|
| `BROKEN` | red on the broken tree, with the expected finding |
| `REPAIRED` | green on the repair |
| `TAKEN_OUT` | red with the same finding when the repair is taken out again |
| `STEADY` | the same answer in 20 runs on one tree |
| `QUIET` | no red on 300 older good versions, or on all there are when the project has fewer, but never fewer than 30 |

The reasons, in the order of the steps:

| Step | Reasons |
|---|---|
| is it a question at all | `NO_QUESTION`: a part, place or word outside of the lists, a tree 0, too many runs or named versions, or a needed `expected` or `versions` of 0 |
| every tree says one thing | `UNSTEADY` |
| broken, then repaired, then taken out | `NOT_BUILT`, `NOT_RED`, `OTHER_FINDING`, `NOT_GREEN`, `TOO_FEW` without a run |
| 20 runs on one tree | `TOO_FEW` |
| older good versions | `NOT_GREEN`, `TOO_FEW` |

- **Did not build** is never red, never quiet and no repeat. **Machine failed** counts as no run.
- **Every run of a place must be right,** not only one. Any two different answers on one tree are unsteady, whatever place it
  stands in. `tree` is the caller's number of a content: the same content has the same number.
- **A real old fault:** a red older version that a reader named in `finds` counts neither way. It is neither a quiet version
  nor one that the project has, so with more than 300 versions another one takes its place.
- **Versions are counted once,** however often they were run. `quiet_versions` and `repeats` of a proven answer are what was
  really seen: store them, count nothing again. `versions` is the caller's figure; too small a figure makes the proof too easy.
- **Parts:** the caller asks for what he needs (a trial check, a guard of a fault, the test of a repair) and `left_out` names
  the rest. `PROVEN` with parts left out is no whole proof: look at both fields.
- **A run that had nothing to judge** is no run: the caller leaves it out. At most 1,024 runs and 32 named versions.

`tests/proofrule_parts_test.c` has the parts, the reasons and what is no question, `tests/proofrule_quiet_test.c` the older
versions, `tests/proofrule_fuzz.c` any runs around a whole small proof, compared with a second computation.
