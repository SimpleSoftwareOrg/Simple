#!/usr/bin/env bash
# .github/ci/worker-pin-test.sh: worker-pin.sh on trees of two files: the same image passes; another one, none, two, one in another section or a gate
# without one are refused.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$work/gate"
a="sha256:$(printf 'a%.0s' {1..64})" b="sha256:$(printf 'b%.0s' {1..64})" fail=0
try() { # try EXIT NAME OURS GATES: the two files, with \n for the end of a line
  local code=0
  printf '%b' "$3" > "$work/.buckconfig"
  printf '%b' "$4" > "$work/gate/.buckconfig"
  "$here/worker-pin.sh" "$work" > "$work/said" 2>&1 || code=$?
  [ "$code" = "$1" ] || { echo "worker-pin-test: $2: exit $code, not $1: $(cat "$work/said")" >&2; fail=1; }
}
gate="[build]\nx = y\n[rbe]\n  worker_image_digest = $a\n[http]\n"
try 0 "the same image" "[rbe]\nworker_image_digest=$a\n" "$gate"
try 1 "another image" "[rbe]\n  worker_image_digest = $b\n" "$gate"
try 1 "no image" "[build]\nx = y\n" "$gate"
try 1 "two images" "[rbe]\n  worker_image_digest = $a\n  worker_image_digest = $b\n" "$gate"
try 1 "an image in a comment" "[rbe]\n# worker_image_digest = $a\n" "$gate"
try 1 "an image in another section" "[build]\n  worker_image_digest = $a\n" "$gate"
try 1 "a gate without an image" "[build]\nx = y\n" "[build]\nx = y\n"
try 1 "a gate with a name for an image" "[rbe]\nworker_image_digest = latest\n" "[rbe]\nworker_image_digest = latest\n"
[ "$fail" = 0 ] && echo "worker-pin-test: 8 cases"
exit "$fail"
