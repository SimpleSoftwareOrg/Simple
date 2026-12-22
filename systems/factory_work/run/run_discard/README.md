# systems/factory_work/run/run_discard

The module `run.discard` (part of #309) removes what a finished run left on disk. The run's events, its stored output, its
branch and its pull request stay. Whether a run may be discarded is decided before, by the module that orders: this one
does not look at the runs.

`run.discard.wanted {run_id}` starts four steps, each a run of its own with the cwd `hooks`, a wall limit of 300 s and the
run id as its only argument:

| Step | Row | Removes under the work directory |
|---|---|---|
| 0 | `rm-run` | `runs/<run_id>` |
| 1 | `rm-cache` | `cache/<run_id>` |
| 2 | `rm-brief` | `briefs/<run_id>` |
| 3 | `rm-publish` | `publish/<run_id>` |

The ids are `steps_id(<seq of run.discard.wanted>, 48 + step)` and not the run's: `run.keep` refuses an id it still holds,
so discarding the same run again needs new ones. That is harmless, because removing a missing directory succeeds.

The end is always one `run.discarded {run_id, reason}`: 0 when all four steps worked, else the first failure. A failed step
does not stop the others, but a step that `run.keep` refuses does: `run.refused` answers `run.wanted` in the same step, and
the runtime allows no loop between the two. A step lost in a restart also ends the discard: a start of the host asks for no new
program, so its step stays small. Asking again is safe.

| Reason | When |
|---|---|
| 1 bad | the run id is 0 or above 2^56 - 1 |
| 2 taken | this run is being discarded |
| 3 full | four runs are being discarded |
| 4 refused | the driver or `run.keep` refused the step |
| 5 exit | the step's program failed |
| 6 ended | the step was killed, timed out, or was lost, as after a restart |

`run.keep` lets ten runs live at a time, agents and steps together, which is more than the factory asks for at once. A step
that finds no place is refused at once, and the discard ends with reason 4. The directories of the steps it did not reach stay; ask again later.

State: the selector `run.discard` (96 bytes), four slots of 24 bytes. No scratch.
