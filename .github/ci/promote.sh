#!/usr/bin/env bash
# .github/ci/promote.sh DIR SHA [BEFORE [APP]]: the clubd that main's merge queue built and attested for SHA, into DIR (clubd, clubd.sha256,
# clubd.sigstore.json), for a push of SHA to main to deploy without building again. The merge group's run of ci.yml for SHA must have
# passed `ci green` and `reproducible`; the binary must match its clubd.sha256 and the merge group's provenance bundle must verify for
# this repository, ci.yml, the queue's branch (refs/heads/gh-readonly-queue/main/...), SHA and a hosted runner. Prints found=true when it
# did all that, found=false when there is no such run or artifact (the push then builds clubd itself); fails when a run is there but
# something does not verify. CI_PROMOTE=off (repository variable) always answers found=false. With CI_QUEUE_SELECTS=on (QUEUE_SELECTS here) the merge
# group tested only what differs from its base (way.sh): unless that base is BEFORE, where main stood before the push, or chain.sh finds every entry
# between green, the answer is found=false too, and the push deploys after its own tests of everything. GH_TOKEN with actions: read.
# First it prints turn=0 or turn=1: whether the merges on main up to SHA are even or odd in number, so that two pushes after each other deploy in
# different concurrency groups and the later one gets ready on the VM while the earlier one is watched. When they cannot be counted it is 0.
# With APP, after found=true: the club.so and club_host of the same run (artifact club-app), checked as clubd is, into APP, each with its .sha256.
# With them comes host-now.txt, when that run has it (then mark=true). Prints app=true for all of them, else app=false with the reason and an empty APP. Nothing about these two files ever stops clubd.
# The job promote does not ask for them; the job club-app-main does, after it.
set -euo pipefail
dir="$1" sha="$2" before="${3:-}" app="${4:-}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
[[ "$sha" =~ ^[0-9a-f]{40}$ ]] || { echo "promote: '$sha' is not a commit" >&2; exit 1; }
history="$(mktemp -d)"
git init -q --bare "$history"
merges="$(timeout 60 git -C "$history" fetch -q --no-tags --filter=tree:0 "${HISTORY:-https://github.com/$repo}" "$sha" >&2 &&
  git -C "$history" rev-list --count --first-parent FETCH_HEAD)" || { echo "promote: the merges on main could not be counted: turn 0" >&2; merges=0; }
rm -rf "$history"
echo "turn=$((merges % 2))"
if [ "${CI_PROMOTE:-on}" = off ]; then
  echo "promote: repository variable CI_PROMOTE=off: the push builds clubd itself" >&2
  echo found=false
  exit 0
fi
runs="repos/$repo/actions/workflows/ci.yml/runs?event=merge_group&head_sha=$sha&per_page=20"
read -r id branch < <(gh api "$runs" \
  --jq '[.workflow_runs[] | select(.head_branch | startswith("gh-readonly-queue/main/"))][0] | "\(.id // "") \(.head_branch // "")"' \
  ) || true
if [ -z "${id:-}" ]; then
  echo "promote: no merge group run of $sha: the push builds clubd itself" >&2
  echo found=false
  exit 0
fi
green="$(gh api "repos/$repo/actions/runs/$id/jobs?per_page=100" --paginate \
  --jq '.jobs[] | select(.name == "ci green" or .name == "reproducible") | select(.conclusion == "success") | .name' | sort -u | wc -l)"
[ "$green" = 2 ] || { echo "promote: merge group run $id of $sha has no green 'ci green' and 'reproducible'" >&2; exit 1; }
if [ "${QUEUE_SELECTS:-}" = on ] && ! "$here/chain.sh" "${branch: -40}" "$before"; then
  echo "promote: merge group run $id tested $sha only against ${branch: -40}, which nothing shows to be tested: the push tests and builds everything itself" >&2
  echo found=false
  exit 0
fi
rm -rf "$dir" && mkdir -p "$dir"
if ! gh run download "$id" -R "$repo" -n clubd -D "$dir" > /dev/null 2>&1; then
  echo "promote: merge group run $id has no artifact clubd: the push builds clubd itself" >&2
  echo found=false
  exit 0
fi
for file in clubd clubd.sha256 clubd.sigstore.json; do
  [ -s "$dir/$file" ] || { echo "promote: no $file in run $id's artifact" >&2; exit 1; }
done
want="$(cut -d' ' -f1 "$dir/clubd.sha256")"
[ "$(sha256sum "$dir/clubd" | cut -d' ' -f1)" = "$want" ] || { echo "promote: clubd does not match its sha256" >&2; exit 1; }
gh attestation verify "$dir/clubd" --bundle "$dir/clubd.sigstore.json" --repo "$repo" \
  --signer-workflow "$repo/.github/workflows/ci.yml" --source-ref "refs/heads/$branch" --source-digest "$sha" \
  --deny-self-hosted-runners > /dev/null || { echo "promote: the merge group's provenance does not verify" >&2; exit 1; }
rm -f "$dir/clubd.sigstore.json"
chmod 755 "$dir/clubd"
echo "promote: clubd $want of merge group run $id ($branch), provenance verified" >&2
echo found=true

no_app() { echo "promote: no club.so and club_host for main: $1" >&2; return 1; }
vouched() { # vouched NAME: APP/NAME is the file that merge group run built, by its sha256 and its provenance
  local file
  for file in "$1" "$1.sha256" "$1.sigstore.json"; do
    [ -s "$app/$file" ] || { no_app "no $file in run $id's artifact"; return 1; }
  done
  [ "$(sha256sum "$app/$1" | cut -d' ' -f1)" = "$(cut -d' ' -f1 "$app/$1.sha256")" ] || { no_app "$1 does not match its sha256"; return 1; }
  timeout 60 gh attestation verify "$app/$1" --bundle "$app/$1.sigstore.json" --repo "$repo" \
    --signer-workflow "$repo/.github/workflows/ci.yml" --source-ref "refs/heads/$branch" --source-digest "$sha" \
    --deny-self-hosted-runners > /dev/null || { no_app "the provenance of $1 does not verify"; return 1; }
}
signed() { # the job that signs the files is not one that main waits for, so it may still run: at most 20 times 15 s
  local status _
  for _ in {1..20}; do
    status="$(gh api "repos/$repo/actions/runs/$id/jobs?per_page=100" --paginate --jq '.jobs[] | select(.name == "club-app") | .status')" || return 0
    [ -n "$status" ] && [ "$status" != completed ] || return 0
    sleep 15
  done
}
application() {
  rm -rf "$app" && mkdir -p "$app" || { no_app "no folder for them"; return 1; }
  signed
  timeout 120 gh run download "$id" -R "$repo" -n club-app -D "$app" > /dev/null 2>&1 || { no_app "merge group run $id has no artifact club-app"; return 1; }
  vouched club.so && vouched club_host || return 1
  if compgen -G "$app/host-now.txt*" > /dev/null; then vouched host-now.txt || return 1; fi
  rm -f "$app"/*.sigstore.json
}
if [ -n "$app" ]; then
  if application; then
    echo app=true
    [ ! -e "$app/host-now.txt" ] || echo mark=true
  else
    rm -rf "$app" || true
    echo app=false
  fi
fi
