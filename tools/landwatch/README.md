# tools/landwatch

Are our own answers about a tree right, before our landing order lands anything? It lays our answer beside that of the queue in use, for the same
trees. It is no trial of which of the two ways is better.

    landwatch OURS THEIRS REASONS

It opens no connection, starts no build and lands nothing.

**Files.** No head line. The fields stand between tabs, each line ends with a line feed, an empty file is good.

| File | Fields of a line |
|---|---|
| `OURS`, `THEIRS` | tree; `green`, `red` or `none`; seconds; first red check, `-` when not red |
| `REASONS` | tree; `unsteady`, `their machine`, `our machine`, `check is not asked here` or `our fault`; a sentence |

A tree is `git:` and 40 small hex digits. A check has up to 255 bytes, a sentence up to 400, both without control characters. The seconds go up to
4294967295. The first two files hold up to 8192 different trees together, and each file has less than 4194304 bytes. A tree with two lines in one
file is refused, also when both lines are equal. So is any other broken line, with the number of the line.

An explanation without a difference is no fault. It is counted as idle. When its tree is in neither of the first two files, nobody looks whether
the same tree stands in `REASONS` twice: both lines are idle.

| Exit code | Meaning |
|---|---|
| 0 | `reached` |
| 1 | wrong number of arguments |
| 2 | a file cannot be read or is too large, or a line is refused; nothing on standard output |
| 3 | `not reached` |
| 6 | the output cannot be written |

**The report** of a small example, with tabs between the fields:

    answers	there green	there red
    here green	1	2
    here red	1	1
    compared	5
    only here	1
    only there	1
    without an answer	1
    idle explanations	1
    seconds	middle	longest
    here	540	700
    there	1800	2400
    unexplained	git:0000000000000000000000000000000000000002	green here, red there	unit tests one
    our fault	git:0000000000000000000000000000000000000005	green here, red there	The check for names was not asked.
    not reached

- A tree is compared when both sides say `green` or `red`. `none` or a missing line is no answer: such a tree is counted by itself and helps nobody
  to 100. Two reds are equal, whatever was red first.
- An unexplained difference shows the first red check of the side that is red. A green here and a red there by `our fault` shows the sentence.
- The times are those of the compared trees only, the same trees for both sides. The middle one is the lower of two.
- `reached` needs at least 100 compared trees, no difference without an explanation, and no green here with a red there that was `our fault`. A red
  here and a green there costs time, but lands no fault. It needs an explanation, and any of the five words will do.

**`OURS` comes first.** Exchanged files turn the dangerous difference into the harmless one, and the program cannot see that. After a repair of our
own the count begins anew, with new files.

**What 100 without a miss means.** When 100 trees were compared and none was a wrong green, the true share of wrong greens is below 3 in 100, with 95
percent certainty. It does not mean "never". It holds for trees like those that were compared: planted faults must be among them.

**The second file** is made out of runs that were saved as JSON before:

    python3 -I -B tools/landwatch/collect.py RUNS WORKFLOW > THEIRS

- `RUNS` is one page of runs or a list of pages. Only runs of the merge queue (`merge_group`) with the name `WORKFLOW` count.
- Success is green; failure and "timed out" are red; everything else, such as cancelled, is no answer. The first real answer of a tree counts, by
  the time its run started.
- A repeated run shows only its last attempt. The list must hold the earlier ones too, else the program ends with 2 and writes nothing.
- The seconds go from the start of the run to its last change. The first red check is the failed job that ended first, when the run has a list
  `jobs`, else the name of the workflow.
- Real lists name people and branches: they stay outside of this repository.

**Tests.** `tests/landwatch_read_test.c`: every kind of broken line, with its number. `tests/landwatch_sum_test.c`: what counts as compared, explained
and reached, and the times. `tests/landwatch_report_test.c`: every line of the report. `tests/landwatch_fuzz.c`: any three files, against a second
count. `tests/test_collect.py`: `collect.py` on invented runs. CI does not run this last one; the command is
`python3 -I -B tools/landwatch/tests/test_collect.py`.
