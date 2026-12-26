# tools/realgit

Finds and runs every test that needs a real git, and needs no list of them.

The image in which builds run has no git, and that stays so. So such a test is a file with the name `tests/real_git.sh`, in the folder of
what it tests, and the job `checks` runs all of them outside of the image: `bash tools/realgit/run.sh`, from any folder of a repository.

## A test

- `bash` runs it from the root of the repository. 0 is green. All else is red, and so is the word `skipped` in its output: a test
  that cannot run is no pass. Keep that word out of what a green test prints.
- 120 s for one, 600 s for all together. What has no time left is red and is not run. The time of the build does not count.
- At its end, green or not, everything that it started is ended, also what has a session of its own.
- It gets `PATH`, `LC_ALL=C`, an empty `HOME`, an empty `TMPDIR` that is removed afterwards, and settings of git that are empty. Name an
  author in each commit: `git -c user.name=... -c user.email=...@example.invalid`. No token of the CI and no `GIT_DIR` gets through.
- No file that it writes may be over 256 MiB.
- Programs of ours: `# needs: //tools/x:x //lib/y:y` in the first lines, the ones that begin with `#`. All programs of all tests are built in one call,
  for release, in the image; the test gets their paths as `$1`, `$2`, in the order of the line. At most 16. A program that cannot be built makes only its own tests red.
- git must know the file (`git add`). `example/tests/real_git.sh` shows the form.

A pull request that changes only such a file runs the whole CI, because no build target owns the file.

## The step

It prints one line with the time for each test, the last 100 lines of a red one, and the version of git. It is red (1) when one test is red, when a
build failed, when no test was found, and when git is missing or older than 2.45.

- `run.sh` finds and judges. `limit.py` runs one command and ends all that it started. `build.sh` builds in the image; only a hosted runner can do that.
- For the tests of the step itself: `REALGIT_ONE_SECONDS`, `REALGIT_ALL_SECONDS` and `REALGIT_BUILD` (a script in place of `build.sh`).
- `tests/real_git.sh` runs `tests/test_realgit.py`, so the step tests itself in each CI. By hand: `python3 -B tools/realgit/tests/test_realgit.py`.
