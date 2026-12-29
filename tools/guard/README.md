# tools/guard

Reads a change and says who must agree to it: nobody, two readers, or the owner. The list `files.tsv` names the protected files, and
nothing else in the repository does. The program asks and blocks nobody, reads no git and writes no file. Nothing calls it yet;
`lib/io/landcheck` (#1379) will.

```
git diff --name-only --no-renames OLD NEW > FILE
guard OLD-FOLDER NEW-FOLDER --changed FILE
```

The two folders hold the tree before and after the change. The list of protected files is read from the old one.

| Exit | Who must agree |
|---|---|
| 0 | nobody |
| 10 | two readers |
| 11 | the owner |
| 12 | the change belongs to the judge and must land alone; the lines `needed` say what is missing |
| 2 | it could not judge. **Every caller treats 2, and every other number, as 11** |

It prints one line for each changed file, the worst first: who, path, reason, with tabs between them. The last line is `answer`, who, and how many
of the changed files are protected. With exit 2 one line on standard error says why, and what already stands on standard
output counts for nothing.

- **No answer (2):** a folder, a changed file or the list cannot be read; the list of paths is empty, does not end with a line end, has more than
  16,384 paths or 4 MiB; a path is in neither folder, as with a name that git put into quotes; the output cannot be written.
- **The owner (11):** a file became looser, is gone, or nobody can compare it. A link is never followed: a protected file that is a link, a folder or
  a pipe, or over 1 MiB, is `not known`. So is every file when the old folder has no list or one with a line that cannot be read. **The change
  that brings the first list asks the owner for that reason.**
- **The judge (12)** wins over the owner. When other files change too, the lines still show who they need, and the first `needed` says to split.
  What must be green comes from `lib/ds/judgechange`. This program sees only that the pin changed, no digests and no verdicts, so it always asks
  for both judges.
- **It does not know who wrote the change.** When the answer is "the owner" and the only owner wrote it himself, the caller asks two other
  readers first (#1379, #1490).

## `files.tsv`

Path, tab, how to compare, options; `lib/ds/guardfiles` has the words. At most 256 lines, 188 now. A line more asks two readers, a line less or a
changed one the owner.

| What | How |
|---|---|
| `tools/evscopes.toml` | more in `checked` is stricter; more in `exempt`, `fragments`, `roots` or a list of `[libraries]` is looser; `application` is free; a change of `limits.allow` asks the owner |
| `tools/debt/baseline.tsv`, `tools/debt/newer.tsv`, `tools/debt/unmarked_*.tsv` | a finding more, or a higher number, is looser |
| `tools/checks/known.tsv`, `corners.tsv` | a line less is looser, also a new line `removed` or `trial`; the sentence, and `here` or `gone`, count for nothing |
| `tools/checks/stage.tsv`, `gone.tsv`, `known.py` | every change asks the owner |
| `tools/realgit` | every change asks the owner: it alone says whether the tests with the real git were green |
| `.github/ci/quarantine.txt`, `checks-only.txt`, `tool-tests-not-run.txt` | a test set aside, or a file that starts no test, is looser |
| scripts and workflows of the CI, its image, and the six files of `tools/wave5-check.sh` | every change asks the owner |
| what judges an agent's work: the rules of its reader, the texts of its brief, the file of its project that names its checks (`.github/factory`), the way out and the box it works in, the scan for keys, the rules for a patch, the checks of a path that they use (`clone_rows`), the loop, and this program itself | every change asks the owner |
| lock files of catalogs | a line less is looser |
| `gate` | the judge |
| `.buckconfig` | every change asks the owner: it says for which packages the gate makes an exception (`[rigor]`) |

- **A longer lock file asks the owner too,** although it only grew: its last line, `head`, has a new number and digest each time. `lib/ds/guardfiles`
  has no way yet to pass over that line.
- **A new lock file or script needs a line of its own;** the list knows no patterns, and nothing reminds you. A new script is seen all the same
  when a workflow or another script begins to call it. Lock files without a line:
  `git ls-files '*.lock' | grep -v /tests/ | grep -vxFf <(cut -f1 tools/guard/files.tsv)`; those under `tools/` are examples.
- **Tests that run open** get their list and its line with #1475.
- **Files that a tool reads by itself, and links, have no line:** `tools/wave5-check.sh` refuses them, in any folder.
- **Libraries below a sealed program** (`lib/base`, `lib/fmt`, `lib/io`, `lib/drv/proc`) have no line: too much else changes them. The tests of the sealed
  program hold them.
- **Not seen:** a path that the caller leaves out; the times and tables of the CI (`timings.tsv`, `fuzz-seconds.tsv`); a mode; tests that
  disappear. `lib/ds/testsgone` needs the tests that ran and the explanations, and two folders hold neither.

## Tests

- `guard_real_test`: the real list on copies of the real files (`tests/fixtures`). `guard_answer_test`: the exits, the output and each way to get no
  answer. `guard_folder_test`: links, folders, pipes, large files and files that are gone.
- `guard_fuzz`: any choice of six files and paths gives the same exit as one call of `guardfiles` with all files together, and a broken list of
  paths never gives an answer.
- `tests/real_git.sh`, for `tools/realgit` or by hand from the root with the built program as `$1`: `each_line_of_the_list_exists` in this tree, and the program can judge what it names; the real
  `tools/evscopes.toml` with an entry more; the paths that git prints; an output that cannot be written.
