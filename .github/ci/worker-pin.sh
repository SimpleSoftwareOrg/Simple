#!/usr/bin/env bash
# .github/ci/worker-pin.sh [ROOT]: the image that Simple's builds ask remote workers for (.buckconfig, [rbe] worker_image_digest) is the one that the
# gate pins (gate/.buckconfig). Buck2 reads that key only from the .buckconfig at the root of the build, so Simple names it again; with another value,
# or none, a build would run on workers of another image, or wait for workers that do not exist. Fails unless each file has one such line and both
# are the same. Needs the submodule gate.
set -euo pipefail
root="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
pin() { # pin FILE: the values of the key in its section, one on each line
  awk '/^\[/ { section = $0; sub(/[ \t]+$/, "", section) }
    section == "[rbe]" && /^[ \t]*worker_image_digest[ \t]*=/ { sub(/^[^=]*=[ \t]*/, ""); sub(/[ \t]+$/, ""); print }' "$1"
}
ours="$(pin "$root/.buckconfig")" gates="$(pin "$root/gate/.buckconfig")"
[[ "$gates" =~ ^sha256:[0-9a-f]{64}$ ]] || { echo "worker-pin: gate/.buckconfig does not name one image: '$gates'" >&2; exit 1; }
if [ "$ours" != "$gates" ]; then
  echo "worker-pin: .buckconfig asks for the image '$ours', the gate pins '$gates': write the gate's into [rbe] worker_image_digest of .buckconfig" >&2
  exit 1
fi
echo "worker-pin: $ours"
