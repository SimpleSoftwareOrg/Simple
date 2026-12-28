# systems/factory_work/run/run_brief

The module `run.brief` (#300) writes a run's brief before its clone. It handles `run.brief.wanted {run_id, task_id,
wall_limit_ms, issue}`, runs its steps and then asks `run.clone.wanted` with the commit the brief quotes. The pure
work (the card reader, the Done-when list, the render) is `../brief`.
The issue comes with the decisions of its comments (`../brief`).
The step limit the brief tells is the one `run.ledger` keeps for the run.

| Step | Row | What |
|---|---|---|
| 0 issue | `gh-issue` in `gh` | `gh api repos/SimpleSoftwareOrg/jui/issues/<issue> --jq {title,body,author_association,pull_request:has("pull_request"),labels:[.labels[]\|{name}]}` |
| 1 head | `git-head` in `mirror` | `git rev-parse --verify HEAD`: the base, as `run.brief.based` |
| 2 rules | `git-rules` in `mirror` | `git show <base>:AGENTS.md <empty tree> <base>:.github/factory/brief.md`: both files with a mark between them |
| 3 store | none | `run.brief.compose`, then the brief as `io.blob_part` and `io.blob_close` |
| 4 put | `install-brief` in `briefs/<run_id>` | `install -m 0444 <--dir>/blobs/<hash> brief.md` |

A follow-up run (`run.follows` came before its `run.brief.wanted`) has other steps: the issue is read again, the head step is left out, because
the base is the one in `run.follows`, and the brief carries the note. Between store and put comes step 5, scan: `factory-scan-text` in `mirror`
with the hash of the stored brief, 120 seconds. It looks at the finished brief, for the model key or the tokens of a login. Only exit 0
goes on to the put, with the same hash.

When the brief is composed, `run.brief.titled {run_id, title_bytes}` gives the issue's title as `gh` printed it at Start,
cut to 200 bytes at a whole character (none for an empty title). `run.ledger` keeps it for the pull request.

Each step is a run of its own (`../brief` has the ids) with a 120-second wall limit. Then the module emits
`run.brief.ready` and `run.clone.wanted {run_id, task_id, wall_limit_ms, base}`.

## Failures

`run.brief.failed {run_id, task_id, step, reason}`: 1 bad (run id 0 or at least 2^56, issue 0), 2 taken, 3 full
(eight briefs at work), 4 refused (by the driver or `run.keep`), 5 exit (non-zero or a signal), 6 ended (killed,
timed out, unknown, lost), 7 output (not exactly one stdout chunk, or no base), 8 issue (the card cannot be read, the issue has more
comments than were read and the project names its people, the
list is over 6,144 bytes, or the brief cannot fit), 9 no done (no `## Done when` list with an item), 10 rules
(`AGENTS.md` or `.github/factory/brief.md` is not in the base commit, git ends with 128; or `brief.md` is empty there; or both are over 16,384 bytes together), 11 store (no scratch, or the blob driver refused), 12 stopped
(`run.container.stop`: the slot fails and its open step is killed), 13 outsider (the issue was written by someone
outside the repository, or the author relation is missing), 14 pull (the number belongs to a pull request, not to an
issue), 15 secret (the scan found a key or a login token), 16 unchecked (the scan ended in any other way than exit 0 or 1). Reasons 1–3 never take a slot.
A follow-up run whose base is not 40 hex digits fails at step 1 with reason 7.

## State

`run.brief` (9,848 bytes): eight slots of 176 bytes and four places of 2,104 bytes for the notes of follow-up runs, one for each run that
can prepare at once. A slot keeps the step, the hashes of `gh`'s JSON and of
the rules as git gave them (both files together), the base and the stored brief's hash and size. A done or failed slot is reused, oldest first. The
place of a note is taken by `run.follows` and never given to another run: when none is free, the run that came too late is refused with
reason 3, so no brief is ever written without its note. A place is emptied, text included, when the brief is ready or failed. The
scratch (about 190,744 bytes) holds the card reader, the card and the brief while one is composed.

## Not here

The run screen does not ask for briefs yet (#302 will). The brief is
read by `factory-agent` at `/work/brief/brief.md`, mounted read-only from `<--dir>/work/briefs/<run_id>`.
