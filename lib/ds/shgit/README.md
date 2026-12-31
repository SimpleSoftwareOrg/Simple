# lib/ds/shgit

`git status`, `git diff`, and `git restore` over a workspace and its version without running git, plus one-line answers for commands that are no longer needed or cannot run here. Pure: no I/O, no allocation, no writable static data. It stores nothing.

## Answers

| Return | Meaning |
|---|---|
| `SHGIT_DONE` | Finished; inspect `exit_code` and `shgit_change_count` |
| `SHGIT_MORE` | Turn budget spent; call `shgit_turn` again |
| `SHGIT_FULL` | Output or error buffer full; empty it and call again |
| `SHGIT_NOT_OURS` | Caller runs the real program in a box with history; discard earlier output |

## One-line commands

| Words | Stream | Exit | Answer |
|---|---|---|---|
| `git add`, `commit`, `push` | stdout | 0 | `NAME: not needed: what you write is kept and checked by itself. To land it: ws done MESSAGE` |
| `git stash` | stdout | 0 | `git stash: nothing was put away: your changes are still in the files. To take one back: git restore PATH` |
| `git fetch`, `pull`, `rebase` | stdout | 0 | `NAME: not needed: your files stay at one version until you ask. To go to the latest: ws move` |
| `git worktree`, `git checkout -b` | stdout | 0 | `NAME: not needed: this workspace is yours alone. Nothing was made or changed` |
| `gh pr` | stdout | 0 | `gh pr: there are no pull requests here. To land your changes: ws done MESSAGE` |
| `gh run` | stdout | 0 | `gh run: there are no runs to look at here. What the checks say: ws results` |
| `buck2` (`*/buck2`), `make` | stderr | 126 | `NAME: not needed: every edit is built and tested by itself. What came out: ws results` |
| `docker`, `ssh`, `curl` | stderr | 126 | `NAME: other machines and the network are not reached from here. Say in your answer what you need from there` |

## Supported forms

- `git [--no-pager | -P | -C . | -C PLACE]* status [-s | --short | --porcelain] [PATH...]`
- `git ... diff [--stat | --name-only | --name-status] [--cached | --staged | --no-color] [HEAD | latest] [--] [PATH...]`
- `git ... restore [--] PATH...`, `git ... checkout [HEAD] -- PATH...`

## Not the same as git

- No `index` line, no rename detection, no colour.
- Long `git status` starts with the caller's `title` line; short forms (`-s`, `--short`, `--porcelain`) omit it.
- Non-ASCII bytes in paths are printed plain; control bytes, `"`, and `\` are quoted.
- `git stash` puts nothing away; new files stay when restoring a folder.
- Whole `git diff` shows files above 16 MiB or 65,536 lines as binary and names them on stderr; `--stat` shows them as binary without stderr.
- The box has a copy of the history: `git log`, `show`, `blame`, and `grep` return `SHGIT_NOT_OURS` and go there.

## Limits

- At most 4,096 differing files (otherwise exit 1 with an error on stderr).
- Caller-supplied `shgit_memory` is about 6.1 MB (keep it static).
- `textdiff_begin` runs in one step (76 ms for 16 MiB per its README).

## Tests

- `shgit_diff_test`: 45 golden git commands, small turns, patch apply check, errors, limits, repositories.
- `shgit_status_test`: short and long status, clean workspace.
- `shgit_words_test`: all 16 one-line answers, `knows`, history fallback.
- `shgit_restore_test`: single file, folder, mode, typechange, bad path, obstacle, rejected forms.
- `shgit_fuzz`: arbitrary git word lists and random file trees checked against apply and restore.
- The golden tables are now kept by hand (`tests/shgit_golden.py`: removed on 31 December 2026, last in 63113b7d2).
