#!/usr/bin/env bash
# .github/ci/release.sh OUT [APP [PAIR]]: build clubd (simple//apps/club/clubd:clubd) for toolchains//:linux_release on the runner, every action run
# there (.github/ci/local.buckconfig: no build cache), and copy it to OUT/clubd with OUT/clubd.sha256 ("<sha256>  clubd"). Run inside
# the worker image (in-image.sh).
# With APP the same call also builds the club's application as one shared file and the program that loads it, into APP: club.so and club_host, each
# with its .sha256, and apps/club/host/host-now.txt beside them when the repository has it. When they do not build, clubd is built alone and APP holds only `why`, one line that says what to do: it is `reproducible` that
# then stops a merge group with this line.
# PAIR gets file_test, a test that tools/pair runs with the built file. Nobody attests or delivers it.
set -euo pipefail
out="$1" app="${2:-}" pair="${3:-}"
clubd=simple//apps/club/clubd:clubd club_so=simple//apps/club/clubd:club_so club_host=simple//apps/club/host:club_host mark=apps/club/host/host-now.txt
file_test=simple//apps/club/clubd:file_test
mkdir -p "$out"
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple)
build() { "$(dirname "${BASH_SOURCE[0]}")/downloads.sh" build "${flags[@]}" --show-full-output "$@" 2>&1 > "$out/listing" | tee "$out/said" >&2; }
why() { # one line for whoever wrote the change, from what shared_check.sh of the gate said: the static rooms with their files, else its own words
  local said name files rooms=""
  said="$(sed -n 's/.*shared_check: //p' "$out/said" | tr -cd '[:print:]\n' | sort -u)"
  for name in $(sed -n 's/^it has data that stays writable: //p' <<< "$said"); do
    name="${name##*.}" # clang calls a static inside a function FUNCTION.NAME
    files="$(grep -rlE --include='*.c' --exclude-dir=tests "^[[:space:]]*(static |_Thread_local ).*\\b$name\\b" apps lib systems | sort | head -n 3 | paste -sd ' ' || true)"
    rooms+="${rooms:+, }$name (${files:-file not found})"
  done
  if [ -n "$rooms" ]; then
    echo "club.so may hold no memory of its own: move the static room $rooms into the room that is handed in"
  elif [ -n "$said" ]; then
    echo "club.so was refused: $(head -n 1 <<< "$said")"
  else
    echo "club.so or club_host does not build: see the step that builds clubd in the job release"
  fi
}
status=0
if [ -z "$app" ]; then
  build "$clubd" || status=$?
else
  rm -rf "$app" && mkdir -p "$app"
  build "$clubd" "$club_so" "$club_host" ${pair:+"$file_test"} || {
    why > "$app/why"
    echo "release: clubd alone. $(cat "$app/why")" >&2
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
  [ ! -f "$mark" ] || (cp "$mark" "$app/host-now.txt" && cd "$app" && sha256sum host-now.txt | tee host-now.txt.sha256)
  [ -z "$pair" ] || { mkdir -p "$pair" && cp "$(place "$file_test")" "$pair/file_test"; }
  cat "$app/club.so.sha256" "$app/club_host.sha256"
fi
rm -f "$out/listing" "$out/said"
(cd "$out" && sha256sum clubd > clubd.sha256)
cat "$out/clubd.sha256"
