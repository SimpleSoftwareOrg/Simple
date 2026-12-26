# tools/crew/exam

Gives agents old tasks and judges them by hidden tests. So models and briefs can be compared.

A task is an old commit of a repository. The agent gets a copy without history in which a folder is missing or one line is broken. The tests of that commit are not in the copy. After its work they are put in place and run. Python, standard library, and `git`.

```
python3 -I -B tools/crew/exam/exam.py digest TASKS
python3 -I -B tools/crew/exam/exam.py check REPOSITORY TASKS CONFIG
python3 -I -B tools/crew/exam/exam.py run REPOSITORY TASKS CONFIG ROWS
python3 -I -B tools/crew/exam/exam.py report ROWS
```

`run` calls `check` first, starts no agent when one task is invalid, and adds a row to ROWS after each run. Started again it does only what is missing. REPOSITORY is only read.

**Exit codes:** 0 done, 1 wrong call, 2 a task, CONFIG, the text of an arm or ROWS cannot be read or has a wrong line, or a command does not start, 3 a task is invalid, 4 the repository cannot be read or a file cannot be written, 5 the agent had no turn, 7 another exam works in the same folder.

## A task: `NAME.task` below TASKS

Lines `WORD VALUE`, then a line `words`, then the text for the agent. One blank stands between word and value; more blanks belong to the value. Lines that begin with `#` are left out.

| Word | How often | Value |
|---|---|---|
| `commit` | 1 | all 40 digits; the real answer |
| `take` | 0 to 8 | a file or folder that is taken away |
| `keep` | 0 to 8 | what stays of it, for example the README |
| `break`, `old`, `new` | 0 or 1 | a file, its line, and the line that stands there instead. The old line stands once in the file |
| `hidden` | 1 to 16 | files or folders of the commit that the agent does not get: the tests, and all that names the answer |
| `may` | 1 to 8 | what the agent may change. All else of its copy is thrown away, and so is every link in it, also one of the commit. No link that the agent leaves is followed, also none in the folder around its copy |
| `run` | 1 | the command for the tests, from the root of the copy. For a shell write `sh -c '...'`. A quote that does not end is a wrong line, here and in `agent` |
| `pass` | 1 to 32 | a test that must pass. Its name must stand in the output of `run`; a skipped test does not count |
| `minutes` | 1 | the time for the agent, 1 to 999 |
| `level`, `why` | 1 | `easy`, `middle` or `hard`, and why |

At least one `take` or `break`. A task is **valid** when the tests pass on the real commit and fail on an empty answer. `check` tries both. It refuses a task when another file of the copy has the content of a hidden one, or when the words name the commit. Files `*.task` are never in a copy.

The **digest** is SHA-256 over `exam 1`, and for each task in the order of the names: name, length and text. The folder of a task does not count.

## CONFIG

| Word | How often | Value |
|---|---|---|
| `work` | 1 | a folder for the copies, outside any repository |
| `link` | 0 to 8 | `NAME PATH`: a link in the root of each copy, for example to `gate`. It leads to the real folder: the box must make that read only |
| `environment` | 0 to 16 | a name that agent and tests see besides `PATH`, `HOME` and `LANG` |
| `job` | 1 | `analyst`, `designer`, `critic`, `coder`, `reader`, `investigator`, `clerk`, `lead`, `answerer` |
| `vendor`, `program` | 1 | `anthropic`, `google`, `opencode`; `claude`, `agy`, `opencode` |
| `model`, `effort` | 1 | the name of the vendor; `not-set`, `low`, `medium`, `high`, `higher`, `most` |
| `arm` | 1 to 4 | `NAME` or `NAME FILE`: the text of the file stands in front of the words of each task |
| `rounds` | 1 | 1 to 9, how often each task is done in each arm |
| `agent` | 1 | the command; `{brief}`, `{folder}` and `{use}` become paths |

`check` needs only `work`. The agent command starts in the copy. It writes `tokens=N price=N` into `{use}`, the price in millionths of a US dollar; `-` means not known. It ends with 75 when the account has no turn: then there is no row, and `run` ends with 5.

**The command must close the box.** This program hides the answer in the copy. It cannot stop an agent from reading the network, or the repository elsewhere on the machine. Only the folder that holds the copy may be open for writing, not all of `work`: the answer is judged in another folder there.

**The tests need a box too.** They run the code of the agent. This program starts `run` without a box, so such code can read the repository. No box stops it from printing the name of a test and ending with 0, and then `right` is 1.

## The rows

```
exam-run 1 digest=.. job=.. vendor=.. program=.. model=.. effort=.. arm=.. task=.. round=1 rounds=1 of=30 right=1 end=done seconds=412 tokens=81000 price=350000
exam 1 digest=.. job=.. vendor=.. program=.. model=.. effort=.. arm=.. right=21 asked=30 seconds=.. tokens=.. price=..
compare 1 digest=.. job=.. vendor=.. program=.. model=.. effort=.. first=none second=map pairs=30 both=15 first-only=0 second-only=6 neither=9: better
```

`exam-run` is one task, written by `run`: `of` is the number of tasks, `rounds` how many rounds CONFIG ordered, `end` is `done`, `stopped` (time over) or `failed` (exit code not 0). `right` says what the hidden tests said, also after `stopped`. `exam` is the sum over all tasks and rounds, written by `report`: **the row that the factory takes in as it stands.** An arm that misses runs gives `not finished` and no sum, also when a whole round is missing: the largest `rounds` of the same exam counts. A sum with one unknown part is `-`, never 0.

`compare` looks at the same task in the same round in two arms. Only pairs that differ count: exact sign test, both sides, 5 in 100. The word speaks of the second arm: `better`, `worse`, or `too few` when the difference could be chance. Six against none is the smallest result that is not `too few`. Exams with another digest, job, model or effort are never compared.

## Tests

`python3 -I -B tools/crew/exam/tests/test_exam.py`: an invented repository, two sample tasks and a scripted agent. No model is started.
