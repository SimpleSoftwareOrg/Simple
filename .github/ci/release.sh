#!/usr/bin/env bash
# .github/ci/release.sh OUT [APP]: build clubd (simple//apps/club/clubd:clubd) for toolchains//:linux_release on the runner, every action run
# there (.github/ci/local.buckconfig: no build cache), and copy it to OUT/clubd with OUT/clubd.sha256 ("<sha256>  clubd"). Run inside
# the worker image (in-image.sh).
# With APP the same call also builds the club's application as one shared file and the program that loads it, into APP: club.so and club_host, each
# with its .sha256. When they do not build, clubd is built alone and APP stays empty: it is `reproducible` that then stops a merge group.
set -euo pipefail
out="$1" app="${2:-}"
clubd=simple//apps/club/clubd:clubd club_so=simple//apps/club/clubd:club_so club_host=simple//apps/club/host:club_host
mkdir -p "$out"
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple)
build() { "$(dirname "${BASH_SOURCE[0]}")/downloads.sh" build "${flags[@]}" --show-full-output "$@" > "$out/listing"; }
status=0
if [ -z "$app" ]; then
  build "$clubd" || status=$?
else
  rm -rf "$app" && mkdir -p "$app"
  build "$clubd" "$club_so" "$club_host" || {
    echo "release: not all of clubd, club.so and club_host were built: clubd alone" >&2
    build "$clubd" || status=$?
  }
fi
gate/tools/buck2 kill > /dev/null 2>&1 || true
[ "$status" = 0 ] || exit "$status"
place() { awk -v target="$1" '$1 == target { print $2 }' "$out/listing"; }
path="$(place "$clubd")"
[ -f "$path" ] || { echo "release: no clubd in the build's listing" >&2; exit 1; }
cp "$path" "$out/clubd"
if [ -n "$app" ] && [ -f "$(place "$club_so")" ] && [ -f "$(place "$club_host")" ]; then
  cp "$(place "$club_so")" "$app/club.so"
  cp "$(place "$club_host")" "$app/club_host"
  (cd "$app" && sha256sum club.so > club.so.sha256 && sha256sum club_host > club_host.sha256)
  cat "$app/club.so.sha256" "$app/club_host.sha256"
fi
rm -f "$out/listing"
(cd "$out" && sha256sum clubd > clubd.sha256)
cat "$out/clubd.sha256"
