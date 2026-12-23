# run.clone

A module of the `run` subsystem of the `factory` system (#301). It is pure: no I/O, no allocation. It prepares each
run's own clone in `runs/<run_id>` under the work root before the run's container is asked for, as seven
process-driver runs (the app builds the rows with `apps/factory/clone_rows`; the names, step ids and output parsers
are the helper `run/clone`'s):

| Step | Row | Runs |
|---|---|---|
| 0 | `git-clone` | `git clone --quiet --no-checkout --no-hardlinks --template= --config=core.hooksPath=<hooks> -- <mirror> .` |
| 1 | `git-sparse` | `git sparse-checkout set --no-cone /*` + `!NAME` for each of `patch_agent_names` (`../patch`) |
| 2 | `git-switch` | `git switch --quiet --detach <base>` (`HEAD` when no base was asked) |
| 3 | `git-unremote` | `git remote remove origin` |
| 4 | `git-base` | `git rev-parse --verify HEAD`; its stdout is the base |
| 5 | `du-size` | `du -s --block-size=1 .`; its stdout is the size |
| 6 | `git-gate` | `git -c protocol.file.allow=always -c submodule.gate.url=<gate mirror> submodule update --quiet --init gate` |
| 7 | `git-follow` | follow-up runs only: `git --attr-source=4b825dc642cb6eb9a060e54bf8d69288fbee4904 apply --index --whitespace=nowarn <blobs>/<hash>` |
| 8 | `git-follow-diff` | follow-up runs only: `git --no-replace-objects --attr-source=<the same> diff --cached <fixed options> <base> --` |

A step runs as its own run id: the run id with bit 62 set and the field in bits 56 to 61 (`clone_step_id`), so
`run.keep` counts it as an ordinary run. Steps 0 to 6 use fields 1 to 7; steps 7 and 8 use fields 43 and 44
(`STEPS_FOLLOW_FIRST`, `STEPS_FOLLOW_LAST`). Run ids are 1 to 2^56 - 1.

| Handles | Emits |
|---|---|
| `run.clone.wanted` | step 0's `run.wanted`, or `run.clone.failed` (bad, taken, full; `full` also when no follow place and id <= `unplaced`) |
| `proc.exited` of the current step | the next step's `run.wanted`; after step 6 `run.container.wanted` (or `run.clone.check` for a follow-up run, or `run.clone.failed` store when `patch_bytes` is 0); after step 8 `run.container.wanted`; or `run.clone.failed` |
| `run.clone.check` of a working follow-up at step 7 | step 7's `run.wanted`, or `run.clone.failed` (store, content) |
| `proc.output_stored` of step 4 or 5 (stdout chunk 0) | `run.clone.based` or `run.clone.sized` |
| `proc.killed`, `proc.timed_out`, `proc.unknown`, `run.lost` of the current step | `run.clone.failed` (ended) |
| `proc.start_refused`, `run.refused` of the current step | `run.clone.failed` (refused) |
| `run.container.stop` of a working clone | `run.clone.failed` (stopped) and `proc.kill_wanted` for the step |

A step fails `exit` when it does not exit 0 (step 7 fails `different`), and `output` when step 4 gave no base line or
step 5 no size line. An asked base must equal the checked-out one, else `mismatch`. For a follow-up run, step 7 checks
the stored patch size (`store`) and runs `patch_check` (`content`, using scratch for `patch_sum`) before starting git.
Step 8 checks that stdout came in one piece with the same hash (`pieces` for more than one piece, `different`
otherwise).

Folds, selector `run.clone` (1432 bytes, eight 128-byte slots, eight 48-byte follow places, `unplaced`): the want (claims
a free slot, else the oldest ended one; sets `followed` when the run has a follow place), `run.follows` (takes the place
with the same run id, else a free one; never takes a place in use, and records the greatest run id that got none in
`unplaced`), `proc.output_stored` of step 8 (stdout only: sets `same` and `pieces`), the base, the size, the failure
(also frees the follow place), `run.brief.failed` (frees the follow place, including stops with reason 12; a refused second brief, reason 1 to 3, leaves the place of a run at work alone), and a
step's clean exit (the next step, or done and frees the follow place). Every `run.container.wanted` passes through one
guard: a slot with `followed` emits it only at step 8 with its place still there and the comparison good, else
`run.clone.failed` (`different`). Reads: `run.clone` and `run.table`.

Step 6 fills the `gate` submodule from a second local mirror (`<work root>/gate-mirror`), named on the command line
only, so the clone keeps no path of it. A repository without that submodule fails the step (`exit`).

The mirror (`<work root>/mirror`) is made once by the operator (`git clone --mirror <url> mirror` in the work
root) and refreshed with `git -C mirror fetch --prune`; the factory only reads it. The hooks directory
(`<work root>/hooks`) is made empty at start. The clone has no remote and no credential, and no system or user git
setting applies. Agent and OpenCode files are hidden by the sparse checkout, at every depth, whether a name
is a file, a folder or a link. The list starts with `/*` and not with `*`: a `*` matches each file inside a hidden folder
again and brings it back. The hidden files stay in the index, so `git diff`
against the base does not show them, and the repository's agent rules are read from the mirror at the base
instead (#300). A start patch for a continued run is #305; removing clones is #309.
