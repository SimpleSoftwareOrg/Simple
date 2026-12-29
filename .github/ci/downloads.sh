#!/usr/bin/env bash
# .github/ci/downloads.sh ARG...: gate/tools/buck2 ARG..., run again when it failed because a download did, at most three times in all.
# Buck2 tries a download again by itself, but only for 14 s and over the connection that refused it (29 December 2026: github.com refused
# every stream of one HTTP/2 connection, and a merge group and a draft fell for it). So the daemon ends first: a new one opens a new connection, and
# builds again. Any other failure is a verdict and is not repeated. Tested by downloads-test.sh.
set -uo pipefail
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
for wait in ${DOWNLOAD_WAITS-10 30} end; do
  gate/tools/buck2 "$@" 2>&1 > "$work/out" | tee "$work/err" >&2
  code="${PIPESTATUS[0]}"
  [ "$code" != 0 ] && [ "$wait" != end ] || break
  grep -a 'materialize_inputs_failed' "$work/err" | grep -q -a 'Error performing http_download request' || break
  echo "downloads: a download failed, not the build: again in $wait s over a new connection" >&2
  gate/tools/buck2 kill > /dev/null 2>&1 || true
  sleep "$wait"
done
cat "$work/out"
exit "$code"
