# tools/prdoor

Turns a saved JSON list of open pull requests and a git mirror into offers in a bare home repository (`refs/for/latest/pr-NUMBER`).

```
python3 -I -B tools/prdoor/prdoor --list FILE --mirror DIR --home DIR --repo OWNER/REPO [--expected-count N] [--withdraw-cmd PROGRAM]
```

It needs Python 3 (standard library only) and git. It uses no network and keeps no state file: what it must remember stands as names in the home. `--home` is a folder on this machine in which it may write.

## What it does

- Reads the saved JSON list of open pull requests from `--list`.
- Reads what was already offered from `refs/change/pr-N` and `refs/change/pr-N/V` in `--home` via `git for-each-ref`. A restart therefore needs no state file.
- Checks **R46** from `head_repository` alone: if it is missing, null, empty, not a string, or not equal to `--repo` (exact match), the pull request is listed as `foreign` for a person and is never offered. The branch name is never used for this check.
- Leaves draft pull requests (`draft: true`) unoffered with decision `draft`.
- Leaves already offered heads unpushed with decision `known`: the commit id is stored under `refs/change/pr-N` or `refs/change/pr-N/V`, in a version newer than the last one that was taken back.
- For each ready same-repository pull request with a new head commit present in `--mirror`, pushes `<head>:refs/for/latest/pr-<number>` directly with git (no shell, no `--force`, no `+`).
- Takes back closed pull requests (a name under `refs/change/` in `--home`, absent from the open list) **only** when `--expected-count` is given, equals the number of entries in the list, every entry is an object with a valid `number`, and no `number` appears twice.
- Never sends a delete push (deletes are refused by `lib/fmt/pushoffer`). It calls the program of `--withdraw-cmd` without a shell, see below. Without `--withdraw-cmd` it prints `withdraw_pending` and exits 1, on each run until a program was given and took them back.
- Offers a pull request again that was taken back and is open again, also with the same head.
- Gives each git command and each call of the program 50 s, then ends it with all that it started: TERM, and KILL 2 s later. A push that was ended while its objects came in can leave a folder `objects/tmp_objdir-incoming-*` in the home; `git prune` removes it when it is old enough. The pull request is `refused` or `withdraw_failed`, and the run goes on with the next one.
- Writes each line out at once. On TERM it ends the running command and stops with 143; the lines so far stay. When it is stopped between a push and its line, the next run says `known`. After KILL the lines stay too, but the push that was under way goes on by itself.

## The program that takes back

```
PROGRAM pr-NUMBER.VERSION COMMIT no
```

For example `pr-57.2`, the commit of `refs/change/pr-57/2`, `no`. It gets the newest version that the home has. For a plain name `refs/change/pr-57` the version is `0`: `pr-57.0`.

- **Exit 0 means: this version waits no more.** It is then remembered as `refs/change/withdrawn/pr-NUMBER/VERSION` in the home (hidden from a fetch like all of `refs/change/`), and no later run calls the program or prints a line for it. The mark stays when the pull request is offered again as a newer version. Only the mark of a plain name (version `0`) is removed then, because the new offer stands under the same name.
- **Any other end is tried again on each run.** So is a mark that could not be written, or a run that was stopped before the mark: the program must bear a second call for the same version.
- **A pull request that landed is closed too, and gets one `no`.** A landing makes new commits, so prdoor cannot see from the home that it landed. The program must answer 0 when the version has landed or left already.
- `pr-57` is the number of the pull request. The landing order counts its changes on its own (`57.2` in `lib/fmt/landorder`), so a program between the two must find the change that belongs to it.

## Input JSON

The file at `--list` must be strict UTF-8 JSON (no `NaN`, `Infinity`, or duplicate object keys), at most 16 MiB, containing an array of at most 10,000 objects.

| Field | Rule |
|---|---|
| `number` | Required integer (not boolean), `1` to `4294967295`. |
| `head` | Required string, exact 40 lowercase hex digits (SHA-1). |
| `head_repository` | Checked alone for R46. Missing, null, empty, non-string, or unequal to `--repo` becomes `foreign`. |
| `draft` | Required boolean (`true` or `false`). |
| `branch` | Required string, 1 to 255 UTF-8 bytes, no lone surrogates, no control characters (C0, DEL, C1) or line/paragraph separators (`U+2028`, `U+2029`), no whitespace, no leading `-`, valid git ref characters (no `..`, `@{`, `//`, leading/trailing `/`, trailing `.lock`, or `~ ^ : ? * [ \`). |
| `labels` | Optional list of up to 64 strings. Each label: 1 to 128 UTF-8 bytes, no lone surrogates, no control characters (C0, DEL, C1) or line/paragraph separators (`U+2028`, `U+2029`), no whitespace, no leading `-`. |
| `title` | Optional string, at most 1,024 UTF-8 bytes, no lone surrogates, no control characters (C0, DEL, C1) or line/paragraph separators (`U+2028`, `U+2029`) (spaces are allowed; titles are never put into a shell or git command). |

Other fields on a pull request object are ignored.

## Decision lines

stdout has one tab-separated line per decision (`KIND\tPR\tHEAD\tREASON`), with control characters (C0, DEL, C1), line/paragraph separators (`U+2028`, `U+2029`), lone surrogates, and tabs replaced by `?` so outside text never splits a line or breaks UTF-8 output.

| Kind | Meaning |
|---|---|
| `offered` | Pushed `<head>:refs/for/latest/pr-<N>` and git returned 0. |
| `known` | This head commit is already recorded under `refs/change/pr-<N>` or `refs/change/pr-<N>/<V>` in `--home`, and not taken back. |
| `draft` | `draft` is `true`; not offered. |
| `foreign` | `head_repository` is missing, empty, or does not equal `--repo`; not offered (R46). |
| `refused` | Entry invalid, duplicate `number`, commit missing in `--mirror`, push rejected by git/hook with the push reason, or git failed or took too long for this one. |
| `withdrawn` | Closed pull request taken back by `--withdraw-cmd` (exit 0) and remembered. Said once for each closed version. |
| `withdraw_pending` | Closed pull request found on a complete list, but no `--withdraw-cmd` was given; not taken back. |
| `withdraw_failed` | `--withdraw-cmd` exited non-zero, timed out, or could not run, or its yes could not be remembered. |
| `list_incomplete` | `--expected-count` missing or unequal to list length, or list has malformed/duplicate entries; nothing taken back. |

## Limits

- `MAX_LIST_BYTES = 16777216` (16 MiB)
- `MAX_PULL_REQUESTS = 10000`
- `MAX_PR_NUMBER = 4294967295`
- `MAX_BRANCH_BYTES = 255`
- `MAX_LABEL_COUNT = 64`
- `MAX_LABEL_BYTES = 128`
- `MAX_TITLE_BYTES = 1024`
- `MAX_REPO_BYTES = 255`
- `MAX_REASON_BYTES = 240`
- `GIT_TIMEOUT_SECONDS = 50` (each git command, each call of `--withdraw-cmd`)
- `STOP_GRACE_SECONDS = 2` (between TERM and KILL for a command that is ended)

## What it refuses

- Missing git, unreadable/missing `--mirror` or `--home`, or a failed `git for-each-ref` on `--home` (never treated as empty).
- Missing, unreadable, oversized, non-UTF-8, non-array, or non-strict JSON `--list` (including duplicate keys or `NaN`/`Infinity`).
- Invalid `--repo` (must be `OWNER/REPO` with `[A-Za-z0-9._-]`, neither part `.`, `..`, or starting with `-`), paths starting with `-` or containing control characters, invalid `--expected-count`, or non-executable `--withdraw-cmd`.
- Branch names or labels with control characters, whitespace, or a leading `-`.
- Titles with control characters.
- Commits absent from `--mirror` or not of type `commit`.
- Duplicate `number` entries in the same list (all occurrences are refused, and nothing is taken back).
- Delete pushes.

## What it does NOT do

- Fetch pull request lists from a hosting service.
- Post comments, review, close, or merge pull requests.
- Create or configure `--home` (`tools/repohome`) or run the `proc-receive` hook itself.
- Run git commands through a shell.
- Offer SHA-256 commit ids.
- Work with a hook that keeps offers under other names than `refs/change/pr-N` or `refs/change/pr-N/V`: every run would then offer every head again, and nothing would be taken back.
- Offer an older head of an open pull request again: when its branch goes back to a commit that was offered before and not taken back, it says `known`, and the newest version stays the offered one.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | Complete list processed, every entry is `offered`, `known`, `draft`, or `foreign`, and every closed pull request is taken back, now or before. |
| 1 | At least one `refused`, `withdraw_pending`, `withdraw_failed`, or `list_incomplete`, an old mark of a plain name that could not be removed after an offer (its line says so), or an input/git error. |
| 2 | Wrong command-line arguments. |
| 143 | Stopped by TERM. |

## Tests

`tools/prdoor/tests/real_git.sh` runs `tools/prdoor/tests/test_prdoor.py` against the real git and a local `proc-receive` hook, with no network and no leftover temporary directories.
