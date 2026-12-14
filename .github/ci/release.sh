#!/usr/bin/env bash
# .github/ci/release.sh OUT: build clubd (simple//apps/club/clubd:clubd) for toolchains//:linux_release on the runner
# (.github/ci/local.buckconfig) and copy it to OUT/clubd with OUT/clubd.sha256 ("<sha256>  clubd"). Run inside the worker image
# (in-image.sh).
set -euo pipefail
out="$1"
mkdir -p "$out"
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple)
gate/tools/buck2 build "${flags[@]}" --show-full-output simple//apps/club/clubd:clubd > "$out/listing"
gate/tools/buck2 kill > /dev/null 2>&1 || true
path="$(awk '$1 == "simple//apps/club/clubd:clubd" { print $2 }' "$out/listing")"
[ -f "$path" ] || { echo "release: no clubd in the build's listing" >&2; exit 1; }
cp "$path" "$out/clubd"
rm -f "$out/listing"
(cd "$out" && sha256sum clubd > clubd.sha256)
cat "$out/clubd.sha256"
