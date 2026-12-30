# tools/landfit

Joins a stack of changes on top of `latest` without a working folder, says what each change collides with, checks generated files, optionally writes deterministic commits, and checks whether a landing can be taken back.

```
landfit [--commits] [--take-back LANDING] [--made-table PATH] [--made-dir DIR] [--guard PROGRAM] ORDER_FILE
```

The input `ORDER_FILE` is a `landorder fit 1` record (`lib/fmt/landorder`), at most 262,144 bytes. For readable order files up to 262,144 bytes, standard output is a single `landorder fitted 1` record whose `order` field is the SHA-256 of the exact input bytes.

## What it does

- Reads the order with `landorder_read`.
- Verifies that `latest` and each change commit exist in the repository. A missing commit answers `not-here` (no fault of the change).
- Reads each change's message from its commit when building commits; if the order's `author` is empty, reads the author name and address from the commit as well. An `author` without `<address>` gets the address of the commit. Names and addresses are cut at 200 bytes.
- Joins changes one by one using `gitrun_join` (`git merge-tree --write-tree`) with `merge-base(latest, change)` as the ancestor.
- **R25 (nearest conflicting change):** when joining change `k` onto the stack fails with a real conflict, it joins change `k` onto shorter stacks down to `latest`. A conflict with `latest` answers `conflict-with-latest`; otherwise it names the nearest waiting change ahead with which the collision begins (`conflict-with-change`).
- **Made files:** reads the `madefiles` table from `latest` (never from the change). Default path is `madefiles.tsv` (override with `--made-table PATH`). When a table is absent, no file counts as made. When all conflicting paths are made and the list is not cut at 512 paths, it answers `make-again` with all targets to run (at most 256, each up to 255 bytes; that always fits into the answer). With `--made-dir DIR`, it reads those newly made files safely (no symlinks, no `..`), hashes them into the repository as plain files (mode 100644), builds the resolved tree, and continues.
- **Cut at 512 paths:** counts all conflicting paths in `found`, keeps up to 512 (or fewer if `landorder_write` would exceed 262,144 bytes; a path with a control byte cannot be written and is only counted), notes the cut in `why`, and treats the conflict as real (never `make-again`).
- **Per-step details:**
  - `folders`: up to 32 unique nearest-`BUCK` folders (`.` for root) covering every changed file; deeper siblings collapse to their parent until at most 32 fit. It may say too much, never too little: when the changed folders do not fit into the program's store, or the diff could not be read, it is `.`. A folder whose name holds a control byte is named by the nearest folder above that can be written, at last `.`.
  - `layout`: `yes` if any changed path ends with `.lock` under `lib/`, `systems/`, or `apps/` outside `tests/`; `no` otherwise; `not-known` if the diff could not be read completely.
  - `protected`: for a step that fits and `--guard PROGRAM` (an absolute path), asks `tools/guard` in its own form: both trees are laid out, and
    `PROGRAM BEFORE AFTER --changed FILE` gets the changed paths as git names them, so a new pin of a submodule is seen too, which two folders do not
    show; `ignore` in `.gitmodules` or in the settings does not hide it. The answer needs the exit code and the
    last line `answer` that belongs to it, to its end: 0 `nobody`, 10 `two-readers`, 11 `owner`, 12 `judge-alone`. The line must count exactly the paths that were handed over, and 0 protected ones only for `nobody`.
    Everything else is `not-known`, the strictest: no or another program, another code, a last line that is missing, cut or new, over 64 KiB of
    output (about 1,100 changed files, fewer with long names), more than 60 s, a changed path with a control byte, and a change without a path. The list of protected files
    is the one in the tree before the step; the program is the one that whoever starts `landfit` names, never one out of the change.
- **`--commits` (or `make commits`):** creates one commit per step with `gitrun_commit`, each on top of the last, using the order's `time`, `landing` and `question`. The message goes through `landmark_read_offer` and `landmark_write`, so the author's `Landing-breaks:` lines stay and any other `Landing` line of the author is refused. An order without a landing number or with a question of zeros is refused before anything is made. Running twice on the same order yields the exact same tree and commit IDs.
- **`--take-back N` (or `make taking-back`):** finds all changes of landing `N` in `latest`'s history via `landmark_read` (a landing with a missing place is refused as `landing is not whole`), joins `latest` with the commit before `N` using the end of `N` as ancestor, checks all commits between `N` and `latest` against `BUCK` reverse dependencies in `latest` (`buckread`), and reports `built-on` (`nothing`, `same-folders`, `folders-that-use-them`, or `not-known`) and `built-on-landing`. With `--commits` or `make taking-back`, writes a commit with message `Take back landing N\n`.

## What it refuses

- Missing, unreadable, or oversized (> 262,144 bytes) `ORDER_FILE` (exits 1 with an error on stderr). Invalid `ORDER_FILE` up to 262,144 bytes writes `refused` with its exact SHA-256 and exits 0.
- Unknown CLI options or an empty `--made-dir` (exits 1), conflicting `--take-back` values, or more than 16 changes (writes `refused`).
- Missing `merge-base`, invalid or non-regular `madefiles` table (such as a symlink), missing landing `N`, root landing with no parent, repository path longer than 1,000 bytes, or unsafe path/symlink in `--made-dir`.
- A `latest` whose listing is longer than 8,388,608 bytes, or that holds a path longer than 255 bytes: `cannot list latest tree`.
- Invalid `git` output or a repository folder that does not exist.

A `refused` or `not-here` answer has no steps. Commits that were made before the refusal stay in the repository as loose objects that nothing names.

## What it does NOT do

- Never moves a branch or any ref in the repository. Only git objects are written.
- Never builds targets, starts a generator, or decides landing order or seat placement.
- Does not ship `tools/guard`; pass it via `--guard PROGRAM`.

## Limits

- At most 16 changes (`LANDORDER_CHANGES`), 512 conflict paths reported (`LANDORDER_PATHS`), 256 targets (`LANDORDER_TARGETS`), 32 folders per step (`LANDORDER_FOLDERS`).
- Order file at most 262,144 bytes (`LANDORDER_BYTES`).
- History walk for `--take-back` up to 4,096 commits.
- The listing of `latest` (`git ls-tree -r -z -l`) at most 8,388,608 bytes; a longer one is refused. The names in one diff at most 8,388,608 bytes; above that `layout` and `built-on` are `not-known` and the folder is `.`.
- Up to 4,096 `BUCK` folders with 262,144 bytes of names, and 32,768 different uses from folder to folder. Above that a take-back reports `built-on not-known`; other steps name the nearest folder above that is still known, at last `.`.
- A made file must be smaller than 1,048,576 bytes.
- Static memory only; no heap allocation in C code.

## Its own folder

What has to lie on the disk (both trees for the guard, an index) lies in a new folder `landfit-room-` and four numbers in `$TMPDIR`, else in `/tmp`:
up to twice the size of the tree. It is taken away at the end. A run that was ended by force leaves it, and the next run that needs such a folder
clears those that no running `landfit` holds (`lib/io/ownroom`).

## Exit codes

| Code | Meaning |
|---|---|
| 0 | Wrote a `landorder fitted 1` record to stdout (including conflicts, `make-again`, `not-here`, and `refused`) |
| 1 | Wrong command-line arguments, unreadable or oversized (> 262,144 bytes) order file, or output write failure; standard error says which |

## Tests

- Unit tests: `landfit_parse_test`, `landfit_graph_test`, `landfit_plan_test`, `landfit_edges_test`, `landfit_limits_test` (each limit and one above it), `landfit_commits_test`.
- Fuzz target: `landfit_fuzz`.
- Real git test: `tools/landfit/tests/real_git.sh` (needs `//tools/landfit:landfit` and `//tools/guard:guard`).
