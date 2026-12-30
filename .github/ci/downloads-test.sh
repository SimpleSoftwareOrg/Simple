#!/usr/bin/env bash
# .github/ci/downloads-test.sh: what downloads.sh repeats and what it does not, with a made up Buck2 that fails as the file `script` says,
# one word a call: ok, red (a failed compile), net (a failed download, in Buck2's own words of 29 December 2026), or both.
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail=0
mkdir -p "$work/gate/tools"
cat > "$work/gate/tools/buck2" << 'STUB'
#!/usr/bin/env bash
echo "$*" >> calls
[ "$1" = build ] || exit 0
word="$(head -n 1 script)"
sed -i 1d script
echo "listing of $word"
warn='WARN buck2_http::retries: Retrying a HTTP error after 2 seconds: Error performing http_download request: HTTP: Error sending request'
net='Internal error (stage: materialize_inputs_failed): Error materializing artifact at path `archive.tar.xz`: Error performing http_download request: HTTP: refused stream'
case "$word" in
  ok) echo "$warn" >&2 ;;
  red) printf '%s\nAction failed: made//up:up (c_compile)\n' "$warn" >&2; exit 3 ;;
  net) echo "$net" >&2; exit 3 ;;
  both) printf '%s\nAction failed: made//up:up (c_compile)\n' "$net" >&2; exit 3 ;;
esac
STUB
chmod 755 "$work/gate/tools/buck2"
expect() { # expect WHAT SCRIPT CODE CALLS OUT
  local code=0 out calls
  tr ' ' '\n' <<< "$2" > "$work/script"
  : > "$work/calls"
  out="$(cd "$work" && DOWNLOAD_WAITS="0 0" "$here/downloads.sh" build //made:up 2> err)" || code=$?
  calls="$(cut -d' ' -f1 "$work/calls" | paste -sd' ')"
  if [ "$code $calls $out" = "$3 $4 $5" ]; then echo "downloads-test: $1: ok"; else echo "downloads-test: $1: exit $code, calls '$calls', out '$out'"; fail=1; fi
}
expect "a green build, though a download was tried again inside it, runs once" "ok" 0 "build" "listing of ok"
expect "a red build runs once and stays red" "red ok" 3 "build" "listing of red"
expect "a failed download is tried again in a new daemon, and only the last listing counts" "net ok" 0 "build kill build" "listing of ok"
expect "a download that fails three times is red" "net net net ok" 3 "build kill build kill build" "listing of net"
expect "a red build is not hidden by a failed download beside it" "both red ok" 3 "build kill build" "listing of red"
grep -q 'Action failed: made//up:up' "$work/err" || { echo "downloads-test: the build's own words are lost"; fail=1; }
stray="$(cd "$here" && grep -n 'buck2 build' test.sh fuzz.sh release.sh || true)"
[ -z "$stray" ] || { echo "downloads-test: a build without downloads.sh: $stray"; fail=1; }
exit "$fail"
