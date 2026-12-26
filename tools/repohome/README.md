# tools/repohome

Creates a bare git repository with fixed safe settings, checks those settings without changing anything, and runs upkeep without deleting young objects.

```
python3 -I -B tools/repohome/repohome make DIR --hook PROGRAM
python3 -I -B tools/repohome/repohome check DIR [--hook PROGRAM]
python3 -I -B tools/repohome/repohome tidy DIR
```

It needs Python 3 and git 2.45 or newer (for `reftable`). Any missing git or version older than 2.45 is refused with a clear message and exit code 1.

## Commands

| Command | Does |
|---|---|
| `make DIR --hook PROGRAM` | Creates a bare repository at `DIR` with `sha1`, `reftable`, an initial empty commit on `refs/heads/latest` and `refs/heads/good`, `HEAD` at `refs/heads/latest`, safe git settings, the R24 `hooks/pre-receive` hook, and `hooks/proc-receive` linked to `PROGRAM`. |
| `check DIR [--hook PROGRAM]` | Checks the settings listed below, rejects `include.*`, `includeif.*`, `receive.fsck.*`, `transfer.fsck.*`, `transfer.hiderefs`, `receive.hiderefs`, and `extensions.worktreeconfig` entries in `DIR/config`, and checks branches and hooks without changing `DIR`. Prints each difference on its own line and exits 1 if any differ, or 0 if all match. With `--hook`, also checks that `hooks/proc-receive` resolves to `PROGRAM`. |
| `tidy DIR` | Runs `git gc --prune=14.days.ago` on `DIR`. Safe for a timer. Keeps every object reachable from any ref (including `refs/change/`) and every unreachable object younger than 14 days. Removes unreachable objects older than 14 days. |

## Settings written by `make`

- Bare repository (`core.bare = true`), format version 1 (`core.repositoryformatversion = 1`).
- Object format `sha1` (`extensions.objectformat` unset or `sha1`). We keep `sha1` because the hosting service does not take `sha256` yet.
- Reference storage `reftable` (`extensions.refstorage = reftable`), which needs git 2.45 or newer.
- Incoming object checks: `transfer.fsckobjects = true` and `receive.fsckobjects = true`.
- Config overrides refused by `check`: any `include.*`, `includeif.*`, `receive.fsck.*`, `transfer.fsck.*`, `transfer.hiderefs`, `receive.hiderefs`, or `extensions.worktreeconfig` entry in `DIR/config`.
- Push size limit: `receive.maxinputsize = 104857600` (100 MiB).
- No cleanup during a push or automatically: `receive.autogc = false` and `gc.auto = 0`.
- Upkeep expiry: `gc.pruneexpire = 14.days.ago`.
- Direct-push protections: `receive.denydeletes = true`, `receive.denynonfastforwards = true`, and `core.hookspath` unset.
- Offer routing: `receive.procreceiverefs = refs/for/`.
- Hidden offer refs on fetch: `uploadpack.hiderefs = refs/change/`, and no `transfer.hiderefs`. Git reads both into one list and the last match wins, so a later `transfer.hiderefs = !refs/change/` would show the offers again.
- Initial refs: `HEAD` points to `refs/heads/latest`; both `refs/heads/latest` and `refs/heads/good` exist.
- Hooks: `hooks/pre-receive` enforces R24; `hooks/proc-receive` is a symlink to the resolved `PROGRAM`.

## R24: no direct pushes

No push may change `refs/heads/latest`, `refs/heads/good`, `refs/change/`, or any other ref outside `refs/for/` directly. `hooks/pre-receive` refuses every ref update whose name does not start with `refs/for/` followed by at least one character.

Offers are pushed under `refs/for/` (for example `refs/for/latest/<name>`), which `receive.procreceiverefs = refs/for/` routes to `hooks/proc-receive`. A mixed push that includes both an offer and a direct ref is refused completely before `hooks/proc-receive` runs.

Broken objects and pushes over 100 MiB are rejected by git before any hook runs and leave no objects or incoming directories behind.

## Cloning and fetching with ordinary git

A clone needs only the single repository address:

```
git clone ADDRESS work
```

An ordinary `git fetch` from that address receives `latest` and `good` and does not see refs under `refs/change/` because `uploadpack.hiderefs = refs/change/` hides them from upload-pack.

## What it refuses

- git missing or older than 2.45 (all three commands).
- `make` when `DIR` is an existing file or non-empty directory.
- `make` when `--hook` is missing, not a regular file, or not executable.
- `check` and `tidy` when `DIR` does not exist or is not a directory.
- Direct pushes outside `refs/for/?*` (R24), broken objects, and pushes over 100 MiB.

## What it does NOT do

- A web server, sign-in, SSH setup, or network addresses.
- Replication or a second copy.
- The `proc-receive` hook program itself.

## Limits

- `receive.maxinputsize` is fixed at 104857600 bytes (100 MiB) and checks the size of the incoming pack.
- `tidy` keeps unreachable objects for 14 days (`14.days.ago`).
- `make` accepts `DIR` if it does not exist or is an empty directory.
- On a failed `make`, `DIR` is removed only if `make` itself created it.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | Done, or `check` found no differences |
| 1 | `check` found differences, or a command failed or was refused |
| 2 | Wrong command-line arguments |

## Tests

`tools/repohome/tests/real_git.sh` runs `tools/repohome/tests/test_repohome.py` against the real git with no network and leaves no temporary directories behind.
