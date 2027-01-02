# CI on GitHub-hosted runners

`.github/workflows/ci.yml` runs on every pull request to `main` (and to `wave5` until it is merged), on every merge group of `main`'s
merge queue, on every push to `main` and by hand. `main` takes changes only through the merge queue (ruleset `main`: pull request,
`ci green`, merge queue, no force push, no deletion, nobody bypasses): the queue merges a pull request into the newest `main` on a
temporary branch, runs `ci.yml` there (`merge_group`), and moves `main` to exactly that tested commit when `ci green` passes. Turn on
auto-merge on a pull request (`gh pr merge --auto --merge`) and it joins the queue once its own `ci green` passes.
It uses no secret and no farm: plain Buck2, the pinned client of `gate/tools/buck2.version` (downloaded and checked against its
sha256), runs every action on the runner itself, inside Simple's pinned worker image (`.github/ci/worker-image`, checked layer by layer
against `image.id` before docker loads it).

**The plan is handed on compressed.** GitHub fails a job whose outputs exceed 1,048,576 bytes, and seems to count two for a character. On 30 December 2026
the test lists of a selection of 1,099 packages had 434,000 characters, the smoke lists 47,000 more, and `plan` failed after all its steps were green. `.github/ci/pack.sh`
hands each test job its list as one compressed word (55,000 characters for all of them); the job prints the list it unpacks.

**A failed merge group ends at once.** In a merge group the first failed leg of `test` or `fuzz` cancels the other legs of its matrix (`fail-fast`), and when a job
that `ci green` needs has ended red, its job `stop-<name>` cancels the rest of the run. Jobs that run end within 20 seconds, jobs that wait for a place or a
machine at once; then `ci green` runs all the same, names the red job apart from those that were cancelled, and is red, so the entry leaves the queue and those
behind it start over. Without it 52547672525 stood in the queue 18 minutes after `checks-debt` was red, and 52551529664 12 minutes after a test. The stop
jobs are jobs of their own (one for each needed job, since a job waits for all that it needs): the failed job has ended by then, so its log and reports are there and it
reads `failure`, and the token that may cancel (`actions: write`) is in no job that runs the code under test. They take `ci green`'s place, and are skipped in
every other run. If GitHub refuses the cancel, the jobs run to their end as before. The price: such a group shows fewer failures, and the run itself
ends as `cancelled`, not `failure`; the red job and `ci green` read `failure`. Such a run joins no times and counts nowhere as tested, as `ci green` is red. Pull
requests, `main`, the nightly and manual runs let every job finish.

**Full runs of main.** Every 3 hours, when `main` has moved, a run of everything on `main`'s head: the net under a selection that misses something. It is
`ci.yml` with the input `full`: what the nightly runs, with seed 1 for the fuzz smokes. `.github/workflows/main-full.yml` asks whether one is due
(`.github/ci/full-run.sh`), at each push to `main` and once an hour, since GitHub starts schedules hours late or not at all. One is due when `main` differs from the
commit of the last full run that ended green or red, 3 hours after the last one was started, and never while one is going; the nightly counts as one.
A run that is not due costs one job of seconds. **All this waits for the repository variable `CI_FULL_ON_MAIN=on`**; the nightly does not. By hand, without the
variable: `gh workflow run main-full.yml` asks the same question, `gh workflow run ci.yml -f full=true` runs at once. A full run takes 16 of the 22 places of pull
requests and none of the queue's, deploys nothing, attests nothing, and one goes at a time. It also refreshes the times: `timings`, and the artifact
`fuzz-seconds`, which goes over the lines of `fuzz-seconds.tsv` (`.github/ci/fuzz-seconds.sh`).

**No build cache.** Every job passes `--config-file .github/ci/local.buckconfig` (the prelude's local platform) and builds what it needs
from nothing, including the toolchain archives (checked against the sha256 in `gate/toolchains/BUCK`). A download that fails is
tried again, a build that fails is not: `.github/ci/downloads.sh` starts Buck2 anew, and a git download that is silent for 30 s ends (ci.yml, `env`). No job reads or writes the Actions
cache (owner decision 2026-12-15).

**No reports in a run that selects.** Every module of the gate's macros has targets that only write down what the compiler saw (`<name>_facts`, `<name>_facts_san`,
`<name>_structure`: a preprocessed and a parsed copy of each source). No test reads them, and they were more than half of what a wide test job built. With the
switch on, the test jobs of merge groups and pull requests leave them out (`TEST_REPORTS=off`, `.github/ci/test.sh`). A changed package is scanned
by the ratchet in `checks-debt` all the same, and the full runs of `main` build every report.

**What a run tests.** `main`, the nightly and manual runs build and test the whole tree. So does the merge queue, unless "The switch" (below) is on.
A pull request builds and tests only the packages its changes reach (`.github/ci/select.sh`): Buck2 hashes every target with its
attributes, its source files' contents and everything it depends on, for the release, san and fuzz platforms, on the base and on the
merge of the pull request; a target whose hash differs, or that is new, selects its package (a fuzz smoke, itself). A changed header of a
library therefore selects all its dependents. Everything runs when the change touches the gate pin, the root configuration, a macro
or a CI file (but those below), when a changed file belongs to no changed target, or when Buck2 cannot read either graph.
Documentation that no target reads, the files of `.github/ci/checks-only.txt` (a line is a file or a pattern) and the two tables of measured
seconds (`fuzz-seconds.tsv`, `timings.tsv`) select nothing: only the `checks` jobs run. Three things hold that such a file cannot change a result.
`.github/ci/checks-only-test.sh` in `checks` asks for every file behind every line, on every run, that no target owns it and no source file
and no other job names it. For a pattern it asks more: one that ends in a whole name (`**/callbacks.toml`) is refused when a source file says that name, which a
reader that puts the path together must do; any other when one names a folder of its files. `select.sh` itself runs everything when a BUCK or source file names a changed one. And every `test` and `fuzz` job
takes these files out of its checkout before it builds (`.github/ci/checks-only-away.sh`), so a test that reads one, undeclared and
unnoticed, fails. The tables only divide the work over the jobs: `fuzz-test.sh`, `timings-test.sh` and `width-test.sh` hold that each target or package stays
in exactly one job, whatever stands in them (and by the seconds a fuzz smoke may make fewer ordinary tries, never under 5000: "Fewer tries", below). A file that a target reads does not go onto the list: declare it as an input of that target.
A changed block or page of the club (`apps/club/face/blocks`, `standard`) without its line in the lock is red in `checks` (`tools/screenblocks.sh check`).
`plan` prints the scope, the reason and the packages, also in the
job summary. `.github/ci/select-test.sh` holds the selection of a changed header to Buck2's reverse dependencies.

**The switch.** The repository variable `CI_QUEUE_SELECTS` decides what the merge queue and a ready pull request test. Only the value `on` turns the new way on;
any other value, or no variable, is the way described above. It is on since 29 December 2026. `.github/ci/way.sh` reads it in `plan` of every run. With `on`:

- A merge group tests what differs from the entry before it, its first parent, chosen by the same `select.sh`. It still builds clubd twice and attests it.
  This is enough because the queue groups with `ALLGREEN`: an entry merges only when its own group and the groups of all entries before it are green, and when
  an entry leaves or jumps the queue, GitHub builds every group behind it anew on its new first parent. So `main` moves by steps that were each tested.
  `way.sh` reads the queue's rule in every run and compares the first parent with the event's base and the branch's name; anything unexpected tests everything.
- A ready pull request checks nothing itself: `plan` and `ci green` alone, in well under a minute, and it may enter the queue, which runs the `checks` jobs and the tests
  on the merged tree and is the one gate. So a green `ci green` on a ready pull request says only that the queue may take it. A draft runs the `checks` jobs and the tests that its
  changes reach. For a ready one, set the label `tests:run` and re-run the whole run (`gh run rerun <id>`) or push; a re-run without the label runs the `checks` jobs only.
  Open a change that is tested on your machine as ready, not as a draft: the queue tests it anyway. Of the 55 changes merged last on 30 December 2026, at 20:45, the 17 opened ready took 41 minutes
  to the merge in the median, the 38 opened as drafts 97, and 21 of those needed one run only. A draft is for what cannot be tested on your machine.
  A draft that is made ready needs no new run. The line "This run ..." in the log and the summary of `ci green` says which of these it was.
- The four `checks` jobs are left out by one condition on the event (their `if` in ci.yml), and `way.sh` gets its value: no draft, no label `tests:run`, not a re-run, a branch of
  this repository, to `main`. `needs.sh` forgives their skip on such a pull request (`way=queue`) and nowhere else, never in a merge group. A pull request from a fork
  keeps its `checks` jobs, so that whoever queues it has seen them. When a file of `.github` changed, `plan` still looks first at the runners it asks for (`labels.sh`, the runner budget),
  because the queue starts jobs that a pull request never starts. The labels `oneway:ok` and `access:ok` are read in the merge group (`approved.sh` finds the
  pull request by the queue's branch): set them before queueing; without them the group is red and the entry leaves the queue.
- What a selection misses, a full run of main finds, at the latest about 3 hours later. So keep `CI_FULL_ON_MAIN=on` while the switch is on.
- A push asks more before it believes the queue: `tested.sh` and `promote.sh` want every entry that came with it green, down to where `main` stood before
  (`.github/ci/chain.sh`, which asks `.github/ci/group.sh` for each). If that cannot be shown, the push tests everything and deploys only after that.

Switch back: `gh variable set CI_QUEUE_SELECTS --body off`, or delete the variable. It holds for every run that starts then; runs already going end the way they
began. Change the grouping of the queue only with the switch off and the queue empty: a group reads the rule once, when it starts.
To give only ready pull requests their `checks` jobs back: `gh variable set CI_READY --body quick`; `--body selected` also tests there what they reach. Without the
variable they leave all of it to the queue. No commit is needed for either, and `CI_READY` says nothing while the switch is off.

**The tests of the tools.** `.github/ci/tool-tests.sh` in `checks-tools` also runs every `tests/test_*.sh` below the folders that
its line `folders` names, when something below them changed or a file that a test names in its line `# reads:`. A test that cannot run there
stands with the reason in `.github/ci/tool-tests-not-run.txt` and is printed as "not run"; a file in which no test ran is red.

**The tables of the checks.** `tools/checks/known.sh check --before` in `checks` compares `tools/checks` with the tree and `corners.tsv` with the
base's: a new folder two levels deep needs a line with the next number in the same change, and no number changes its path or loses its line.
Beside it, `tools/nopython/check.sh --base` treats `tools/nopython/left.tsv` (beside the script, with no Simple-specific paths) as a ceiling: no new or grown Python files (including `.py`, `.pyi`, `.pyw`, `.pyx`, `.py2`, `.py3`, `.pyz`, `.pyzw`, `.pxd`, `.pxi`, `.ipynb`, `.whl`, `requirements*.txt`, `requirements*.in`, `constraints*.txt`, `pyproject.toml`, `setup.cfg`, `Pipfile*`, `uv.lock`, `poetry.lock`, `pdm.lock`, `tox.ini`, `pytest.ini`, `mypy.ini`, `.python-version`, symlinks by name, and `python`/`pypy`/`uv` shebangs; a renamed or moved file counts as new) or `python`/`pypy`/`uv`/`pip`/`uvx`/`pytest` call sites. A tracked name with a tab, newline, double quote, backslash, or colon is a finding of its own. Lower counts pass without editing the list; gone entries must be removed; `--write` lowers counts and drops gone entries, or writes the first list when none exists locally or at `--base`. An empty or unknown `--base` exits 2; a valid `--base` with no list yet checks against the local list as the first list and says so in one line. Known limits: files containing NUL bytes or marked `binary` in `.gitattributes` are skipped by `git grep -I`; and in the merge queue two passing changes can combine to fail if both remove the last calls without editing the list or one lowers a file ceiling while the other replaces a line. Its test `tools/nopython/check-test.sh` runs under `.github/ci/when.sh` whenever `tools/nopython` changes.

`gate/tools/testtime.sh --base` holds the scripts below `tests/` to the rule that no test reads a real clock or waits for a fixed time (`gate/docs/testtime.md`);
the gate itself judges the C tests. `tools/testtime/allowed.tsv` names the tests whose subject is a real wait, with the number of places; it may only get shorter. A listed test
that moves or gets another name counts as new, so its waits have to go first.

`gate/tools/links.sh` holds the build files to the sources: a target names what it includes and calls, and nothing else (`gate/docs/links.md`).
`gate/tools/buildfiles.sh` lets a build file call only the macros of the gate (`gate/docs/buildfiles.md`); `tools/facts_rules/build_files.tsv` names the exceptions.

**Tests with the real git.** The image has no git, so `tools/realgit/run.sh` in `checks-git` builds the programs that such tests name,
in the image, and runs the `tests/real_git.sh` of the repository outside of it, four side by side. `tools/realgit/README.md` says how one is written.

**The checks are four jobs** side by side, so that none takes over four minutes: `checks` (what needs no build and no compiler: the security
checks, the tests of the CI's own scripts, the borders and places), `checks-debt` (the gate-debt ratchet and the locks of the event catalogs, with their compiler), `checks-git` (the real git)
and `checks-tools` (the tests of the checkers). The test of the selection, which rarely runs, is halved between the first two. One job took 12 to 14 minutes. Each more costs about 12 seconds to begin, and
one of its own for `checks-tools`, which mostly has nothing to do, keeps the others under four minutes in the one change of seven that touches a
checker. `.github/ci/checks-steps.tsv` says where each check stands and when it runs, and `checks-steps-test.sh` holds ci.yml to it. None waits for `plan`: each asks
`tested.sh` itself whether the queue ran it already. Every job runs in every run but that of a ready pull request that leaves them to the queue ("The switch"),
and `ci green` needs each, so in any other run a job that is left out or cancelled is red. What else is left out is a check inside a job, and the log says so.

**A slow check runs when something it reads differs.** `.github/ci/when.sh NAME PATH... -- COMMAND` (the launcher's test, the selection's test,
the ratchet) and `tools/realgit/run.sh BASE` (each test by itself, its programs by Buck2's hashes) leave a check out only in a pull
request or a merge group, and only when git, and for programs Buck2, says that nothing it reads differs from the base. When they cannot tell, it runs. A push
that was not tested, the nightly and a run by hand leave nothing out. What a check reads is not believed: it runs in a small repository that holds
only the files it names (`tools/realgit/only.sh`), so a file that is missing from its list makes it red when it runs. The two started with `--here`
need the whole checkout. `.github/ci/when-test.sh` tests each condition of ci.yml. The machine is no input: what a new version of GitHub's image (its git,
its Python) breaks shows in the nightly. Checks under five seconds, all that guard (labels, budget, shape, reads), and those that
read the whole tree (`tools/wave5-check.sh`, `width-test.sh`) have no condition.

**Runners.** At most 90 Linux jobs at once (`.github/runner-budget.json`): each job takes one value of a concurrency group, and a job
waiting for its group holds no runner. The test and fuzz jobs share 63 places (`rb-legs-0` to `-62`). With the switch on, the merge queue and pushes to `main`
have 41 of them (0 to 40); a selecting group takes at most 20 and one of everything 28. When too few of its own are free,
a group also takes free ones of the 22 others, as long as 8 of these stay free: on 31 December 2026 a group of 24 jobs beside another one of 24 waited 4 to 6 minutes with three of them, which made it 19.6 instead of 14 minutes, while the 22 were not its to take. Every other run uses the 22 others and has at most 17 jobs, a full one 16. A pull request whose own places are held also takes free ones of the queue, as long as 20 of these
stay free. On 30 December 2026, 04:15 to 11:30 UTC, 22 places were always full and 47 jobs of drafts waited, while the queue used 17 of its 41 in the mean. The jobs of that time
replayed: the longest wait of a draft goes from 24.5 to 5.8 minutes in the median and from 27.8 to 10.7 in the mean, that of a run of the queue from 1.4 to 2.7 in the mean. With the switch off it is 27 and 36. A run asks GitHub
which places are held (`.github/ci/places.sh`, in `plan` for the tests and in `fuzz-plan` for the smokes) and takes free ones first, then those with the fewest jobs.
Of the smokes the job with the most targets gets the best place: when all passed before, it only builds, and takes the longest (6.5 minutes, the smallest 1.7; in the group of #2377 the three largest waited 7 minutes while the small ones ran). It looks from its run number
times a step of about 0.62 of the places on (25 of 41, 13 of 22); without an answer it takes the places that follow, which spreads the starts of neighbouring runs. Until 30 December 2026 that was
the only rule: of 62 merge groups 20 waited 2 to 22 minutes while 24 of the 41 places were busy; replayed with free places first, the median goes from 14.8 to 11.3 minutes. All
these numbers stand in one line for each event in `.github/ci/width.sh`; `needs-check.sh` holds that no run has more jobs than places. Until 29 December 2026 there were 60 jobs and
43 places; that day two large groups wanted 42 of the 25 places that the queue then had, while the organization had about 60 machines free. Why the queue has places of its own was calculated on 26 December 2026 from 19 full runs of one evening (13.2 minutes for a job)
with invented arrivals of the same number, 400 times: a run of the queue took 41 minutes with all 43 places shared, 28 with 18 of its own
and 49 with 14 (then its own jobs wait for each other); a pull request took 42, 47 and 40. The other jobs have
places of their own, 18 for the merge queue and `main` (three for each of the four `checks` jobs but `checks-tools`, and for `release` and `release-twin`, by the last digit of the run id, so that
three small groups need not check one after the other: with one place each, one of ten waited over 10 minutes for `checks`) and 7 for pull requests (five that their
`checks` jobs share: by the last digit of the run id the four jobs of a run take four neighbouring ones; the nightly's `release` and
`release-twin` use two of them). Calculated with the 556 runs of 25 to 28 December, all checks of a pull request have ended 3.4 minutes after they could start (nine of ten:
4.0), before 12.7 (24.2); in the queue 3.4 (3.9), before 12.7 (28.8). A push to
`main` that the queue tested starts no test or fuzz job: production waits only for `promote` and `deploy`, which has two places
(`production-0` and `production-1`, by turns; only pushes to `main` can hold them, `production-0` also a redeploy by hand). In
each pool `fuzz-plan` takes `plan`'s group, `reproducible` and `fuzz-passed` take `release-twin`'s, and `supersede`, the stop jobs, `timings` and `promote` take `ci green`'s: all are seconds long. `facts`, some minutes
long, takes the group of a `checks` job.

**A job that hangs.** On 31 December 2026 a test job of a draft hung without a log until its limit ended it (55 minutes with the clean-up), the only one of 2,968 test and fuzz jobs of 14 hours. In the queue everything
behind it would have waited. With the switch on, where these jobs take 5 to 20 minutes, the limit of a test or fuzz job in a merge group is therefore 30 minutes; elsewhere it is 45.

**Shards by time.** A selection is cut by the time a job shall take, `SECONDS/MOST` in `width.sh`: 240 seconds, and at most 14 test and 7 fuzz
jobs on a pull request. `plan.sh` takes the fewest shards with which each job is estimated to end in that time; when `MOST` do not do, it adds
the least time with which they do. The estimate of a test job is 100 s + build / 4.6 + test runs / 2.4, in the seconds of action time that
`timings` has for the job's packages. Fitted to 179 hosted jobs of 55 selections (25 to 28 December 2026): half of them ended within 16 to 19 %,
nine of ten within 31 to 39 % of it (R² 0.68 for san, 0.76 for release). In a run of everything a san job takes about 90 s longer
than that beside a release job (110 jobs of the queue, 30 December 2026: 136 s too short against 42 s), so there `plan.sh` gives san that much less room. Most of the rest is the machine, which differs by 30 % either way for the same shard.
A package that alone takes longer than a job shall is cut by its tests: a test goes with all targets named after it, everything else with the
first part. Without that `apps/club/app` alone, in 34 of 40 selections over 100 tests, takes a san job 12 to 21 minutes. Each part repeats the shared building
(the library and its facts), 6 to 15 % of the building of the largest packages (run 52855443150, 31 December 2026), `shared` in `plan.sh`; the rest, the programs of the tests
and what is judged of them, is divided like their runs. No part is cut below twice its shared building. Until then `plan.sh` took all of the building as repeated: the parts of `apps/club/app`
ended after 8 to 11 minutes, their estimate kept san at 7 jobs of 12 to 19, and the machines left over went to release (9 jobs of 5 to 8). Calculated for ten merge groups with
the corrected share and at most 13 instead of 16 jobs, the longest test job takes 9.5 minutes instead of 11.5. Putting packages with shared builds together brought 4 % in a calculation that knew the
whole graph, so `plan.sh` does not try. A fuzz job is estimated by `fuzz-cut.sh`: 100 s + a quarter of its runs + three quarters of the slowest.
One fuzz smoke cannot be cut: `posting_view_fuzz` (358 s) lets its job take 7 to 8 minutes where it makes all its tries. A run of everything keeps fixed shards, but in the
queue its fuzz jobs ("Shared tries") and since 30 December 2026 its test jobs are cut by time too, at most 8 and 20: 12 of each until the fuzz smokes needed half the time
(10,700 s instead of 21,800), then 8 and 16 with 12.2 to 13.5 minutes for the longest test job. With 20 it takes 10.4 to 10.8 minutes, calculated with three tables of 30 and 31 December; 24 would save half a minute more. The smokes that passed before do not run again and leave their places early. With 3 and 7 fixed shards `apps/club/app` was
whole in one job, which took 22 minutes in the median of nine groups where the others took 12 to 20. The first such run had 185 minutes of test jobs as before (184), its longest 20 minutes instead of 31.
Of the 7,400 seconds of its twelve test phases the tests explain 4,300: each test program is audited for what it loads (`dl_check`, `needed_check`), which for a test of
`apps/club/app` takes 6 seconds, and that ran beside the tests, then two at a time. `test.sh` now builds the audits first, with all processors.

**Fewer tries.** A changed header deep in the tree reaches nearly every fuzz smoke: on 29 December 2026 two such merge groups had fuzz jobs of 9 to 28 minutes
long after their tests were done. So with the switch on, a selection whose fuzz jobs would take longer than they shall (240 seconds) gives its slow smokes,
first of all those far from the change, fewer tries, by `.github/ci/fuzz-tries.sh`. Near is a smoke in a package that owns a changed file, or whose own program names a target of such a package
in its `deps` (`select.sh`). A near one makes as many tries as fit into 140 seconds, with which it ends in time when it is alone in its job: this shortens 49 of the 809 smokes, which hold 60 % of the seconds of all (`outstore_fuzz` alone takes 14 minutes). What a smoke reaches only through its library is far: counted by the
packages' direct dependencies, 545 of 686 smokes would stand near a change of `lib/base/core`, by the programs' own it is 45. The far ones get as many tries as
fit into a number of seconds that is the same for all, the most with which the jobs end in time, but at least 8 seconds, so that two thirds of the smokes
make all their tries whatever changed, and at least 5000 ordinary tries (slow programs never make fewer than 5000 ordinary and 2000 long tries). Where these two limits hold, the jobs take longer than 240 seconds. Both come from the 36
failures of merge groups and pull requests from 15 to 29 December: of the four faults of far smokes that still can be repeated, the first showed at try
3,784 and the others at 5,701 to 12,410, all in programs of under 8 seconds. The faults of near smokes all showed in programs of at most 51 seconds, which are not shortened. What the fewer tries miss, the next full run of `main` finds, with 15,000 ordinary and 2,000 long tries (at most 3 hours later, issue `main:red`). Runs of everything, the nightly, and
every run with the switch off never make fewer in all. `fuzz.sh` calls the script of its action with that number (`TARGET=1@5000`), as it does for the seeds after the first; the
action does not run, so the table of seconds learns nothing from it. The gate passes no run that adds nothing to the corpus; where fewer ordinary tries add nothing,
`fuzz.sh` runs the ordinary smoke again with all of them. The log of `fuzz-plan` says how many smokes make how many tries, and that of each fuzz job too.

**Shared tries.** When the queue tests everything (a file of `.github` or the pin of the gate changed), all behind it wait. Until 30 December 2026 its fuzz jobs were 8 pieces of the
list in the order of the names, which took 9 to 24 minutes, and `outstore_fuzz` alone made its 20,000 tries on one processor for 18; in 9 of 11 such groups fuzz ended last. Now `fuzz-cut.sh` cuts them by time, at most
8 jobs, and a smoke of over 120 seconds (54 of 779 in the committed table) makes its ordinary tries with 2 to 3 seeds side by side (`TARGET=1,2,3@5000`, `.github/ci/fuzz-split.sh`): as many tries as before, never fewer than 5,000 with
one seed. Its long run stays one seed of 2,000 tries. What only a longer row of tries with one seed finds, the next full run of `main` finds, which makes all 15,000 ordinary and 2,000 long tries with seed 1, at most 3 hours later, as does the nightly with its own.

| Job | What it does |
|---|---|
| `supersede` | merge groups only, not part of `ci green`: when the queue rebuilds a group (an entry ahead left the queue, or one jumped), GitHub starts a run on the new base and leaves the old one going, whose pending jobs then wait in the same `queue: max` concurrency groups ahead of the live group's; this cancels every older, unfinished run of the same pull request's queue entry (head branch `gh-readonly-queue/main/pr-<N>-...`, smaller run id only) (`.github/ci/supersede.sh`, `actions: write` for this job only) |
| `stop-<name>` | merge groups only, not part of `ci green`: one for each job that `ci green` needs; cancels the run when that job is red ("A failed merge group ends at once", above) |
| `plan` | on a push to `main` first asks whether the merge queue already tested exactly this commit (`.github/ci/tested.sh`: a `merge_group` run of `ci.yml` in this repository for the same head SHA, on `gh-readonly-queue/main/...`, with `ci green` green and no other job red, cancelled or still running, apart from the signing of the club's application and `fuzz passed`, which `ci green` does not wait for: `.github/ci/group.sh`); if so (`tested=true`) the push runs no `test`, `fuzz-plan` or `fuzz` jobs and `checks` only checks the deploy result lines (with the switch on, only if every entry of the push is green, `chain.sh`), since the merge group ran the rest on the same tree; `promote` and the deploy jobs follow. Anything else (no such run, an API error, a manual or scheduled run) runs everything. It then chooses the width (`.github/ci/width.sh`): 3 release and 7 san shards for a merge group or a push (10 legs), 3 and 5 for a pull request and every other run (8 legs); the whole tree takes san about 1.6 times as long as release, so san gets more of them. `plan.sh` takes `R,S`; repository variable `CI_SHARDS` (`N` or `R,S`) overrides. A selection is cut by time instead ("Shards by time", above). Then puts every package (a directory with a `BUCK` file), or the selected ones, into those shards per mode (`.github/ci/plan.sh`), by the newest good artifact `timings` of `main` or its merge queue (`.github/ci/timings-fetch.sh`), else `.github/ci/timings.tsv` (seeded from a hosted run), else by C files; a package without a time weighs its C files at the others' rate. Every leg gets its place (`matrix.place`: `rb-legs-<place>`, above), and the fuzz jobs go on where the legs end (`plan`'s output `next`); odd pull requests (by the pull request's number, or the merge queue entry's pr-<N>; else the run number) list san first. `plan` and `fuzz-plan` share the group `rb-<pool>-plan` |
| `test <mode> <shard>` | builds the shard's packages in `release` or `san`; building a test runs it (`.github/ci/test.sh`, test runs two at a time, after everything else, the audits of the test programs included); `.github/ci/results.sh` fails the shard on any failed test not in the quarantine, and on a results file that is missing, empty or cut short (`.github/ci/results-test.sh`); on failure the listing, Buck2's console and the failed results are an artifact `failed-<mode>-<shard>`. An upload of a report that fails or hangs (5 minutes) does not fail a `test` or `fuzz` job: the build and test step has given the verdict by then (`.github/ci/needs-check.sh` holds that no other step may fail unseen) |
| `checks` | `.github/ci/labels.sh` (every `runs-on` is `ubuntu-24.04`: a standard runner, free for a public repository, pinned; no larger, grouped or self-hosted runner), then the test of `tools/librarysheet` (a fixture tree of its own; no build), then `.github/ci/shape.sh` (the club's shape lock against the base's, `docs/architecture.md` 6.4; the label `oneway:ok` lets an intended change through), then `.github/ci/reads.sh` (who sees what in cases and knowhow, against the base's answers, `apps/club/reads`; the label `access:ok` lets an intended change through, but never an answer that became an error or anything of the erased profile; both labels are read by `.github/ci/approved.sh`), then `tools/wave5-check.sh BASE rest`, all of it but the ratchet, against the pull request's base (the merge commit's first parent) or the commit a push replaced |
| `checks-debt` | when `lib`, `apps`, `systems`, a C or BUCK file of `tools`, the pin of the gate or the ratchet's own files changed: the gate-debt tools (`.github/ci/debt-tools.sh`, the gate at its pin) and `tools/wave5-check.sh BASE debt`; when the ratchet itself, its tests or the pin changed, `.github/ci/debt-tests.sh`: its own tests with that compiler, red when a case is skipped (`checks-tools` runs them without one); then the second half of `.github/ci/select-test.sh` when the selection or the gate changed (the first is in `checks`) |
| `checks-git` | `tools/realgit/run.sh`, above |
| `checks-tools` | `.github/ci/tool-tests.sh` (the tests of the checkers themselves, `tools/tests`, only when something they read changed: a file directly in `tools` or in `tools/tests`, `lib/mod/http/catalog`, the gate pin or the script) |
| `fuzz-plan`, `fuzz <n>` | every `c_fuzz` target, or the selected ones, in 8 shards of about equal work, a selection by time ("Shards by time", above) (`.github/ci/fuzz-cut.sh`, by the seconds of each target in `.github/ci/fuzz-seconds.tsv`; a target without a line weighs their mean, and every fuzz job prints its combined `ordinary + long` seconds in that form, so a full run's logs refresh the file) (`.github/ci/fuzz.sh`): each target gets two separate runs from nothing, 15,000 ordinary tries (`-seed=1 -runs=$FUZZ_RUNS`, `[rigor] fuzz_runs`) and 2,000 long tries (`-len_control=0`, `TARGET=1@2000+long`), with fixed load addresses (below), so each verdict depends only on the binary; a selected target gets up to five ordinary seeds, below, or fewer ordinary tries (never under 5,000), above; the log and `OUT.verdicts` name target, kind, seed, tries and verdict of every run; for each run that did not pass, the job log gets the first 60 and last 20 lines of its report (control characters removed, lines cut at 300 bytes) and the command that reproduces it, with kind, seed and tries; `.github/ci/fuzz-test.sh` in `checks` holds that; each job has a place of its own (`rb-legs-<place>`), after those of the run's test jobs |
| `facts` | the nightly and a full run only, after every `test` job: each release shard leaves the gate's facts of its modules (`.github/ci/facts.sh pack`), and this job judges all of them at once with two stages of the gate, `semantic-suppressions` and `symbols` (`tools/facts_rules/check.sh`, `tools/facts_rules/README.md`): what one module cannot show by itself, as a program of the product that reaches a library for tests. Then it runs every test with `threads = True` under ThreadSanitizer (`.github/ci/facts.sh threads`), and one part of 23 of all tests under MemorySanitizer (`.github/ci/facts.sh memory`), which sees a byte that is read although nobody wrote it: a whole run starts at most every three hours, so each test has its turn after about three days, later when `main` stands still. `.github/ci/memory-left.txt` names the tests that are too slow for it, with the reason. A test that compares or searches bytes nobody wrote, on purpose, says so with `ctest_raw` (gate/docs/ctest.md). Who uses a library of others is known from the build files alone, so `checks` asks it in every pull request (`tools/facts_rules/links.sh`). A merge group builds no facts, so a finding turns `main` red, not the pull request |
| `mutants` | the nightly and a full run only, after every `test` job: the next library of the folders in `.github/ci/mutants.txt` is broken on purpose, one place at a time, and its tests run on each change (`.github/ci/mutants.sh`, gate/docs/mutants-list.md). The summary of the run lists the changes that no test noticed. It is for whoever works on that library next: some of them want a test, some do not matter. It is red only when the list could not be made, and `ci green` of such a run is then red too: otherwise nobody would hear of it |
| `ci green` | the one check to require: it runs whatever happened to the other jobs, except in a pull request's run that was cancelled (a new push cancels the older run and waits for its end), where it reads `cancelled`, which does not let anything merge; fails unless every job above succeeded (`.github/ci/needs.sh` forgives only clubd's jobs skipped outside merge groups, `facts` outside a run of everything, and `test` and fuzz jobs skipped on a push with `tested=true`, on a pull request or in a selecting merge group whose changes reach none of them, and in a quick check, and the `checks` jobs on a ready pull request that leaves them to the queue; `.github/ci/needs-check.sh` in `checks` holds both to fixed cases and to the workflow file); lists quarantined failures and quarantined tests that passed (`.github/ci/green.sh`) |
| `release`, `release-twin`, `reproducible` | merge groups (and by hand; on a push to `main` only when `promote` found nothing): clubd in release (`.github/ci/release.sh`), a build provenance attestation, artifact `clubd` with `clubd.sha256` and the attestation's Sigstore bundle `clubd.sigstore.json`; `release-twin` builds it again on another runner, and `reproducible` requires the same sha256, so a binary that depends on its runner cannot merge. In the same build call both make `club.so` (`//apps/club/clubd:club_so`, the club's application as one shared file) and `club_host` (the program that loads it); `release-twin` starts `clubd` and the pair on the same made-up events and compares answers, pages and processes (`tools/pair`): a difference is red in a merge group and by hand, and a warning on `main`. That stands in `release-twin` because it runs freshly built programs with `sudo` and `release` may sign; `reproducible` ties both builds together. `release-twin` also hands the files to `club-app`, which signs them only when their sums are those of `release`. It says the size of `club.so` and warns from 14 MiB, since a host takes at most 16; `reproducible` wants their sums equal too. In a merge group it is red when they were not built or differ. Its message says in one line what to do, mostly which static room in which file has to move into the room that is handed in. On a push to `main` that is a warning. Nothing delivers the two files yet. `clubd` stays in the release for good, also when the pair serves: it reads a copy of the event file for `status`, `states`, `fill` and `names`, which `club_host` does not know, and it has to be of the same commit as the `club.so` that serves (`apps/club/host/README.md`). `ci green` needs the three in merge groups and accepts them skipped elsewhere. `reproducible` shares `release-twin`'s group `rb-<pool>-release-twin` |
| `promote` | push to `main` only, first job of the run (`.github/ci/promote.sh`): the merge group run of the pushed commit (the queue moves `main` to exactly the commit it tested) must have a green `ci green` and `reproducible`; its `clubd` must match its sha256 and its bundle verify (this repo, `ci.yml`, `refs/heads/gh-readonly-queue/main/...`, the commit, a hosted runner). It then attests the same bytes again in this run, which is on `refs/heads/main` (the only ref the VM accepts), and uploads artifact `clubd-main`. Nothing is built again. Repository variable `CI_PROMOTE=off` makes it find nothing, so the push builds and deploys clubd itself (`deploy-fallback`) |
| `club-app`, `club-app-missing`, `club-app-main` | merge groups, after `release` and `reproducible`, when both succeeded; and every push to `main`, after `promote`. The signing of `club.so` and `club_host`, in jobs of their own that `ci green` does not wait for: a wrong or not reproducible file is red through `release-twin` and `reproducible`, only the signing is outside, so it never holds up clubd. `club-app` attests each file with a bundle of its own and uploads artifact `club-app`, each file with `.sha256` and `.sigstore.json`. `club-app-missing` runs only when the files were built and that job did not sign them, whatever the reason: a warning in the summary, and red (never for the queue) with the repository variable `CI_PAIR=on`, to be set when the server takes only the pair. `club-app-main` waits for it, checks sums and bundles as `promote` does for clubd (`promote.sh` with a second folder), attests the same bytes for `main` and uploads `club-app-main`. When there is nothing to sign, as when `promote` found nothing and `main` built clubd itself, it says in its summary that this commit is not deployable as a pair; the next commit carries it |
| `deploy` | push to `main` only, right after `promote`, environment `production`, concurrency group `production-0` or `production-1`, whether the merges on `main` are even or odd in number (`turn`, from `promote.sh`), so two deploys after each other run at the same time: the VM lets the later one get ready while the earlier one is watched, and hands over to it after a good last look (three times in a row at most; the way back stays the last version that passed its whole watch). A running deploy is never cancelled; of those that wait for a group the newest stays: `.github/ci/deploy.sh` checks the sha256 and the bundle (this repo, `ci.yml`, `refs/heads/main`, the commit, a hosted runner), then sends `deploy <sha256> <commit> <bundle bytes>` with the bundle and the binary to the forced command of the deploy key on the VM, which checks them again, rehearses, switches and rolls back on failure. The result line is read by `.github/ci/deploy-result.sh` (tested in `checks` by `deploy-result-test.sh`); a line it does not understand is a failure, never a success; deployed with `page=off` or `page=open` is red too, closes no issue and opens or updates `deploy:failed`, `page=unchecked` is a warning and closes no issue either; since log, summary and issues are public, they say only "the page check failed" (`page=failed`), and the server's own log has the word. Of what the VM says only the known forms of its lines are printed (`public` in `deploy-result.sh`); any other line, an error of ssh too, is one fixed sentence and never a reason for red. When no connection reaches the VM (4 tries in about 3 min), nothing was sent, and `main`'s head is read as this commit, the job hands over: it ends green with a warning and "not deployed, handed over" as the first line of its summary (red, with the issue, if the handover cannot be written), and `deploy-again`, the same job on a fresh runner, tries once more (6 tries in about 12 min) and opens the issue `deploy:failed` if it cannot connect either; if the head cannot be read, `deploy` goes on trying itself, 12 min in all, and opens the issue; a later commit on `main` is left to its own run (`.github/ci/deploy-test.sh` in `checks`). So a green job `deploy` does not prove a deploy: only a line `result=deployed` in the log of `deploy`, `deploy-again` or `deploy-fallback` does. Busy (exit 8) is retried for 15 min, unless `main` has a later commit by then; no result (9) is followed by `status`; blocked (4) opens or updates an issue `deploy:blocked`, a refusal or rollback `deploy:failed`, a rollback to an unhealthy old binary `deploy:urgent`. A commit older than `main`'s head or than the one production runs is not deployed. The job summary shows sha256, commit, result and push -> result time. `deploy-fallback` does the same with the run's own `clubd` when `promote` found nothing, after this run's `ci green` and `reproducible`. To a VM whose status says `pair=on`, `deploy.sh` sends three files as one pair (`pair <commit> <sha256 of the list> <bytes of the list>`): `clubd` and `club_host`, `club.so` from the artifact `club-app-main` of the same run. It fetches them itself then, and waits up to 15 min for the job of that name; no deploy job has it in `needs`, or a signing that fails would skip the deploy without a word. Such a VM gets nothing else: a commit without that artifact is "not deployable yet", red with an issue, nothing is sent and what runs stays. That is so for every push while `CI_PROMOTE=off`: `deploy-fallback` builds `clubd` alone, and nobody signs the two other files. The switch is then no way to deploy; the one that remains is `deploy.sh push` by hand (simple-private, `deploy/DEPLOY.md`), or turning the switch on again and merging. Any other VM gets `clubd` alone, as ever. The VM keeps the newest pair that comes while a deploy runs and takes it by itself afterwards; the one it replaced ends green as `result=superseded`. A new `club_host` goes in at once with the deploy that brings it, by a stop of some seconds; no deploy waits for an hour or a day, and no workflow deploys by the clock. A refusal with `reason=service_not_active` is `deploy:urgent`: the club is down. `.github/workflows/deploy.yml` (by hand, on `main`) redeploys the release of the newest push run that has one (`.github/ci/deploy-fetch.sh`) the same way. |
| `timings` | an untested push to `main`, the nightly (02:37 UTC, off the hour because GitHub drops top-of-hour schedules under load; or a manual run with `nightly`): joins this run's action time per package with the last ones (`.github/ci/timings-join.sh`: half old, half new, since hosted runners differ up to twofold in speed), artifact `timings`, and the same for the run of each test, by which a heavy package is cut. A green merge group does the same in `ci green`, after its verdict, in steps that cannot fail the job, so the shards follow the tree without the nightly. A job counts only the packages it was asked to test, so a selection leaves the times of all others as they were. `.github/ci/timings-test.sh` in `checks` holds what stands in for a missing or broken table. A full run does the same, and joins the seconds of the fuzz targets too. The nightly otherwise runs what a manual run does, the whole tree and clubd's two builds |
| `main red` | after the nightly and a full run, not part of `ci green`: the issue `main:red`, "When main is red" below. The only job beside the deploy jobs with `issues: write`. `.github/ci/main-red-test.sh` in `checks-debt` holds it, and when a full run starts |

The record of a run: `.github/ci/gate-record` keeps, after each `test` and `fuzz` leg, which actions ran and how each ended, the failed tests
with their reasons, and the lines around each place that a message names, in the folder `gate-spool` of the artifact `report-<leg>` (of a failed
fuzz leg `fuzz-failed-<n>`). It judges and prints nothing, cannot change the outcome of a step and stops after two minutes. Of the nightly fuzz, whose reports are hidden,
it keeps the exit alone. The repository variable `GATE_RECORD=0` switches it off. It is bash and `jq` (`gate-record.jq` makes the rows and masks
keys, passwords and addresses first); `.github/ci/gate-record-test.sh` holds it, called by `fuzz-passed-test.sh`.

Every job of the CI starts with `.github/ci/guard.sh`, after the checkout: it fails unless the runner is a standard GitHub-hosted one
(environment `github-hosted`, name `GitHub Actions <n>`, 4 processors) and the repository is public, so a billed runner stops at once.

## When main is red

A full run or a nightly that is red opens the issue `main:red` (`.github/ci/main-red.sh`; one open issue at most, later runs rewrite it, the next green one closes it). When it is open:

1. Read "What failed". "Ended without a verdict" means that no test failed: a machine, a download or a cancelled job. The next full run tests the same
   commit again; if that ends the same way, look at the job.
2. Look at the merges under "look here first": Buck2's hashes say that they change something the red targets are built from. If there are none, think
   of a test that is not always green (a time limit of 10 s on a slow machine) or of the machine image.
3. Repair it, or revert the merge, by a pull request like any other. Merging and deploying go on meanwhile: nothing stops by itself, so decide whether production is
   affected. A red fuzz target of the nightly is only named; look for it as described in the next section.
4. Then ask why the selection missed it: a file that a target reads and does not declare is a fault of its own.
5. Do not close the issue by hand: a green full run does, at the latest 3 hours after the repair, or at once with `gh workflow run ci.yml -f full=true`.

## Fuzz smokes: seeds and load addresses

libFuzzer mixes values that a program compares into its next inputs, and some of these values are addresses. Linux loads a program at another
address at every start, so the same binary with the same seed tried other inputs each time and could pass in one job and fail in the next. So
the gate runs every fuzz program under `setarch -R`, which turns random load addresses off for that program alone; where the call is refused
the run has no verdict. Docker's own seccomp profile refuses it, so the container of the fuzz step, and no other, has
`.github/ci/fuzz-seccomp.json`: the default profile of Docker 29.10.2 with one value more (`personality` 0x40000). `.github/ci/in-image.sh`
gives it when `FUZZ_NAMES_ONLY` is set, also to nothing, which only the fuzz step does, and the job log names the Docker of the machine.
`.github/ci/fuzz-test.sh` holds the file to that profile by its sum. The step `.github/ci/addresses.sh` (`kernel.randomize_va_space=0` on a
GitHub-hosted runner, which is thrown away after the job) does the same for the whole machine and is no longer needed for the runs.

Each target runs two separate smokes from nothing: 15,000 ordinary tries (`FUZZ_RUNS`) and 2,000 long tries (`-len_control=0`, long inputs from the first try).
This mix requires comparison hooks off (`[rigor] fuzz_compare_hooks = off` in `.buckconfig`).
The gate's action runs seed 1 with ordinary input growth.
For the long run, any seed other than 1, or fewer ordinary tries, `.github/ci/fuzz.sh` uses `TARGET[script]`.
It rewrites both ` -seed=1 ` places (with spaces around them: the command and the report line), failing if it does not find exactly two.
For the long kind it adds `-len_control=0` to both places.
The item form is `TARGET=SEEDS[@TRIES][+KIND]` (`ordinary` by default, or `long`); `TARGET=SEEDS` and `TARGET=SEEDS@TRIES` stay valid.
Long tries come only from `@TRIES+long` (default and maximum 2,000 in `fuzz.sh`; `in-image.sh` does not pass `FUZZ_LONG_RUNS`).
Long runs are judged like ordinary ones: a pass needs `runs_done >= budget >= asked`.
A run that stops short of its budget fails.
A long run with `fail rc=0` is never retried at full tries; it stays red and logs `no new input kept` when there is no crash file and the report says that the budget added no unit to the corpus.
Do not start such a job again: with the same seed the same program ends the same way. It is no crash, but none of the 2,000 long inputs reached code that the inputs before it had not.
Look first at what the fuzz program does with a long input. If it returns early above some length, let it read the first part instead of nothing.
If it does read long inputs, give it a start input that gets past its first checks (`corpus` of `c_fuzz`, `gate/docs/fuzz.md`), and run the `reproduce` command of the log until it passes.
In the first run of all 823 programs with this mix (30 December 2026) no long run ended so.
`fuzz.sh` asks for tier `nightly` only for its 3,300 s guard instead of 600 s.
Outside `FUZZ_NAMES_ONLY=1` (the nightly, where red lines say only `fuzz: TARGET failed` while the summary above gives counts), logs, `OUT.verdicts` and `reproduce` name kind, seed and tries.

`fuzz.sh` writes long wall seconds to `OUT.long.seconds`.
`ci.yml` adds them to the ordinary `fuzz_run` seconds in `OUT.seconds` with the header `# mix ordinary=<N> long=<M>`.
A table without that header counts as 20,000 ordinary tries with no long run.
`fuzz-tries.sh` and `fuzz-split.sh` divide by the table's ordinary count (20,000 when headerless).
For a combined table (`long > 0`), `fuzz-tries.sh` keeps `LONG_SHARE=0.6` of each total unscaled so the fixed long part is not shrunk with fewer ordinary tries.
On a mix mismatch, `fuzz-seconds.sh join` takes the new seconds whole; when mixes match, it blends half old and half new.
`fuzz-seconds.sh fetch` accepts headerless artifacts while `TABLE` has no header, and rejects mismatched mixes once `TABLE` has one.

One seed that always gives the same verdict can also always give the same wrong "pass". So a pull request runs the targets it selects with
ordinary seeds 1 to 5 (`.github/ci/fuzz-seeds.sh`). A target whose one run takes over 120 s has seed 1 only, and the others
get fewer seeds where their job would take over 300 s (the wanted time and 60), or longer than the longest job with one seed, by the measured seconds. So does a merge group that
selects ("The switch"). A run of all targets has seed 1. The long run always uses seed 1 (or the date seed on the nightly). More seeds find more than more runs: one fault was found by 22 of 40 seeds, and with five times the runs by the same number.

The nightly runs every target with the date as its seed (`20261224`) for both kinds instead of seed 1, which the full runs and the merge groups have. So each
night tries inputs that nobody has tried. Its log names a red target and nothing more, and it uploads no report. It blocks no merge.
A red fuzz target of the nightly opens one issue (`fuzz:nightly`, title with the target's name only, no seed or input); a later night adds a comment, and a green night does not close it.

**Skipping unchanged fuzz runs.** Outside the nightly, when `FUZZ_PASSED` is non-empty,
`.github/ci/fuzz.sh` builds each binary, gate script and `needed` audit and computes a `v2` SHA-256 key
(binary, sorted corpus hashes, kind, seed, tries, `runs`/`tier_runs`/`seconds`,
gate script, `fuzz.sh`, symbolizer, seccomp profile and pinned worker image id; never the target name).
`fuzz-plan` runs `fuzz-passed.sh fetch` once (within 90 s, joining up to the 3 newest usable `fuzz-passed`
artifacts of the first 20, at most 14 days old, from green `ci.yml` runs on `main` or its merge queue,
newest last-used date per key winning) and passes it as `fuzz-passed-read` (1 day); `fetch` never reads that name.
A run is skipped as `passed before (run N)` only when its key is in that file; each fuzz job holds no token.
The job `fuzz-passed` fetches a fresh old list and writes the next one from shard reports after `ci green` and `fuzz` succeed,
with no code under test and no write token (14 days; `merge_group`, or `push`/`inputs.full` on `main`); a pull request cannot reach it.
A missing, broken, expired or untrusted list is passed over; without a usable one, with an empty or mismatched image id, or after a change to `fuzz.sh`, everything runs; the nightly never reads or writes it.
A pass with fewer or shared tries enters too, and only a run with the same seed and as many tries finds it; used entries refresh, entries unused for 14 days drop, `fuzz-seconds.tsv` keeps skipped targets' seconds (mix mismatch replaces), and `fuzz-cut.sh`/`fuzz-split.sh` still plan as if every program ran.

In a test, take the number of rows from the table (`POSTING_KEYS_ROWS`) and do not write it by hand: a new row then also moves the test.

## Memory check

Red in the step "One part of 23 of all tests, under MemorySanitizer": the log names the part, and `.github/ci/facts.sh memory OUT PART` runs it again. Read the
first frame of the product in the report: a variable or a field there was read before anything was written to it. The cure is in the product or in the
test, never a line in `.github/ci/memory-left.txt`; that list is for tests that do not end in time.

## Quarantine

`.github/ci/quarantine.txt`: one line per test the CI does not hold against a change, `<results target> <test id>  <reason>; <issue URL>`.
The test still runs and its failure is reported, but it does not fail its shard. `ci green` checks every line's form and lists the
quarantined tests that passed, whose lines should go.

## Club byte-identity check

`tools/e2e/same-bytes.sh <base-commit>` builds `simple//tools/e2e/app:same_bytes_print` at `<base-commit>` (in a temporary
`git worktree` under `buck-out/same-bytes/`) and in the working tree, runs each, and diffs the sorted SHA-256 listings of
`data/events.raw` and every file in `blobs/` from the fixed club session `tools/e2e/app/same/session.case` (fresh start on
`simfs` from no file, reads, writes, outgoing calls to iCash, D1 and Viva, stored blobs and a
`crash` restart). There is no checked-in reference file. Rule: a pull request that touches a host path that runs under
`hostsim` (`lib/drv/`, `lib/rt/evhost/`, `lib/sim/`, the root's wiring) must give the same listing at its base and its head;
club changes are free to change the bytes and need do nothing. Alongside this byte comparison,
`simple//lib/drv/root:root_order_test` (`lib/drv/root/tests/root_order_test.c`) checks the driver table order directly from
`root_loop_init`; together they are the guard for host changes. If the base commit resolves and a successful `git ls-tree`
confirms `tools/e2e/same-bytes.sh` does not exist there, the script prints
`base has no same-bytes target: nothing to compare` and exits 0; if the base has that script, the head script builds the
printer target at both sides and any failure to build or run it is exit 2. Exit codes: 0 when the listings are equal or the
resolved base has no `tools/e2e/same-bytes.sh`; 1 when the two listings differ (the differing lines are printed); 2 on bad
usage, a base that does not resolve to a commit in the clone (`git rev-parse --verify --quiet "$base^{commit}"`), any git
error (missing or corrupt object, partial clone without lazy fetch), a missing `.buckroot` in the base tree, a missing or
dirty `gate/` work tree or a `gate/` HEAD differing from the index pin, a printer path outside that side's `buck-out` (or,
for the head, inside `buck-out/same-bytes/`), an empty listing or one without `data/events.raw`, or a build or printer run
that fails on either side (one line on standard error naming what failed). On every run without a remote cache, the base
build in its fresh worktree fetches the toolchain archives again (~1.69 GB compressed: LLVM 19.1.7 ~1.65 GB, `llvm-libs`
~10 MB, Debian bullseye sysroot ~19 MB, `libgcc-10-dev` ~2.3 MB); the script prints that notice to standard error. CI runs
the script only when it is hooked into the workflow (that hook is not part of this change). Alongside it,
`simple//tools/e2e/app:new_same_bytes_test` runs the same session twice from no file as a determinism test, and its
`coverage` test asserts `starts == 2`, iCash/D1/Viva/blob/outside calls answered, and per-step success via
`newkit_line_starts` for the first `sync.run` (step 2), `cash.add` (step 5, `5 0 Added entry 1.`) and the second `sync.run`
(step 11).
What the check cannot see:
- No `lib/io` code runs under `hostsim`, which replaces the clock, network, files and transport:
  `b2 cquery --target-platforms toolchains//:linux_release "deps(simple//tools/e2e/app:new_same_bytes_test)"` shows it still
  links `lib/io/cabundle` (`cacert`, `cacert__gen`), `lib/io/httpsx`, `lib/io/posix_clock`, `lib/io/posix_fs`,
  `lib/io/posix_listen`, `lib/io/posix_net`, `lib/io/posix_rand`, `lib/io/rs256` and `lib/io/tls_stream` (through
  `//apps/club/clubd:root` and `//lib/sim/hostsim`), so a pull request changing any of them selects the test without being
  checked by it.
- The `crash` step (`new_restart` / `hostsim_crash`) happens at a settled point between file calls, so a lost sync, a reordered
  write and sync, torn or partial appends, and disk-full handling are not seen (no `simfs_fault` is set).
- Drivers that push no input in the session: `ROOT_SLOT_DROP`, `ROOT_SLOT_MEDIA`, `ROOT_SLOT_EXPORTS` and
  `ROOT_SLOT_CONSOLE`.
- File modes (`simfs_mode`) and the secrets place (`HOSTSIM_PLACE_SECRETS`) are not included in the listing.
- The byte comparison does not see a swap of two drivers that never push into the same system's inbox in one turn (the run
  steps systems round-robin and takes one input per system per pass in inbox order). A socket-and-clock reorder is caught by
  `root_order_test`; what neither check sees is a change in how or when the socket and the clock push in one turn (the session
  has no turn where both push into Front's inbox; accepted limit, no change to the case format). A blobs-and-HTTPS reorder is
  caught by `root_order_test`; what neither check sees is a change in how or when the blobs and the HTTPS drivers push in one
  turn (the session has no turn where both push into Outside's inbox). In this session, M2 (`ROOT_SLOT_CLOCK` moved to just
  before `ROOT_SLOT_SOCKET`) is caught (exit 1) because the clock leaves slot 0 and turns behind HTTPS; M3 (`ROOT_SLOT_CLOCK`
  and `ROOT_SLOT_CONSOLE` swapped) is not seen (exit 0, console pushes no input); M1 (`ROOT_SLOT_BLOBS` and `ROOT_SLOT_HTTPS`
  swapped) is not seen (exit 0) because after the restart at most 3 of Outside's 4 tick bindings are asked at once, so the
  clock cannot fill its 4-entry inbox. In the first boot the clock advances that would fill it end the case unsettled.
  `simple//lib/drv/root:root_order_test` covers the table order itself (failing on M1, M3 and any other reorder until the
  test's list is updated); together with `same-bytes.sh` it is the guard for host changes. The order test checks the slot
  table only: a change in the turn logic of `lib/drv/loop` (for example iterating the drivers in another order, or how slot
  0's held input is offered first) is invisible to it, and the byte comparison sees such a change only where the session has
  same-inbox overlaps (the clock and HTTPS into Outside).

## Reproduce a shard locally

The job's step "Build and test" prints the shard's packages; `.github/ci/test.sh <mode> <out> <packages>` inside the worker image is
the same build. The step writes the list into a file and hands it on in words of their own: Linux takes at most 131,071 bytes in one word of a
command or of the environment, and a job of many cut packages names more. Every shard is independent: re-running a failed job repeats it on a fresh runner.

## App release build (`tools/appbuild/`)

`tools/appbuild/` prepares the release build for every app binary, not only `clubd`. CI does not call it yet.

- `tools/appbuild/apps.txt`: one Buck2 target per line (blank lines and `#` comments allowed), listing `simple//apps/club/clubd:clubd`
  and `simple//apps/demo/root:demo`.
- `tools/appbuild/build.sh OUT [LIST]`: builds every target in `LIST` (default `tools/appbuild/apps.txt`) for
  `toolchains//:linux_release` with the same flags as `.github/ci/release.sh` plus `--keep-going` in one Buck2 invocation, then stops
  the daemon. Before building it removes any existing `OUT/<name>` and `OUT/<name>.sha256` for the listed names so a failed build
  cannot leave stale files behind. For each target it copies the binary to `OUT/<name>` (the name after `:`) and writes
  `OUT/<name>.sha256` in `sha256sum` form. It refuses duplicate targets or duplicate names before building, prints
  `appbuild: failed: <target>` for each target without output when the build fails, and does not use `git`. Exit codes: `0` on
  success, `2` only for wrong usage, and `1` for every other failure regardless of the build tool's own exit code.
- `tools/appbuild/test.sh`: self-contained test using a stand-in `buck2` via `APPBUILD_BUCK2`. Run `tools/appbuild/test.sh`. CI does
  not run `tools/appbuild/test.sh` yet either.
- To add an app, append its Buck2 target line to `tools/appbuild/apps.txt`.
