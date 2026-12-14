#!/usr/bin/env bash
# .github/ci/cache-room.sh MODE REF DIR: may the cache job save DIR as the new entry of MODE on REF? The repository's Actions cache must
# stay at most 10 GB (no paid cache storage); this allows the save only when the usage now, less MODE's entries on REF (deleted before
# the save), plus DIR's size stays at most LIMIT bytes (default 9.5 GB). Prints ok=true or ok=false for $GITHUB_OUTPUT and the arithmetic
# on stderr; an API error answers ok=false. GH_TOKEN with actions: read.
set -uo pipefail
mode="$1" ref="$2" dir="$3"
limit="${LIMIT:-9500000000}"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
no() { echo "cache-room: $1: not saving" >&2; echo ok=false; exit 0; }
usage="$(gh api "repos/$repo/actions/cache/usage" --jq '.active_caches_size_in_bytes' 2> /dev/null)" || no "the cache usage could not be read"
old="$(gh cache list -R "$repo" --ref "$ref" --key "bcache-v1-$mode-" --limit 100 --json sizeInBytes --jq 'map(.sizeInBytes) | add // 0' 2> /dev/null)" ||
  no "the entries of $mode could not be listed"
new="$(du -sb "$dir" 2> /dev/null | cut -f1)"
[[ "$usage" =~ ^[0-9]+$ && "$old" =~ ^[0-9]+$ && "$new" =~ ^[0-9]+$ ]] || no "sizes not read (usage '$usage', old '$old', new '$new')"
after=$((usage - old + new))
echo "cache-room: usage $usage - $mode's entries $old + new $new = $after bytes, limit $limit" >&2
[ "$after" -le "$limit" ] || no "$after bytes would exceed $limit"
echo ok=true
