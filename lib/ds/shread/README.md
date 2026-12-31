# lib/ds/shread

The words with which one looks around in source (`ls`, `cat`, `find` and others), answered from a tree in memory. Pure: no process, no
disk, no memory of its own. The files come through a `treerows_port`.

| Part | Content |
|---|---|
| `shread_knows` | is this word one of ours |
| `shread_call` | the words of the command, the input, the path under which the tree stands (`place`, without `/` at its end), the port |
| `shread_begin` | reads the words into a `shread_run`, 2,864 bytes of the caller |
| `shread_turn` | works on until about `budget` bytes are done, and writes into two texts of the caller: output and errors |
| `exit_code` | in the run, after `SHREAD_DONE` |

| Answer | What the caller does |
|---|---|
| `SHREAD_DONE` | nothing more |
| `SHREAD_MORE` | the budget is used up: call again |
| `SHREAD_FULL` | the output or the errors have no room left: empty it and call again, or stop. Nothing is lost, nothing is written behind the limit |
| `SHREAD_NOT_OURS` | throw away what was written and give the whole line to another shell |

`SHREAD_NOT_OURS` can come late, for example at the second file. Words, input and tree stay as they are until the last turn.

## What is read

| Word | Options |
|---|---|
| `ls` | `-l -a -1 -R -d` |
| `cat` | `-n` |
| `head`, `tail` | `-n N`, `-c N`, `-N` as the first word (`tail`: with at most one file); `head -n -N`, `-c -N`; `tail -n +N`, `-c +N` |
| `wc` | `-l -w -c` |
| `nl` | `-ba`, `-bt` |
| `find` | `-name -iname -path -type` (one of `f d l`) `-maxdepth -print -not ! -o` |
| `stat` | `-c` with `%s`, `%n`, `%%` |
| `printf` | `%s %d %%`, `\n \t \r \\ \"` |
| `test`, `[` | `-e -f -d -s -r -x -L -h -n -z`, `= == !=`, `-eq -ne -lt -le -gt -ge`, `!` |
| `pwd`, `basename`, `dirname`, `echo`, `true`, `false` | none |

Output, errors and exit code are those of GNU coreutils 9.7 and findutils 4.10 in the C locale. Fixed by us:

- `ls -l`: owner and group `agent`, time `Jan  1  1970`, modes 755 and 644. A folder has 4,096 bytes and 4 blocks, also in `stat`; above
  the top stands a folder that holds only the tree.
- `find` gives names in byte order; the real one takes the order of the disk.

Not ours, besides every option and form that is not in the table:

- a path that leaves the tree, also through a link; more than 32 links in one path; more than 8 unfinished paths at once. The word and
  the target of a link count as unfinished while something stands behind the name just read. With `n1` -> `n2/.`, `n2` -> `n3/.` and
  so on, `ls n1/.` is ours up to 7 links and `ls n1` up to 8;
- the inside of another repository. So `find .` and `ls -R` are not ours when one is in their way; `ls` shows it as a folder;
- a message about a name that the real program would put in quotes, such as one with a space; a content that the port does not have;
- `[[:alpha:]]`, `\` inside `[...]`, and ranges other than digits, small or large letters; patterns over 255 bytes;
- in `find`, a `-path` that ends with `/`, for which the real one prints a warning;
- in `find`, a test behind `-print` when there is an `-o` too: the real one may ask the parts in another order, and prints less;
- the same option with a value twice, `-` twice, a page mark (`\:`) in `nl`, `tail -n +N` and `-c +N` with a folder, more than 4,096 words.

## Budget

A byte read, a byte written and 64 for each name or step count alike. A turn never writes more than its budget. It can go past it by one step:
one pass over the words of the line, or, in `ls -l`, counting the folders in one folder.

Measured with 15,140 files of this repository, one core, `-O2`, 1 MiB for a turn: `find` over 13,000 files 6 ms, `wc` over 3,000 files
49 ms, `cat -n` of 21 MB 31 ms; the longest turn took 3.8 ms.

| Test | Covers |
|---|---|
| `tests/shread_golden_test.c` | over 300 command lines against the real programs, whole and in pieces of a few bytes |
| `tests/shread_refusal_test.c` | what is not ours |
| `tests/shread_change_test.c` | changed, new and deleted files of a workspace, for each word that reads |
| `tests/shread_turn_test.c` | budget, a full output, a long text |
| `tests/shread_fuzz.c` | any words: never over the limit, and small pieces give the same answer as one large one |

`shread_golden.c` and `shread_golden_tree.c` are now kept by hand (`tests/shread_golden.py`: removed on 31 December 2026, last in 63113b7d2).
