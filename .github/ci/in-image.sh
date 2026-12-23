#!/usr/bin/env bash
# .github/ci/in-image.sh COMMAND [ARG]...: run COMMAND from Simple's root inside Simple's worker image ($SIMPLE_IMAGE, from image.sh),
# as the runner's user, with $RUNNER_TEMP and the checkout mounted at their own paths, the pinned Buck2 client at /opt/buck2 ($BUCK2_BIN). The checkout is mounted at its own path, so paths
# Buck2 prints hold outside too. xz unpacks with all processors (XZ_DEFAULTS): every job unpacks the LLVM release. No network restriction and no sandbox: hosted CI, not the farm.
set -euo pipefail
root="$PWD"
home="$RUNNER_TEMP/home"
mkdir -p "$home"
exec docker run --rm --init --network host --user "$(id -u):$(id -g)" \
  -e HOME="$home" -e TMPDIR="$home" -e BUCK2_BIN=/opt/buck2 -e GIT_DIR=/nonexistent-for-buck2-identity \
  -e TEST_JOBS="${TEST_JOBS:-2}" -e FUZZ_RUNS="${FUZZ_RUNS:-20000}" -e FUZZ_SECONDS="${FUZZ_SECONDS:-60}" -e FUZZ_NAMES_ONLY="${FUZZ_NAMES_ONLY:-}" -e XZ_DEFAULTS=-T0 \
  -v "$BUCK2_BIN:/opt/buck2:ro" -v /etc/ssl/certs:/etc/ssl/certs:ro -v "$RUNNER_TEMP:$RUNNER_TEMP" -v "$root:$root" -w "$root" \
  "$SIMPLE_IMAGE" "$@"
