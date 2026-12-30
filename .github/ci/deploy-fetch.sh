#!/usr/bin/env bash
# .github/ci/deploy-fetch.sh DIR: the release of main's newest push run of ci.yml that has one, into DIR (clubd, clubd.sha256,
# clubd.sigstore.json, the provenance bundle for main; and DIR/app, when the run has club-app-main); prints COMMIT=<its commit> for $GITHUB_ENV. A run has one when its job `promote`
# took the merge queue's clubd (artifact `clubd-main`) or, failing that, when it built clubd itself and its `ci green` and `reproducible`
# succeeded (artifact `clubd`). GH_TOKEN with actions: read. Fails when no such run is found among the newest 30.
set -euo pipefail
dir="$1"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
mkdir -p "$dir"
while read -r id sha; do
  rm -rf "${dir:?}"/*
  if ! gh run download "$id" -R "$repo" -n clubd-main -D "$dir" > /dev/null 2>&1; then
    green="$(gh api "repos/$repo/actions/runs/$id/jobs?per_page=100" --paginate \
      --jq '.jobs[] | select(.name == "ci green" or .name == "reproducible") | select(.conclusion == "success") | .name' | sort -u | wc -l)"
    [ "$green" = 2 ] || continue
    gh run download "$id" -R "$repo" -n clubd -D "$dir" > /dev/null 2>&1 || continue
  fi
  [ -s "$dir/clubd.sigstore.json" ] || continue
  gh run download "$id" -R "$repo" -n club-app-main -D "$dir/app" > /dev/null 2>&1 || rm -rf "${dir:?}/app"
  echo "deploy-fetch: run $id, commit $sha, $(cat "$dir/clubd.sha256")" >&2
  echo "COMMIT=$sha"
  exit 0
done < <(gh api "repos/$repo/actions/workflows/ci.yml/runs?branch=main&event=push&per_page=30" \
  --jq '.workflow_runs[] | "\(.id) \(.head_sha)"')
echo "deploy-fetch: no green push run of main with an attested clubd among the newest 30" >&2
exit 1
