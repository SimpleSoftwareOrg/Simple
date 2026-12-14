# CI on GitHub-hosted runners

`.github/workflows/ci.yml` runs on every pull request to `main` (and to `wave5` until it is merged), on every push to `main` and by hand.
It uses no secret and no farm: plain Buck2, the pinned client of `gate/tools/buck2.version` (downloaded and checked against its
sha256), runs every action on the runner itself, inside Simple's pinned worker image (`.github/ci/worker-image`, checked layer by layer
against `image.id` before docker loads it). The gate's execution platform runs remote only (`local_enabled = False`), so the CI passes
`--config-file .github/ci/local.buckconfig`, which names the prelude's local platform. Each job downloads the toolchain archives
itself; Buck2 checks each against the sha256 in `gate/toolchains/BUCK`.

| Job | What it does |
|---|---|
| `plan` | puts every package (a directory with a `BUCK` file) into `SHARDS` shards per mode (`.github/ci/plan.sh`), by the timings of the last main run (artifact `timings`), else `.github/ci/timings.tsv` (seeded from a hosted run), else by C files. 32 shards: the org's concurrent jobs are shared and every shard pays a fixed setup of about 1.5 min (toolchain download and unpack), so fewer, larger shards finish sooner |
| `test <mode> <shard>` | builds the shard's packages in `release` or `san`; building a test runs it (`.github/ci/test.sh`, test runs two at a time); `.github/ci/results.sh` fails the shard on any failed test not in the quarantine; on failure the listing, Buck2's console and the failed results are an artifact `failed-<mode>-<shard>` |
| `checks` | `.github/ci/labels.sh` (every `runs-on` is `ubuntu-latest`, `ubuntu-24.04` or `ubuntu-24.04-arm`: standard runners, free for a public repository; no larger, grouped or self-hosted runner), then `tools/wave5-check.sh` against the pull request's base (the merge commit's first parent) or the commit a push replaced, with the gate-debt tools set up when `lib`, `apps` or `systems` changed (`.github/ci/debt-tools.sh`) |
| `fuzz-plan`, `fuzz <n>` | every `c_fuzz` target, built for `linux_fuzz` and run with `-seed=1 -runs=$FUZZ_RUNS`, at most `$FUZZ_SECONDS` s each, in `FUZZ_SHARDS` shards (`.github/ci/fuzz.sh`) |
| `ci green` | the one check to require: fails unless every job above succeeded; lists quarantined failures and quarantined tests that passed (`.github/ci/green.sh`) |
| `release`, `release-twin`, `reproducible` | push to `main` (and by hand) only: clubd in release, artifact `clubd` with `clubd.sha256`, a build provenance attestation; a second build on another runner must give the same sha256 |
| `timings` | push to `main` only: this run's action time per package over the last ones, artifact `timings` |

## Quarantine

`.github/ci/quarantine.txt`: one line per test the CI does not hold against a change, `<results target> <test id>  <reason>; <issue URL>`.
The test still runs and its failure is reported, but it does not fail its shard. `ci green` checks every line's form and lists the
quarantined tests that passed, whose lines should go.

## Reproduce a shard locally

The job's step "Build and test" prints the shard's packages; `.github/ci/test.sh <mode> <out> <packages>` inside the worker image is
the same build. Every shard is independent: re-running a failed job repeats it on a fresh runner.
