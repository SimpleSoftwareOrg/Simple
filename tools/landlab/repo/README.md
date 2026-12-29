# tools/landlab/repo

Makes a small real repository with planted faults, so that the landing order can be tried on real code and real builds.

    python3 -I -B tools/landlab/repo/makelab.py FOLDER NUMBER

`FOLDER` is empty or not there yet. Afterwards it holds `lab.git`, a repository without working files, and `expected.tsv`. `NUMBER` is 0 to
4,294,967,295 and gives the figures in the code. The same number and the same checkout of Simple give the same commit ids: people and times
are fixed and figures come from the number, nothing from the clock or from chance. The rules of the gate, its toolchain, its test program and the
three small files of the CI that a build needs are copied from this checkout; the recorded cases that only test the gate itself stay out. So a new pin of the gate gives new ids. Exit 0: made. Exit 2:
nothing useful was made, with the usage or one line why.

## The project

The branch `latest` is green: 24 C packages. `lib/base` has 8, `lib/mid` 8 that use two of them each, `lib/top` 6 that use two of `lib/mid`.
`lib/gen/table` holds a table that the program `make` beside it writes; `tools/madefiles.tsv` names it. `tools/allowed.txt` is protected by
`tools/guard/files.tsv`. `lib/lab/turn` counts the runs of a test. No package is of any use.

## The changes

Each is one commit on `latest`, on a branch `change/NAME`. No two different changes touch the same file, so they fit on each other in any order. `expected.tsv`
has a line for each: name, end, what must be named, with tabs between. The ends are `lands`, `goes back: WHY`, `waits` and `good stops`.

| Change | What is planted |
|---|---|
| `good`, `new-folder` | nothing |
| `near-the-old-check` | nothing. A check beside it fails once in 20 runs, also without it. That is nobody's fault |
| `breaks-two` | breaks the tests of two parents and names them in lines `Landing-breaks:` |
| `failing-test`, `stale-table` | a test that fails; the rule of the made table changed, the table did not |
| `seldom-3-of-19`, `seldom-7-of-11`, `seldom-1-of-10` | a test that is red in so many of its runs |
| `pair-left`, `pair-right` | each is green alone, together they are red |
| `outside` | a failing test. It is meant to be pushed to `latest` past the order |
| `memory`, `endless` | a test that takes 3 GiB; a test program that never ends |
| `deleted-test`, `protected-file` | a test goes away; one more line in the protected file. Both wait for an agreement |
| `refused-once` | a reader says no. `refused-once.2` is its second version, which lands |
| `other-content` | `other-content.seen` is what the reader saw. One byte more is offered |
| `false-undoing`, `planted-key` | brings its own line `Landing-takes-back:`; a made-up key in the code |

- **The pair:** the table holds when `pair-left` comes first. When `pair-right` comes first, the two lines change places.
- **Runs that fail by count:** the test writes one byte into `/landlab/NAME` for each run and looks at the length. So each machine, or all
  together, need a folder `/landlab` in which the tests may write, empty at the start. Without it these tests are always green. Red are the runs 7, 13 and 19
  of 19; 2, 4, 5, 7, 8, 10 and 11 of 11; 10 of 10; 20 of 20; then it begins again. Release and sanitizer runs count together.
- **Memory:** `memory` is red only where a build gets less than 3 GiB, by a container or `RLIMIT_AS`. Do not run it without such a limit.
- **The key** opens nothing. Its first letters are cut in our source, so that a scan of Simple finds nothing.

This tool runs no order and starts no container. `tests/test_makelab.py` compiles nothing: it reads the C and the `BUCK` files and works
out which tests are red, and that each target finds its files, headers and deps. A build of `latest` with Buck2 is tried by hand after a new pin of the gate: all of `//lib/...` in release, 28 tests.
