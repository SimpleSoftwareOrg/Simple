# systems/factory_work/run/run_publish

The module `run.publish` (#307) turns a run's checked patch into a branch and a pull request. It handles
`run.publish.wanted`, checks the patch again with `../patch`, stores the commit message and the request (`../publish`
writes them) and then takes these steps, each a run of its own:

| Step | Row | cwd | What |
|---|---|---|---|
| 9, 10 | none | | the message and the request as blobs, before anything else |
| 15 | `factory-scan-publish` | `mirror` | the message, the request and the patch, exactly as they will be sent, hold no part of the model key; then 0 |
| 0 | `git-remote-ref` | `mirror` | is the branch there? One line: keep its commit. Always go to 1 |
| 1 | `git-clone` | the attempt's | 300 s; with a branch that is there go to 12, else to 2 |
| 2 | `git-switch` | the attempt's | the run's base |
| 3 | `git-apply` | the attempt's | the patch blob |
| 4 | `git-commit` | the attempt's | the message blob |
| 5 | `git-head` | the attempt's | the new commit |
| 11 | `git-diff` | the attempt's | the commit's own diff against the base; it must be the scanned patch |
| 6 | `git-push` | the attempt's | no force, 300 s; then 7 |
| 12 | `git-fetch` | the attempt's | the branch that is there, 300 s |
| 13 | `git-fetched` | the attempt's | what was fetched must be the commit of step 0, with one parent, the run's base |
| 14 | `git-diff` | the attempt's | its diff against the base; it must be the scanned patch; then 7 |
| 7 | `gh-pull-find` | `gh` | the number of the branch's pull request; over 0: done |
| 8 | `gh-pull-make` | `gh` | makes it; its number: done |

The attempt's directory is `publish/<run_id>/<seq of run.publish.wanted>`. The steps' ids are `steps_id(<that seq>, 24 + step)`
and not the run's: `run.keep` refuses an id it still holds, so a second attempt needs new ones. The end is
`run.published {run_id, issue, pull, head}`. `run.publish.found` keeps what a step printed.

The key scan runs in `run.result`, and only a scanned run gets a `run.patch.ready` with verdict 0. So this module takes a
request only when the run's row in `run.ledger` is ready with verdict 0 and holds the same patch hash and, with a report,
the same report hash. It does not matter who asked: bytes that were not scanned end with reason 8 and start nothing.

The texts are made from the patch, the report and the title of the issue, so step 15 looks at them once more before anything
leaves the machine: the scan of the run saw what they are made from, this one sees them. The request is JSON, so `factory-scan`
reads it as it reads a report: decoded. The third file is the stored patch, the same blob that step 3 applies: a run may have been
harvested under an older scanner, and today's decides what leaves. A log of a build without step 15
folds to the same end: a slot goes to the step that `run.wanted` asked for.

What a person reads is the stored patch, and `git apply` may put a hunk elsewhere than its line numbers say. So before the
push the clone prints the diff of its own commit, and that output must be one stored blob with the hash of the scanned
patch: the same bytes. Any difference ends with step 11, reason 10, and nothing leaves the machine. The output stays in the
store, so the two can be compared. Steps keep the numbers they have in old logs, so the comparison is number 11 and stands
between 5 and 6; `run.wanted` moves a slot to the step that was asked for, so a log of a build without the comparison still
folds to its end.

A branch that is already there may come from an earlier attempt, from a build without the comparison, or from somebody else.
So it is fetched and held to the same: its commit stands directly on the base and changes what the patch shows. Only then is
a request looked for or made. The request names the branch, not the commit: who can push to `agent/` can still move it later.
The message and the author of a commit that is there are not compared.

## Failures

`run.publish.failed {run_id, step, reason}`: 1 bad (run id, issue 0, no patch, base), 2 taken, 3 full (two at work), 4
refused, 5 exit, 6 ended, 7 output, 8 content (not the scanned patch or report, not good any more, or not of the given
length), 9 store (a blob is gone or was not stored), 10 different (the commit does not change what the patch shows), 11
pieces (the diff came in more than one piece, because git paused for over 2 s; asking again helps), 12 branch (what was
fetched is not the commit of step 0, or has another parent than the base, or more than one), 13 secret (a text or the patch holds the
model key), 14 unchecked (they could not be checked). Reasons 1 to 3 have step 0 and take no slot. A restart fails a run whose texts were being stored (step 9, reason 6). Nothing is retried here. Asking again
is safe at any point: the name of the branch is the same, so step 0 finds a branch that was pushed and step 7 a pull request
that was made.

## State

`run.publish` (448 bytes): two slots of 216 bytes; an ended slot is reused, oldest first. The scratch holds the report
reader, the patch's counts and the texts.
