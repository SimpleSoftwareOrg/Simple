#!/usr/bin/env bash
# tools/realgit/build.sh TARGET...: builds the targets in one call for toolchains//:linux_release inside the worker image, as
# .github/ci/release.sh does, and prints the listing of Buck2 ("simple//tools/x:x PATH"). Only for a hosted runner, after .github/ci/setup.sh.
set -euo pipefail
names="$(mktemp "$RUNNER_TEMP/realgit-image.XXXXXX")"
trap 'rm -f -- "$names"' EXIT
GITHUB_ENV="$names" .github/ci/image.sh >&2
SIMPLE_IMAGE="$(sed -n 's/^SIMPLE_IMAGE=//p' "$names")"
export SIMPLE_IMAGE
.github/ci/in-image.sh bash -c '
  status=0
  gate/tools/buck2 build --config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple \
    --keep-going --show-full-output "$@" || status=$?
  gate/tools/buck2 kill > /dev/null 2>&1 || true
  exit "$status"' build "$@"
