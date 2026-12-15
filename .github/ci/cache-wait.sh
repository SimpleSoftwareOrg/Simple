#!/usr/bin/env bash
# cache-wait.sh MODE: a build job whose first read of the build cache matched no entry waits here for one to appear. Every main
# push's cache job deletes its mode's entry just before saving the new one (45-75 s, cache-room.sh keeps one entry per mode),
# so a job that reads in that gap finds nothing and would build cold. Polls the repository's entries every 15 s for at most
# 150 s; prints found=true|false and waited=SECONDS for $GITHUB_OUTPUT and a metrics notice with the wait.
set -uo pipefail
mode="$1"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
limit="${WAIT_LIMIT:-150}" every="${WAIT_EVERY:-15}"
start=$SECONDS found=false
while :; do
  key="$(gh cache list -R "$repo" --key "bcache-v1-$mode-" --limit 1 --json key --jq '.[0].key // ""' 2> /dev/null || true)"
  if [ -n "$key" ]; then found=true; break; fi
  [ $((SECONDS - start + every)) -le "$limit" ] || break
  sleep "$every"
done
waited=$((SECONDS - start))
echo "::notice title=cache-wait::mode=$mode waited=${waited}s found=$found${key:+ key=$key}" >&2
echo "found=$found"
echo "waited=$waited"
