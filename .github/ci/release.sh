#!/usr/bin/env bash
# .github/ci/release.sh OUT: build clubd (simple//apps/club/clubd:clubd) for toolchains//:linux_release on the runner, through the
# job's build cache when CI_CACHE=on (cache.sh wrote .buckconfig.local), else with none (.github/ci/local.buckconfig), and copy it to
# OUT/clubd with OUT/clubd.sha256 ("<sha256>  clubd"). Run inside the worker image (in-image.sh). A build that failed on a download from
# the cache is built again by a fresh daemon, then once more with no cache (as the twin builds), as in test.sh: a bad cache costs time,
# never a release.
set -euo pipefail
out="$1"
mkdir -p "$out"
flags=(--target-platforms toolchains//:linux_release --console simple)
[ "${CI_CACHE:-off}" = on ] || flags=(--config-file .github/ci/local.buckconfig "${flags[@]}")
for try in 1 2 3; do
  status=0
  gate/tools/buck2 build "${flags[@]}" --show-full-output simple//apps/club/clubd:clubd > "$out/listing" 2> "$out/try" || status=$?
  cat "$out/try" >&2
  gate/tools/buck2 kill > /dev/null 2>&1 || true
  if [ "$status" = 0 ] || [ "$try" = 3 ] || ! grep -q -E 'materialize_inputs_failed|Error downloading digest' "$out/try"; then break; fi
  if [ "$try" = 1 ]; then
    echo "release: a download from the build cache failed (exit $status); building again" >&2
  else
    echo "release: a download from the build cache failed again (exit $status); building with no cache" >&2
    [ ! -f .buckconfig.local ] || mv .buckconfig.local .buckconfig.local.off
    flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple)
  fi
done
rm -f "$out/try"
[ "$status" = 0 ] || exit "$status"
path="$(awk '$1 == "simple//apps/club/clubd:clubd" { print $2 }' "$out/listing")"
[ -f "$path" ] || { echo "release: no clubd in the build's listing" >&2; exit 1; }
cp "$path" "$out/clubd"
rm -f "$out/listing"
(cd "$out" && sha256sum clubd > clubd.sha256)
cat "$out/clubd.sha256"
