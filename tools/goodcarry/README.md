# tools/goodcarry

Keeps a delivery branch on `good` through at most one open request, and asks for nothing when the program of the app did not change.

```
python3 -I -B tools/goodcarry/goodcarry REPO GOOD BRANCH APP --host PROGRAM [--whatships PROGRAM]
        [--whatships-seconds N] [--work DIR] [--state DIR]
```

It needs Python 3.10 (standard library only) and git 2.33 or newer. It talks to no network service itself.

## What it does

- Takes a non-blocking exclusive lock at `STATE/goodcarry.lock`. When another run holds the lock, it exits `4` immediately without calling `whatships` or `--host`. With `--work` it takes a second one in that folder, see below.
- Checks **R47** before calling `whatships` or `--host`:
  - If `state.json` records a previous stop, prints `stop reason=previous_stop: ...` and exits `3` immediately.
  - If a request (open or pending) was recorded and `BRANCH` moved away from the request's base commit, checks that the tree of `BRANCH` equals the tree of the `good` commit the request was made from, and that this commit is an ancestor of `BRANCH` and of the current `GOOD`. If not, records `stopped` and exits `3`.
  - Reads **all** commits in `GOOD..BRANCH` with `git rev-list` (never only the newest commit) with `GIT_NO_REPLACE_OBJECTS=1`, `GIT_NO_LAZY_FETCH=1`, and `GIT_GRAFT_FILE=/dev/null`. Such a commit is a clean take only when it has at least two distinct parents and the tree of a parent that is reachable from `GOOD`. Any other one records `never_good_commit` and exits `3`. This is read from git each time, not from a private list, so a merge made by hand counts like one from a request, and nothing is lost with the state directory.
  - The newest of these commits must hold nothing of `GOOD` beyond that parent. Otherwise (for example `git merge -s ours`) the branch has a `good` commit without its files, and no request could bring them: records `good_dropped` and exits `3`.
- If `BRANCH` and `GOOD` point to the same commit, clears any recorded request state in `state.json` (any open request remains open on `--host`) and exits `0` with `unchanged` without calling `whatships` or `--host`.
- If `GOOD` is already an ancestor of `BRANCH` with the same tree (for example right after a valid merge take before `GOOD` advances), exits `0` with `unchanged` without calling `whatships` or `--host`.
- Runs `whatships` with `--root REPO [--work DIR] BRANCH_COMMIT GOOD_COMMIT`. Reads only `ship 1` rows (8 fields: `ship 1 APP PROGRAM SYSTEMS BEFORE AFTER FOLDERS`).
  - Counts as **unchanged** only when `whatships` exits `0`, emits no unknown `ship` row, and emits exactly one `ship 1 APP` row whose `PROGRAM` is `same` with two equal 64-hex-digit digests.
  - Every other case counts as **changed**: non-zero exit, timeout, unrunnable executable (or missing default `whatships.py`), output over 2 MiB, invalid UTF-8, empty output, unknown `ship` row, wrong version, duplicate row for `APP`, missing row for `APP`, `PROGRAM` of `changed`, `new`, or `gone`, or mismatched/`-` digests.
  - Note: if `whatships` says `same` while an earlier request is still open, `goodcarry` does nothing and leaves that request open.
- `whatships.py` builds all apps for two commits, so it gets a limit of its own: `--whatships-seconds`, 4 hours by default. The lock is held all the time.
  - It runs in its own process group with `TMPDIR` set to a new folder. At the limit, and when `goodcarry` itself is ended with SIGHUP (the terminal or the ssh connection closes), SIGINT or SIGTERM, the group gets SIGINT, so that `whatships.py` stops Buck2 and removes its folder. What still runs after 60 s (after `N` seconds when `N` is smaller) is killed. Then the folder is removed. Further signals in that time change nothing. Under `nohup` a SIGHUP ends nothing.
  - Any other end of `goodcarry`, such as SIGKILL or SIGQUIT, leaves `whatships` running, without a limit.
  - A program that left the group, such as the Buck2 daemon, is ended only by `whatships.py` itself; after a kill it can stay.
  - `--work DIR` is handed on to `whatships`: its builds stay there, so that the next run can be shorter. `goodcarry` never deletes that folder.
  - Two runs must not build in one `DIR`: the second would change the files under the first, and a changed program could look unchanged. So `goodcarry` holds a lock at `DIR/goodcarry-work.lock` while `whatships` runs, also for another app, branch or state directory. When it is held, it exits `4` without calling `whatships` or `--host`: run it again later, or give each branch a `DIR` of its own. When `goodcarry` was killed, the lock stays until `whatships.py` has ended. A `whatships.py` started by hand does not look at this lock.
  - A `DIR` that cannot be made or locked counts as changed.
- When changed, reads open requests from `--host list` first (before creating anything, so a stop between asking and noting never makes a second request).
  - `BRANCH` is no longer the commit that `whatships` was asked about: exits `1` and asks for nothing; the next run judges the new commit.
  - More than one open request: records `stopped` and exits `3`.
  - One open request: adopts it. If its `head` matches `GOOD_COMMIT` and its `body` matches the generated text, saves state and prints `current`. Otherwise writes pending state and calls `--host update`.
  - No open request: writes pending state (`base`, `good`, `tree`, `request_id=null`) with `fsync` and atomic replace, calls `--host create`, and then saves the returned request id.
- Reads only `Landing:`, `Landing-change:`, `Landing-takes-back:`, and `Landing-breaks:` lines loosely from the last paragraph of each commit in `BRANCH..GOOD`. Unlike `lib/fmt/landmark`, it does not enforce R15 before the last paragraph, does not require `Landing-change:` or `Landing-question:`, ignores unknown `Landing*` lines inside the last paragraph, skips `Landing-breaks:` path checks, and truncates subjects at 200 bytes and `Landing-breaks:` paths at 240 bytes. Deduplicates commits sharing a landing number. Commits without a valid `Landing:` line are still listed with `(no landing line)`. Control characters and tabs in subjects and paths are replaced with `?`.

## Hosting service protocol (`--host PROGRAM`)

`PROGRAM` is called directly without a shell:

| Call | Arguments | Body / Output |
|---|---|---|
| List | `list --repo REPO --base BRANCH --head GOOD --app APP` | Exit `0`, stdout: strict JSON array of `{"id": "...", "head": "<40-hex>", "body": "..."}` (`body` optional). |
| Create | `create --repo REPO --base BRANCH --head GOOD --good COMMIT --app APP --title TITLE` | Stdin: UTF-8 request body. Exit `0`, stdout: strict JSON object `{"id": "..."}`. |
| Update | `update --repo REPO --id ID --base BRANCH --head GOOD --good COMMIT --app APP --title TITLE` | Stdin: UTF-8 request body. Exit `0`, stdout: strict JSON object `{"id": "..."}` (must match `ID`). |

`--good` is the commit that was compared. The tree of `BRANCH` is checked against it after the take, so the program must offer this commit, even when `GOOD` has moved on.

## State directory

Without `--state`, state lives in `<absolute-git-dir>/goodcarry/<app-slug>-<hash>`. When a stop is recorded, `goodcarry` asks for nothing further until a person inspects the branch and removes `state.json` from the state directory. Clean takes by merge are found again in git. As long as a commit that was never good, or a dropped good, is on the branch, the next run stops again: first the branch must be put right.

## What it refuses

- Wrong arguments, empty/invalid ref names, invalid `APP` (must match `[A-Za-z0-9._-]+`, max 64 bytes, no leading `-`), paths starting with `-` or containing control characters, or non-executable `--host` / `--whatships`.
- Missing git, unreadable/missing `REPO`, or missing `GOOD` / `BRANCH` refs.
- Corrupt, non-UTF-8, oversized, or non-strict JSON `state.json` (including duplicate keys or `NaN`/`Infinity`).
- Host failures, timeouts, invalid JSON, duplicate keys, invalid request IDs, or invalid commit IDs.
- More than 65,536 commits in `GOOD..BRANCH`. Each take by merge adds one for ever; a take by fast-forward adds none. The way on: put `BRANCH` on the `good` commit that has the same files.
- More than 4,096 commits in `BRANCH..GOOD`. The way on: take an older `good` into `BRANCH` by hand.
- Any `state.json` stop not yet cleared by a person.

## What it does NOT do

- Delivering an app, merging or taking requests, closing requests, or moving `good`.
- Talking to a hosting service directly over the network.
- Automatically clearing an R47 stop.
- Rewriting branch history or pushing to `REPO`.

## Limits

- `MAX_CARRIED_COMMITS = 65536` commits in `GOOD..BRANCH`, `MAX_LANDING_COMMITS = 4096` in `BRANCH..GOOD`.
- `MAX_WHATSHIPS_BYTES = 2097152` (2 MiB) stdout from `whatships`.
- `MAX_HOST_BYTES = 1048576` (1 MiB) stdout from `--host`.
- `MAX_STATE_BYTES = 1048576` (1 MiB) for `state.json`.
- `MAX_BODY_BYTES = 65536` (64 KiB) for the request body (excess landings are summarized as `... and N more`).
- `MAX_APP_BYTES = 64`, `MAX_REF_BYTES = 255`, `MAX_ID_BYTES = 64`.
- `MAX_COMMIT_BYTES = 131072` (128 KiB) per raw commit object read for `landmark` lines.
- `COMMAND_TIMEOUT_SECONDS = 60` for each call of git and `--host`.
- `WHATSHIPS_SECONDS = 14400` for `whatships` without `--whatships-seconds` (1 to `MAX_WHATSHIPS_SECONDS = 86400`), then `GRACE_SECONDS = 60` to clean up and `KILL_SECONDS = 10` after the kill.
- git finds `GOOD..BRANCH` by commit dates. When `BRANCH` is dated later than a long line of `GOOD` on top of it, git can name good commits too; that ends in a stop, never in a request.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | Unchanged, request created, request updated, or existing request already current |
| 1 | Operational error (bad input, missing git/ref, corrupt state, host error, `BRANCH` moved meanwhile, or limit exceeded) |
| 2 | Wrong command-line arguments |
| 3 | Stop (**R47** violation, multiple open requests, or uncleared previous stop) |
| 4 | Locked (another `goodcarry` run holds the lock of the state directory or of `--work`; nothing was asked) |
| 129, 130, 143 | Ended by SIGHUP, SIGINT or SIGTERM; `whatships` was ended too |

## Tests

`tools/goodcarry/tests/real_git.sh` runs `tools/goodcarry/tests/test_goodcarry.py` against real git repositories in a temporary directory, with stand-in `whatships` and `--host` scripts, no network, and no leftover directories.
