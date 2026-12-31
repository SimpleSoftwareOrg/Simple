#!/usr/bin/env bash
# .github/ci/in-image.sh COMMAND [ARG]...: run COMMAND from Simple's root inside Simple's worker image ($SIMPLE_IMAGE, from image.sh),
# as the runner's user, with $RUNNER_TEMP and the checkout mounted at their own paths, the pinned Buck2 client at /opt/buck2 ($BUCK2_BIN). The checkout is mounted at its own path, so paths
# Buck2 prints hold outside too. xz unpacks with all processors (XZ_DEFAULTS): every job unpacks the LLVM release. No network restriction and no sandbox: hosted CI, not the farm.
# The container has Docker's own seccomp profile. Only the fuzz step, the one that sets FUZZ_NAMES_ONLY (to 1 or to nothing), gets
# fuzz-seccomp.json: the default profile of Docker 29.10.2 with one value more, personality 0x40000 (ADDR_NO_RANDOMIZE), which the gate's
# fuzz runs need for setarch -R. The log then names the Docker of the machine, so that a newer default profile is seen.
set -euo pipefail
root="$PWD"
home="$RUNNER_TEMP/home"
mkdir -p "$home"
seccomp=()
fuzz_env=()
fuzz_mounts=()
if [ -n "${FUZZ_NAMES_ONLY+set}" ]; then
  seccomp=(--security-opt "seccomp=$root/.github/ci/fuzz-seccomp.json")
  fuzz_image_id="${FUZZ_IMAGE_ID:-}"
  if [ -z "$fuzz_image_id" ] && [ -f "$root/.github/ci/worker-image/image.id" ]; then
    img_pin="$(tr -d '[:space:]' < "$root/.github/ci/worker-image/image.id" 2> /dev/null || true)"
    if [[ "$img_pin" =~ ^sha256:[0-9a-f]{64}$ ]] && [ "$SIMPLE_IMAGE" = "simple-worker:${img_pin:7:12}" ]; then
      fuzz_image_id="$img_pin"
    fi
  fi
  fuzz_env=(-e "FUZZ_PASSED=${FUZZ_PASSED:-}" -e "FUZZ_IMAGE_ID=$fuzz_image_id" -e "GITHUB_RUN_ID=${GITHUB_RUN_ID:-}")
  [ -z "${FUZZ_PASSED:-}" ] || [ ! -f "$FUZZ_PASSED" ] || fuzz_mounts=(-v "$FUZZ_PASSED:$FUZZ_PASSED:ro")
  echo "in-image: Docker $(docker version --format '{{.Client.Version}}, server {{.Server.Version}}' 2> /dev/null || echo unknown), .github/ci/fuzz-seccomp.json"
fi
# The folders of the tests lie in memory: hundreds of thousands of syncs of the runner's disk are most of what some of them wait for, and a test kills
# processes, never the machine. Buck2 gives each action its folder below buck-out/v2/tmp.
memory=()
if [ "${1:-}" = .github/ci/test.sh ]; then
  mkdir -p "$root/buck-out/v2/tmp"
  memory=(--tmpfs "$root/buck-out/v2/tmp:rw,exec,size=6g,mode=0755,uid=$(id -u),gid=$(id -g)")
fi
exec docker run --rm --init "${seccomp[@]}" "${memory[@]}" --network host --user "$(id -u):$(id -g)" \
  -e HOME="$home" -e TMPDIR="$home" -e BUCK2_BIN=/opt/buck2 -e GIT_DIR=/nonexistent-for-buck2-identity \
  -e TEST_JOBS="${TEST_JOBS:-2}" -e TEST_REPORTS="${TEST_REPORTS:-}" -e FUZZ_RUNS="${FUZZ_RUNS:-20000}" -e FUZZ_SECONDS="${FUZZ_SECONDS:-60}" -e FUZZ_NAMES_ONLY="${FUZZ_NAMES_ONLY:-}" -e XZ_DEFAULTS=-T0 \
  "${fuzz_env[@]}" \
  -v "$BUCK2_BIN:/opt/buck2:ro" -v /etc/ssl/certs:/etc/ssl/certs:ro -v "$RUNNER_TEMP:$RUNNER_TEMP" "${fuzz_mounts[@]}" -v "$root:$root" -w "$root" \
  "$SIMPLE_IMAGE" "$@"
