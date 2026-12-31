# tools/realgit

Finds and runs every test that needs a real git, and needs no list of them.

The image in which builds run has no git, and that stays so. So such a test is a file with the name `tests/real_git.sh`, in the folder of
what it tests, and the job `checks-git` runs them outside of the image: `bash tools/realgit/run.sh`, from any folder of a repository.

## A test

- `bash` runs it from the root of a small repository with a copy of what the test reads and nothing else (`only.sh`): the folder above its
  `tests/`, or, when it reads more or less than that, what its first lines name: `# reads: PATH...` (files, folders or patterns as git takes
  them) and `# reads-list: FILE` (a table; the first word of each line is a path). What you forgot to name is missing, so the test is red at once.
- 0 is green. All else is red, and so is the word `skipped` in its output: a test
  that cannot run is no pass. Keep that word out of what a green test prints.
- 240 s for one, 600 s for all together, and four run side by side: nothing in it may need the machine for itself. What has no time left is red and is not run. The time of the build does not count.
- At its end, green or not, everything that it started is ended, also what has a session of its own.
- It gets `PATH`, `LC_ALL=C`, an empty `HOME`, an empty `TMPDIR` that is removed afterwards, and settings of git that are empty. Name an
  author in each commit: `git -c user.name=... -c user.email=...@example.invalid`. No token of the CI and no `GIT_DIR` gets through.
- No file that it writes may be over 256 MiB.
- Programs of ours: `# needs: //tools/x:x //lib/y:y` in the first lines, the ones that begin with `#`. All programs of all tests are built in one call,
  for release, in the image; the test gets their paths as `$1`, `$2`, in the order of the line. At most 16. A program that cannot be built makes only its own tests red.
- git must know the file (`git add`). `example/tests/real_git.sh` shows the form.

## Which tests run

`run.sh` runs all. `run.sh BASE`, as in a pull request and a merge group, leaves out a test when git says that nothing it reads differs between BASE
and HEAD and Buck2 says that none of its programs does (`changed.sh` compares the hash of each target, with all it depends on, in both trees). It
prints `not run` for each. A change of this folder, `ci.yml`, the image, the toolchain or the root configuration runs all, and so does a
question that git cannot answer; one that Buck2 cannot answer runs every test with a program. The nightly, a push that was not tested and a run by hand run all.

## The step

It prints one line with the time for each test, the last 100 lines of a red one, and the version of git. It is red (1) when one test is red, when a
build failed, when no test was found, and when git is missing or older than 2.45.

- `run.sh` finds and judges. `only.sh` makes the small repository. `limit.c` (built as `//tools/realgit:limit` via `build.sh`) runs one command and ends all that it started. `build.sh` builds in the
  image; only a hosted runner can do that.
- If `limit` itself is ended by a signal (such as `SIGTERM` or `SIGINT`), it exits without killing descendants, matching the prior program.
- For the tests of the step itself: `REALGIT_ONE_SECONDS`, `REALGIT_ALL_SECONDS`, `REALGIT_JOBS`, `REALGIT_CLOCK_FILE`, and `REALGIT_BUILD`, `REALGIT_CHANGED` and `REALGIT_LIMIT` (scripts/programs in place of
  `build.sh`, `changed.sh` and `//tools/realgit:limit`).
- `tests/real_git.sh` runs `tests/test_realgit.sh`, so the step tests itself in each CI. By hand: `bash tools/realgit/tests/test_realgit.sh /path/to/limit`.
