# CI on GitHub-hosted runners

`.github/workflows/ci.yml` runs on every pull request to `main` (and to `wave5` until it is merged), on every merge group of `main`'s
merge queue, on every push to `main` and by hand. `main` takes changes only through the merge queue (ruleset `main`: pull request,
`ci green`, merge queue, no force push, no deletion, nobody bypasses): the queue merges a pull request into the newest `main` on a
temporary branch, runs `ci.yml` there (`merge_group`), and moves `main` to exactly that tested commit when `ci green` passes. Turn on
auto-merge on a pull request (`gh pr merge --auto --merge`) and it joins the queue once its own `ci green` passes.
It uses no secret and no farm: plain Buck2, the pinned client of `gate/tools/buck2.version` (downloaded and checked against its
sha256), runs every action on the runner itself, inside Simple's pinned worker image (`.github/ci/worker-image`, checked layer by layer
against `image.id` before docker loads it).

**Build cache.** Each build job starts bazel-remote (a pinned release, sha256-checked) on `127.0.0.1` over a directory that
`actions/cache` restores: the newest entry `bcache-v1-<mode>-…` of `main` (`.github/ci/cache.sh`). `cache.sh` writes `.buckconfig.local`:
the gate's execution platform with `[rbe] cache_only = true` (`gate/toolchains/platforms.bzl`) runs every action on the runner, looks it
up in that cache first and uploads its result; the gate's C rules allow the uploads (`allow_cache_upload`). It also sets the pinned
worker image as `[rbe] worker_image_digest`, which the gate puts into every action's key. A hit has the same action digest as the
action, so a test result is reused only for the same test binary, inputs and image; a failed action is never cached. Only the
`cache` job of a push to `main` (or a manual run) saves an entry, after building and testing the whole tree in its mode, and keeps the
newest one per mode; every other job only restores, so a pull request cannot write what another run reads. bazel-remote bounds each
entry (2 GB release, 3 GB san, 2 GB fuzz) by its own LRU, so the entries stay under 7 GB of the repository's 10 GB; the nightly saves a fresh generation, which drops what a day of warm saves accumulated. A build that fails on a download from the cache is built again by a fresh Buck2 daemon, then once more with no cache (without `.buckconfig.local`), so a bad cache costs time, never a verdict; `cache.sh log` then shows the server's warnings. The repository
variable `CI_CACHE=off` turns the cache off: every job then passes `--config-file .github/ci/local.buckconfig` (the prelude's local
platform) and builds everything, including the toolchain archives (checked against the sha256 in `gate/toolchains/BUCK`).

| Job | What it does |
|---|---|
| `plan` | decides first whether jobs read the cache (`CI_CACHE`, and no open issue labelled `ci:cache-divergence`), then chooses the width: 5 shards per mode for a pull request or merge group that reads the cache (10 legs, one per test slot of its pool: with the cache most of a leg is its fixed setup, so fewer, longer legs finish sooner), else 16 shards per mode, or 32 for a wide change (`.github/ci/width.sh`: a changed file outside every package, such as the gate pin or the root configuration, or changed packages whose reverse dependencies hold a quarter or more of the test results, by `cquery`); repository variable `CI_SHARDS` overrides, up to 32 (64 legs fill each of the 10 test slots of a pool with at most 7 waiting jobs per run, far from the 100 a concurrency group keeps). Then puts every package (a directory with a `BUCK` file) into that many shards per mode (`.github/ci/plan.sh`), by the timings of the last main run (artifact `timings`), else `.github/ci/timings.tsv` (seeded from a hosted run), else by C files. The nightly keeps 32 |
| `test <mode> <shard>` | builds the shard's packages in `release` or `san`; building a test runs it (`.github/ci/test.sh`, test runs two at a time); `.github/ci/results.sh` fails the shard on any failed test not in the quarantine; on failure the listing, Buck2's console and the failed results are an artifact `failed-<mode>-<shard>` |
| `checks` | `.github/ci/labels.sh` (every `runs-on` is `ubuntu-24.04`: a standard runner, free for a public repository, pinned; no larger, grouped or self-hosted runner), then `tools/wave5-check.sh` against the pull request's base (the merge commit's first parent) or the commit a push replaced, with the gate-debt tools set up when `lib`, `apps` or `systems` changed (`.github/ci/debt-tools.sh`) |
| `fuzz-plan`, `fuzz <n>` | every `c_fuzz` target in `FUZZ_SHARDS` shards (`.github/ci/fuzz.sh`): its `fuzz_run`, the gate's Buck2 action that runs the libFuzzer binary with `-seed=1 -runs=$FUZZ_RUNS` (`[rigor] fuzz_runs`) and no time limit, so its verdict depends only on the binary; through the cache (entry `bcache-v1-fuzz-…`, 2 GB) an unchanged target's smoke is not run again. The nightly runs every smoke with no cache. `fuzz-plan` also runs `.github/ci/twins.sh`: with the cache, the results run each `c_test`'s `<name>__bin` (a `cxx_binary` whose link may be cached; the `cxx_test`'s never is), so it fails unless every `cxx_test` has a `__bin` with the same sources, deps, flags and compatibility |
| `ci green` | the one check to require: fails unless every job above succeeded; lists quarantined failures and quarantined tests that passed (`.github/ci/green.sh`) |
| `release`, `release-twin`, `reproducible` | merge groups (and by hand; on a push to `main` only when `promote` found nothing): clubd in release through the build cache (restore only), a build provenance attestation, artifact `clubd` with `clubd.sha256` and the attestation's Sigstore bundle `clubd.sigstore.json`; `release-twin` builds it again on another runner with no cache, and `reproducible` requires the same sha256, so a binary that depends on a cache entry cannot merge. `ci green` needs the three in merge groups and accepts them skipped elsewhere |
| `promote` | push to `main` only, first job of the run (`.github/ci/promote.sh`): the merge group run of the pushed commit (the queue moves `main` to exactly the commit it tested) must have a green `ci green` and `reproducible`; its `clubd` must match its sha256 and its bundle verify (this repo, `ci.yml`, `refs/heads/gh-readonly-queue/main/...`, the commit, a hosted runner). It then attests the same bytes again in this run, which is on `refs/heads/main` (the only ref the VM accepts), and uploads artifact `clubd-main`. Nothing is built again. Repository variable `CI_PROMOTE=off` makes it find nothing, so the push builds and deploys clubd itself (`deploy-fallback`) |
| `deploy` | push to `main` only, right after `promote`, environment `production`, concurrency group `production` (queued, never cancelled): `.github/ci/deploy.sh` checks the sha256 and the bundle (this repo, `ci.yml`, `refs/heads/main`, the commit, a hosted runner), then sends `deploy <sha256> <commit> <bundle bytes>` with the bundle and the binary to the forced command of the deploy key on the VM, which checks them again, rehearses, switches and rolls back on failure. Busy (exit 8) is retried for 15 min; no result (9) is followed by `status`; blocked (4) opens or updates an issue `deploy:blocked`, a refusal or rollback `deploy:failed`, a rollback to an unhealthy old binary `deploy:urgent`. A commit older than `main`'s head or than the one production runs is not deployed. The job summary shows sha256, commit, result and push -> result time. `deploy-fallback` does the same with the run's own `clubd` when `promote` found nothing, after this run's `ci green` and `reproducible`. `.github/workflows/deploy.yml` (by hand, on `main`) redeploys the release of the newest push run that has one (`.github/ci/deploy-fetch.sh`) the same way |
| `cache <mode>` | push to `main`, the nightly and manual runs only, not part of `ci green`: restores the newest entry (the nightly does not), builds and tests the whole tree in `release` or `san`, or runs every fuzz smoke (`fuzz`), through the cache, saves `bcache-v1-<mode>-<sha>-<run>`, deletes every older entry of the mode on its branch; red when the whole tree is (after the save) |
| `nightly-compare` | the nightly (03:00 UTC, or a manual run with `nightly`) only: every test shard ran twice, through the cache (as a pull request does) and with no cache (`cold`); `.github/ci/compare.sh` compares every test's status of the result targets both sides have. A difference opens (or comments on) an issue labelled `ci:cache-divergence`; while one is open, the `plan` job turns the cache off for every job that reads it. The nightly's `cache` jobs start from nothing, so it also saves a fresh generation; its cold shards replace the timings. `inject` (manual) flips one warm verdict: the self-test of this check |
| `timings` | push to `main` only: this run's action time per package over the last ones, artifact `timings`; a package keeps its largest time, so cache hits do not make it look light |

Every job of the CI starts with `.github/ci/guard.sh`, after the checkout: it fails unless the runner is a standard GitHub-hosted one
(environment `github-hosted`, name `GitHub Actions <n>`, 4 processors) and the repository is public, so a billed runner stops at once.

## Quarantine

`.github/ci/quarantine.txt`: one line per test the CI does not hold against a change, `<results target> <test id>  <reason>; <issue URL>`.
The test still runs and its failure is reported, but it does not fail its shard. `ci green` checks every line's form and lists the
quarantined tests that passed, whose lines should go.

## Reproduce a shard locally

The job's step "Build and test" prints the shard's packages; `.github/ci/test.sh <mode> <out> <packages>` inside the worker image is
the same build. Every shard is independent: re-running a failed job repeats it on a fresh runner.
