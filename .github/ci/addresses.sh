#!/usr/bin/env bash
# .github/ci/addresses.sh: turns the random load addresses of programs off on this machine, for the fuzz jobs. libFuzzer mixes values that
# the program compares into its next inputs, and some of them are addresses, so with random ones the same seed gives another verdict at
# the next start (docs/ci.md). It changes a setting of the whole machine, so it runs only on a throwaway one: guard.sh must know this job
# as a standard GitHub-hosted runner, by the runner's environment and name and by its processors, or nothing is changed and the job fails.
# Everywhere else `setarch -R` in front of the one program does the same.
set -euo pipefail
"$(dirname "${BASH_SOURCE[0]}")/guard.sh"
before="$(cat /proc/sys/kernel/randomize_va_space)"
sudo -n sysctl -q -w kernel.randomize_va_space=0
after="$(cat /proc/sys/kernel/randomize_va_space)"
[ "$after" = 0 ] || { echo "addresses: still random (randomize_va_space=$after)" >&2; exit 1; }
echo "addresses: a GitHub-hosted runner, thrown away after this job: load addresses fixed (randomize_va_space $before -> 0)"
