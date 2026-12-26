# tools/landcopy

Pushes named branches and release tags to configured remote places without force, reads each ref back, scans commits before any push to a public copy, and retries unreachable places with exponential backoff.

```
tools/landcopy/landcopy push --config FILE [--state DIR] [--scan PROGRAM] [--now EPOCH] ORDER_FILE
tools/landcopy/landcopy queue --config FILE --state DIR [--now EPOCH] ORDER_FILE
tools/landcopy/landcopy drain --config FILE --state DIR [--now EPOCH] [--scan PROGRAM]
tools/landcopy/landcopy status --config FILE --state DIR
tools/landcopy/landcopy counts --config FILE --state DIR --name REF --commit OID
tools/landcopy/landcopy backoff ATTEMPT
```

It needs Python 3.11+ (for `tomllib`) and `git`. Standard library only.

## Commands

| Command | Does |
|---|---|
| `push` | Reads one `landorder copy 1` order from `ORDER_FILE`, validates it against `FILE`, pushes without force, reads the ref back, and writes one `landorder copied 1` record to stdout. |
| `queue` | Validates `ORDER_FILE` and stores its newest commit id as pending for `(place, name)` in `DIR/state.json`. An order whose commit is already in the history of the pending one replaces nothing and prints `kept`. It asks no place, so it can also run while a copy hangs. Never stores the key path in `DIR/state.json`. |
| `drain` | Tries each pending entry whose place is not stopped and whose `next_retry_at <= now`: all second machines first, then the public copies. Prints the answer for each entry at once. A place where another `landcopy` works is left out and printed as `busy`. When the label of the place got a new address meanwhile, the rest is not sent to the old one: it prints `new-address`, and the orders stay for the next `drain`. Keeps pending entries across failures and stops, updates backoff on `not-reached`, and clears an entry only when the place was read and holds its commit. |
| `status` | Reads `DIR/state.json` without changing anything or calling `git`, and prints one tab-separated line per configured place. `last=` is what was read last at each name that was copied before. |
| `counts` | Prints `counted` (exit 0) only when at least one configured `second-machine` allows `REF` and every such one was last read with `OID`: at the name itself, or on a branch in the history of the commit there (asked from the repository of that order, so a commit that is missing there holds nothing). Prints `not-counted` (exit 1) otherwise. It does not ask the place again. A `public-copy` never counts. |
| `backoff` | Prints the wait in seconds for retry `ATTEMPT` without reading any clock: `10`, `20`, `40`, `80`, `160`, `320`, `600`, capped at `600`. |

## Order and reply format

`push` and `queue` read `landorder copy 1` (`lib/fmt/landorder`), at most 262,144 bytes, with exact LF endings and fields in this order:

`repository` (1..1024), `place` (1..1024), `name` (1..255), `old` (40 lowercase hex), `new` (40 lowercase hex), `key` (0..1024), `end`.

`push` writes one `landorder copied 1` record to stdout with `order` (SHA-256 of the exact input bytes), `result` (`done`, `was-done`, `moved-there`, `refused-there`, `not-reached`, or `refused`), `commit` (40 lowercase hex: what was read at the place, or 40 zeros when unknown), and `why` (at most 400 bytes, no control characters, a fixed text of `landcopy`, never words of git or of the place).

## Settings (TOML)

Each place lives under `[places.<label>]` with:

- `kind`: `"second-machine"` or `"public-copy"`. Always taken from settings, never from the order.
- `address`: exact string matching `order.place` (1..1024 bytes, no control chars, not starting with `-`). Duplicate addresses are refused. A relative address is taken from the repository of the order.
- `names`: non-empty list of allowed ref names or tag prefixes (no duplicates).
- `key` (optional): absolute path to a key file used by `drain`, and by `push` when `order.key` is empty (1..1024 bytes, no control chars, no `"` or `\`). Never written to `DIR/state.json`, `DIR/notices.log`, stdout, or stderr.

## Rules

- **R33 (allowlist per place):**
  - `second-machine` may list `refs/heads/latest`, `refs/heads/good`, and release marks (`refs/tags/<name>` or `refs/tags/<prefix>*`).
  - `public-copy` may list only `refs/heads/good` and release marks (`refs/tags/<name>` or `refs/tags/<prefix>*`). `refs/heads/latest` in a `public-copy` list is an error at start (exit 1).
  - Offers (`refs/for/`), reviews (`refs/change/`), stacks (`refs/stack/`, `refs/stacks/`), and branch wildcards such as `refs/heads/*` are refused at start in every place.
  - At execution time, any order name outside the place allowlist, or matching offers/reviews/stacks, or `refs/heads/latest` for a `public-copy`, is refused without touching the remote.
- **No force:** pushes run `git push --no-follow-tags --porcelain -- <place> <new>:<name>` with no `--force`, no `--force-with-lease`, and never a `+` prefix in a refspec.
- **What stands there decides:** `landcopy` reads the refs of the place with `git ls-remote -- <place>` before the push and again after it, also after a push that failed. Only a push that ran into the time limit is `not-reached` at once.
  - `<name>` equals `new`: `done` after our push, otherwise `was-done`, and nothing is pushed.
  - A branch that already has `new` in its history (a late or repeated order): `was-done` with the commit that stands there and the text `the place is further on`. Nothing is pushed or stopped, and `drain` drops the entry.
  - Something else than before the push: `moved-there` with that commit.
  - The same as before the push: `refused-there` when the place or git said no to this ref, or the login was refused. Without such a word the push broke off, and that is `not-reached`.
- **Words of an error** are used only for a refused login, and only when a whole line has the known form. An address or a hook that contains such words changes nothing. Every other failed reading is `not-reached`.
- **R34 (foreign commits on a public copy):** when `<name>` on a `public-copy` holds a commit that is missing in the repository, or that is neither in the history of `new` nor has `new` in its own, nothing is pushed or overwritten, whatever `order.old` says. The place is marked stopped in `DIR/state.json` and a line is appended to `DIR/notices.log`. This holds before the push and after it. Later pushes and drains for that stopped place are refused without contacting the remote until cleared by a person.
- **Release marks never move:** a tag that stands at an older or newer commit of the same line stays there, and the place is not stopped.
- **Second look for secrets:** before any push to a `public-copy`, `landcopy` runs `landscan` (default `tools/landscan/landscan`, override `--scan PROGRAM`) on `REPO BASE NEW`, where `BASE` is the current remote commit (or, when the remote ref is absent, a commit present in the remote refs that is an ancestor of `new` and not equal to `new`, or the first parent of `new` when `new` is already present in the remote refs). `order.old` is never trusted unless it is actually present on the remote. If no base commit exists, or `landscan` exits with any code other than `0`, cannot start, or times out (65 s), nothing is pushed and a line is appended to `DIR/notices.log`.
- **Backoff and pending newest id:** on `not-reached`, `attempts` increments and `next_retry_at = now + backoff(attempts)` (10 s doubled each time, capped at 600 s). Queueing a newer order for the same `(place, name)` keeps only the newest id; what is between comes along with git history and counts with it.
- **What counts follows each reading:** every time the refs of a place were read, the commits recorded for it are replaced by what stands there now, and a name that is gone there is forgotten. A reading that failed changes nothing in it.
- **A public copy holds nothing up:** `landcopy.lock` is held only while `DIR/state.json` is changed, never while a place is asked or a scan runs. Each place has a lock of its own. So while a public copy hangs, `queue` stores orders and a second `drain` serves the second machines; start one after each landing and do not wait for the first. The orders that came meanwhile stay for the next `drain`.
- **State belongs to an address:** when the address of a label changes, what was done there, its stop and its waiting time are forgotten; pending orders stay and go to the new address. A copy to the old address that ends only afterwards records nothing and removes no order.
- **Key privacy:** `landcopy` looks at the path and the kind of the key file and never reads what is in it; only `ssh` does. It passes the path to `ssh` through a private `0700` temp directory containing a `0600` ssh config and wrapper referenced via `GIT_CONFIG_GLOBAL`. The key path is not in any output, state file, notice line, or child command-line argument.

## Notices and state

- `DIR/state.json` is written atomically via temp file, `fsync`, and `os.replace`.
- `DIR/landcopy.lock` is an exclusive flock for changes of `DIR/state.json`. `push` with `--state`, `queue` and `drain` wait up to 5 s for it, then end with exit code 3.
- `DIR/place-LABEL.lock` is an exclusive flock for the talk with one place. `push` does not wait for it (exit code 3), `drain` prints `busy` and goes on.
- After exit code 3 the caller asks again: `queue` stored nothing, `push` wrote no record. When the 5 s ran out only after a push, the next look at the place says `was-done`.
- `DIR/notices.log` is append-only (`O_APPEND`) with tab-separated lines:
  `lc1\tEPOCH\tPLACE_LABEL\tREASON\tREF_NAME\tNEW_OID\tDETAIL`.

## What it refuses

- Missing, unreadable, or oversized (> 262,144 bytes) `ORDER_FILE` (exit 1). Invalid `ORDER_FILE` up to 262,144 bytes writes `refused` with its SHA-256 in `push` (exit 0), or exits 1 in `queue`.
- Missing, invalid, or R33-violating `CONFIG`, unknown `kind`, duplicate addresses, or invalid place labels.
- Unknown place address in an order, or all-zero `new` commit id (in both `push` and `queue`), or `new` missing as a commit in `repository` (checked during `push` and `drain`, not `queue`).
- Key path that is relative, missing, unreadable, not a regular file (a pipe, a folder), or contains `"`, `\`, or control characters (path syntax checked in settings at start; key file checks run during `push` and `drain`, not `queue`, which ignores and never stores `order.key`).
- Invalid, negative, or out-of-range timestamps (`--now`), or non-positive/oversized `ATTEMPT` in `backoff`.
- Any push to a stopped place, any non-fast-forward push, and any `public-copy` push without a clean (exit 0) secret scan.

## What it does NOT do

- Copying reviews, offers, stacks, or tasks.
- Creating releases or reading commits back into the source repository.
- Clearing a stopped place by itself; only a new address under its label starts anew.
- Delivering event-module messages (`lib/mod/landing/copy` is separate).
- Managing SSH host keys. Without a key, `ssh` reads its usual config. With a key it reads only the generated file, neither the config of the user nor that of the system: so `StrictHostKeyChecking` is the default of `ssh`, and a host that is not in the usual `known_hosts` files is refused.
- Running a background daemon.

## Limits

- `MAX_ORDER_BYTES = 262144`
- `MAX_CONFIG_BYTES = 65536`
- `MAX_PLACES = 32`
- `MAX_NAMES_PER_PLACE = 64`
- `MAX_NAME_BYTES = 255`
- `MAX_PLACE_BYTES = 1024`
- `MAX_KEY_BYTES = 1024`
- `MAX_WHY_BYTES = 400`
- `MAX_EPOCH = 4102444800` (2100-01-01 UTC)
- `MAX_ATTEMPT = 1000000`
- `BACKOFF_START_SECONDS = 10`
- `BACKOFF_MAX_SECONDS = 600`
- `GIT_TIMEOUT_SECONDS = 50`
- `SCAN_TIMEOUT_SECONDS = 65`
- `STATE_LOCK_SECONDS = 5`

## Exit codes

| Code | Meaning |
|---|---|
| 0 | `push` wrote a `landorder copied 1` record; `queue` stored the order or kept a newer one; `drain` finished with every due pending entry reporting `done` or `was-done`; `status` printed state; `counts` confirmed all matching second machines; `backoff` printed seconds |
| 1 | `push` failed before reading a valid-sized order or config error; `queue` refused or failed; `drain` had any stopped, waiting, busy, new-address, `moved-there`, `refused-there`, `refused`, or `not-reached` result; `counts` was not confirmed; command or config error |
| 2 | Wrong command-line arguments |
| 3 | Another `landcopy` process held `DIR/landcopy.lock` for more than 5 s, or (`push` only) works at the same place |

## Tests

`tools/landcopy/tests/real_git.sh` runs `tools/landcopy/tests/test_landcopy.py` against the real git with no network and no leftover directories. The look for secrets is the real `tools/landscan` with a stand-in for gitleaks, unless `LANDSCAN_GITLEAKS` names the pinned one; without `tools/landscan` the tests fail.
