# run.clone

A module of the `run` subsystem of the `factory` system (#301). It is pure: no I/O, no allocation. It prepares each
run's own clone in `runs/<run_id>` under the work root before the run's container is asked for, as seven
process-driver runs (the app builds the rows with `apps/factory/clone_rows`; the names, step ids and output parsers
are the helper `run/clone`'s):

| Step | Row | Runs |
|---|---|---|
| 0 | `git-clone` | `git clone --quiet --no-checkout --no-hardlinks --template= --config=core.hooksPath=<hooks> -- <mirror> .` |
| 1 | `git-sparse` | `git sparse-checkout set --no-cone /* !AGENTS.md !CLAUDE.md !opencode.json !opencode.jsonc` + `!.opencode !.claude !.agents` |
| 2 | `git-switch` | `git switch --quiet --detach <base>` (`HEAD` when no base was asked) |
| 3 | `git-unremote` | `git remote remove origin` |
| 4 | `git-base` | `git rev-parse --verify HEAD`; its stdout is the base |
| 5 | `du-size` | `du -s --block-size=1 .`; its stdout is the size |
| 6 | `git-gate` | `git -c protocol.file.allow=always -c submodule.gate.url=<gate mirror> submodule update --quiet --init gate` |

A step runs as its own run id: the run id with bit 62 set and the step + 1 in bits 56 to 61 (`clone_step_id`), so
`run.keep` counts it as an ordinary run. Run ids are 1 to 2^56 - 1.

| Handles | Emits |
|---|---|
| `run.clone.wanted` | step 0's `run.wanted`, or `run.clone.failed` (bad, taken, full) |
| `proc.exited` of the current step | the next step's `run.wanted`; after step 6 `run.container.wanted`; or `run.clone.failed` |
| `proc.output_stored` of step 4 or 5 (stdout chunk 0) | `run.clone.based` or `run.clone.sized` |
| `proc.killed`, `proc.timed_out`, `proc.unknown`, `run.lost` of the current step | `run.clone.failed` (ended) |
| `proc.start_refused`, `run.refused` of the current step | `run.clone.failed` (refused) |
| `run.container.stop` of a working clone | `run.clone.failed` (stopped) and `proc.kill_wanted` for the step |

A step fails `exit` when it does not exit 0, and `output` when step 4 gave no base line or step 5 no size line. An
asked base must equal the checked-out one, else `mismatch`.

Folds, selector `run.clone` (976 bytes, eight slots): the want (claims a free slot, else the oldest ended one), the
base, the size, the failure, and a step's clean exit (the next step, or done). Reads: `run.clone` and `run.table`.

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
