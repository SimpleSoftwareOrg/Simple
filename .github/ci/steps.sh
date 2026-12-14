#!/usr/bin/env bash
# .github/ci/steps.sh: the nightly's step-mode replay. The tests replay events in group mode (a cheap check per call, a full state pass
# per group, step mode only after a failure); this builds tools/bench/phase3:phase3_new for toolchains//:linux_release with no cache and
# replays the phase3 small club file in step mode (the full state guard on every call), so step mode stays covered on main every night.
# Fails unless the replay prints "result 0" (SAME) and exits 0. Run inside the worker image (in-image.sh).
set -euo pipefail
target=simple//tools/bench/phase3:phase3_new
file=tools/bench/phase3/tests/data/small.raw
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple)
listing="$(gate/tools/buck2 build "${flags[@]}" --show-full-output "$target")"
gate/tools/buck2 kill > /dev/null 2>&1 || true
bin="$(awk -v t="$target" '$1 == t { print $2 }' <<< "$listing")"
[ -x "$bin" ] || { echo "steps: no $target in the build's listing" >&2; exit 1; }
out="$("$bin" replay "$file" steps 1)"
echo "$out"
grep -q -E '^replay steps .* result 0$' <<< "$out" || { echo "steps: the step-mode replay of $file did not report result 0" >&2; exit 1; }
