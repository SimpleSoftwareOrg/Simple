#!/usr/bin/env bash
# .github/ci/deploy.sh DIR COMMIT: deploy DIR/clubd, built from COMMIT, to production through the forced command of the deploy key on
# the VM (simple-private deploy/README.md, "Deploy through the forced command"). DIR holds clubd, clubd.sha256 and clubd.sigstore.json
# (the build provenance bundle of the same build). To a VM whose status says pair=on all four files go up as one pair (`pair`, below): clubd and
# those of DIR/app (club_host, club.so and host-now.txt, each with its .sha256 and .sigstore.json). Without DIR/app they are fetched then, from the
# artifact club-app-main of this run, and the job of that name is waited for (`fetch_app`); no job of ci.yml waits for it, so that a signing that
# fails is said here. Such a VM gets nothing else: without them the commit is "not deployable yet", red with an issue, and what runs stays. Any
# other VM gets clubd alone, as ever, and nothing is waited for. The VM checks the sha256 and the provenance again (repo, ci.yml, refs/heads/main,
# COMMIT, hosted runner), rehearses, switches, checks health and the outside systems' pulls, and rolls back on any failure.
# Environment: DEPLOY_KEY (the private key), DEPLOY_KNOWN_HOSTS (the pinned host key), DEPLOY_HOST, DEPLOY_PORT, DEPLOY_USER, GH_TOKEN
# (issues: write), optional MERGED_AT (time of the merge as `date -d` reads it, e.g. @<epoch> or ISO, for the merge -> serving time).
# The VM's exit codes: 0 deployed, 2 bad command, 3 refused, 4 blocked (format change; production untouched), 5 rolled back,
# 6 rolled back but the old binary's pulls were not seen, 7 rolled back and the old binary is unhealthy, 8 busy, 9 no result (the
# connection broke; the deploy goes on). 8 is retried for up to RETRY_SECONDS. An ssh that never reached the VM (connect timeout,
# closed before login: nothing ran there) is tried again after 20, 60, 120, 240 and 180 s (10 min; REACH_WAITS), then reported as
# "deploy: VM unreachable". With AGAIN=yes (the job `deploy` of ci.yml) a VM still unreachable after waits of 20, 40 and 60 s opens no
# issue: the script prints unreachable=true for $GITHUB_OUTPUT and exits 0, and the job `deploy-again` tries the same deploy once more on a
# fresh runner, without AGAIN. It does so only when no `deploy` was sent and main's head is read and is this commit; when the head cannot
# be read, it goes on trying here (620 s of waits in all) and opens the issue itself. When main has a later
# commit by then, that commit's run deploys instead. 9, and any other ssh failure (the deploy may have started), is followed by
# `status` until the VM's last result changes; it is never sent again. 4 opens or updates an issue `deploy:blocked`, 2/3/5/6, no result
# and unreachable `deploy:failed`, 7 `deploy:urgent`. A deploy that ends deployed closes every open `deploy:failed` issue with a
# comment naming it (close_failed, deploy-result.sh). Deployed with page=off or page=open is 10 here: red, no issue closed, `deploy:failed`
# opened or updated; with page=unchecked it is deployed, with a warning on the run and in the summary, and no issue is closed: an open one
# may be about the page.
# The pair: `pair COMMIT <sha256 of the list> <bytes of the list>`; the list says number=how many merges main had with COMMIT, and for each file
# its sha256, its bytes and those of its bundle. sha= in the result is then that of club.so. The VM keeps the newest pair that comes while a
# deploy runs and takes it afterwards by itself; one that a newer pair replaces there ends as result=superseded, 0 here, with nothing to do.
# host_behind=N in a result: the application is live, and the program under it stays N merges behind; that is said with the result.
# 3 with reason=service_not_active is `deploy:urgent`: the club is down, and no deploy brings it back.
# Two jobs may be here at once (ci.yml, `turn`): the later one gets ready on the VM while the earlier one is watched, and takes over then.
# A commit older than main's head (a later push deploys that; asked again after each busy) or than the live one is not deployed. The job log of a public
# repository is public: only the lines that the VM is known to say are printed, through `public`
# (deploy-result.sh), which takes out how a page is wrong and puts one fixed sentence for any other line, an error of ssh too.
set -euo pipefail
dir="$1" commit="$2"
: "${DEPLOY_KEY:?}" "${DEPLOY_KNOWN_HOSTS:?}" "${DEPLOY_HOST:?}" "${DEPLOY_PORT:?}" "${DEPLOY_USER:?}"
retry_seconds="${RETRY_SECONDS:-900}"
again="${AGAIN:-no}"
[ "$again" = yes ] && reach_default="20 40 60 120 200 180" || reach_default="20 60 120 240 180"
read -r -a reach_waits <<< "${REACH_WAITS:-$reach_default}"
reach_total=0
for reach in "${reach_waits[@]}"; do reach_total=$((reach_total + reach)); done
poll_seconds="${POLL_SECONDS:-2700}"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
run_url="${GITHUB_SERVER_URL:-https://github.com}/$repo/actions/runs/${GITHUB_RUN_ID:-0}"
summary="${GITHUB_STEP_SUMMARY:-/dev/null}"
# shellcheck source=deploy-result.sh
. "$(dirname "$0")/deploy-result.sh"
echo "::add-mask::$DEPLOY_HOST"

fail() {
  echo "deploy: $1" >&2
  report "$2" "result=refused sha=${sha:--} commit=$commit reason=$3"
}

later_on_main() { # main's head, when it is a later commit than COMMIT: that push deploys it
  local head
  head="$(gh api "repos/$repo/commits/main" --jq .sha 2> /dev/null || true)"
  [[ "$head" =~ ^[0-9a-f]{40}$ ]] && [ "$head" != "$commit" ] &&
    [ "$(gh api "repos/$repo/compare/$commit...$head" --jq .status 2> /dev/null || true)" = ahead ] && echo "$head"
}

# waiting_changes COMMIT: the changes since COMMIT, the program that runs, in what is part of the program and not of the application. They are
# merged and not live. A list for people: without an answer it says so, and the deploy stays what it is.
waiting_changes() {
  local part
  [[ "$1" =~ ^[0-9a-f]{40}$ ]] || { echo "deploy: no list of the changes that wait: the VM named no commit of its program"; return 0; }
  if ! gh api --paginate "repos/$repo/compare/$1...$commit?per_page=100" --jq '.commits[].sha' > "$work/since" 2> /dev/null; then
    echo "deploy: the list of the changes that wait could not be read"
    return 0
  fi
  for part in lib/drv lib/io lib/rt apps/club/host; do
    gh api "repos/$repo/commits?sha=$commit&path=$part&per_page=100" --jq '.[] | select(.parents | length == 1) | "\(.sha) \(.commit.message | split("\n")[0])"' 2> /dev/null ||
      echo "deploy: $part could not be read" >&2
  done | grep -F -f "$work/since" | sort -u > "$work/waiting" || true
  echo "deploy: merged under the program and not live yet: $(wc -l < "$work/waiting")"
  # the runner obeys `::command` and `##[command]` in a line of the log, and a title is written by anybody
  cut -c1-9,41-160 "$work/waiting" | tr -d '\000-\010\013-\037\177' | sed -e 's/::/: :/g' -e 's/##\[/## [/g' -e 's/^/  /'
}

superseded() { # superseded HEAD: ends the job, nothing to do
  echo "deploy: main is at $1, a later commit than $commit, whose own run deploys it: nothing to do"
  say_summary "superseded: main is at $1"
  exit 0
}

# hand_over WHY TRIES: with AGAIN, after three waits without a connection and before any `deploy` was sent, the job ends and `deploy-again`
# goes on; only when main's head could be read and is this commit, so that no later push's deploy can be in line already. Else it returns.
hand_over() {
  local head
  [ "$again" = yes ] && [ "$sent" = no ] && [ "$2" = 3 ] || return 0
  head="$(gh api "repos/$repo/commits/main" --jq .sha 2> /dev/null || true)"
  if [ "$head" != "$commit" ]; then
    if head="$(later_on_main)"; then echo "deploy: $1" >&2; superseded "$head"; fi
    echo "deploy: main's head could not be read as this commit: no handover, this job goes on trying"
    return 0
  fi
  # Green only once the handover is written; else this job reports the failure itself.
  echo "unreachable=true" 2> /dev/null >> "${GITHUB_OUTPUT:-/dev/full}" && grep -qsx "unreachable=true" "$GITHUB_OUTPUT" ||
    fail "$1, and the handover to deploy-again could not be written" unreachable unreachable
  echo "::warning title=deploy::$1 from this runner; nothing was sent. Not deployed, handed over to the job deploy-again."
  echo "not deployed, handed over" >> "$summary"
  say_summary "the VM is not reachable from this runner" "Nothing was sent. The job \`deploy-again\` tries once more on a fresh runner."
  exit 0
}

say_summary() {
  {
    echo "### Deploy to production"
    echo
    echo "| sha256 | commit | result |"
    echo "|---|---|---|"
    echo "| \`${sha:--}\` | \`$commit\` | \`$1\` |"
    [ -z "${2:-}" ] || { echo; echo "$2"; }
  } >> "$summary"
}

issue() {
  local label="$1" title="$2" line="$3" number body
  body="$(printf '%s\n\n```\n%s\n```\n\nsha256 `%s`, commit %s, run %s\n\n%s' "$title" "$line" "${sha:--}" "$commit" "$run_url" \
    'The log on the VM is named in the result line (`log=`); `status` through the deploy key shows the live binary.')"
  number="$(gh issue list -R "$repo" --label "$label" --state open --limit 1 --json number --jq '.[0].number // empty' 2> /dev/null ||
    true)"
  if [ -n "$number" ]; then
    gh issue comment "$number" -R "$repo" --body "$body" > /dev/null && echo "deploy: commented on issue #$number ($label)"
  else
    gh issue create -R "$repo" --label "$label" --title "$title" --body "$body" > /dev/null && echo "deploy: opened an issue ($label)"
  fi || echo "deploy: could not open or update the $label issue" >&2
}

blocked_why() {
  case "$(field "$1" reason || true):$(field "$1" oneway || true)" in
    format:*) echo "the new clubd refuses the event file's format" ;;
    oneway_change:yes) echo "after the new clubd the old one cannot open the event file (one-way change)" ;;
    oneway_change:*) echo "the rehearsal could not tell whether the old clubd can open the event file after the new one" ;;
    *:*) [ -z "$(field "$1" why || true)" ] || { echo "the rehearsal could not judge the new clubd ($(field "$1" why))"; return; }
      echo "the VM blocked the switch" ;;
  esac
}

report() {
  local code="$1" line note
  note="$(page_note "$2")"
  line="$(public <<< "$2")"
  case "$code" in
    0) if [ "$(field "$2" page || true)" = unchecked ]; then echo "deploy: no deploy:failed issue is closed: the page was not checked"
      else close_failed "$repo" "$line" "$run_url"; fi
      say_summary "$line" "${3:-}"
      exit 0 ;;
    4) issue deploy:blocked "Deploy blocked: $(blocked_why "$line") (production untouched)" "$line" ;;
    unreachable) issue deploy:failed "deploy: VM unreachable" "$line" ;;
    10) echo "::error title=deploy::$note"
      issue deploy:failed "${note^}" "$line"
      say_summary "$line" "$note"
      exit 1 ;;
    3)
      if [ "$(field "$line" reason || true)" = service_not_active ]; then
        issue deploy:urgent "URGENT: the club is down (clubd is not running): a person must look now" "$line"
      else issue deploy:failed "Deploy failed (exit $code)" "$line"; fi ;;
    7) issue deploy:urgent "URGENT: deploy rolled back and the old clubd is not healthy: a person must look now" "$line" ;;
    *) issue deploy:failed "Deploy failed (exit $code)" "$line" ;;
  esac
  say_summary "$line" "exit $code"
  exit 1
}


# attested FILE: FILE is what FILE.sha256 says, and FILE.sigstore.json is one bundle of at most 1 MiB that shows it was built from COMMIT.
attested() {
  local bundle="$1.sigstore.json"
  [ -s "$1" ] && [ -s "$1.sha256" ] && [ -s "$bundle" ] && [ "$(sha256sum "$1" | cut -d' ' -f1)" = "$(cut -d' ' -f1 "$1.sha256")" ] &&
    [ "$(stat -c %s "$bundle")" -le 1048576 ] && [ "$(jq -s 'length' "$bundle")" = 1 ] &&
    gh attestation verify "$1" --bundle "$bundle" --repo "$repo" --signer-workflow "$repo/.github/workflows/ci.yml" \
      --source-ref refs/heads/main --source-digest "$commit" --deny-self-hosted-runners > /dev/null 2>&1
}

# fetch_app: the artifact club-app-main of this run into DIR/app. While the job of that name may still upload it: a look every 15 s, for at most
# APP_SECONDS, and every tenth look whether main has a later commit, which deploys instead. 1: there is none: at three looks after the end of the job, or
# the job is not part of this run a minute from now.
fetch_app() {
  local start=$SECONDS looks=0 over=0 state head
  while :; do
    state="$(gh api --paginate "repos/$repo/actions/runs/${GITHUB_RUN_ID:-0}/jobs?per_page=100" \
      --jq '.jobs[] | select(.name == "club-app-main") | .status' 2> /dev/null)" || state=unread
    if gh run download "${GITHUB_RUN_ID:-0}" -R "$repo" -n club-app-main -D "$dir/app" > /dev/null 2>&1; then return 0; fi
    rm -rf "${dir:?}/app"
    looks=$((looks + 1))
    case "$state" in completed) over=$((over + 1)); [ "$over" -lt 3 ] || return 1 ;; '') [ "$looks" -lt 5 ] || return 1 ;; esac
    [ $((SECONDS - start)) -lt "${APP_SECONDS:-900}" ] || return 1
    [ "$looks" != 1 ] || echo "deploy: waiting for this run's signed club_host and club.so (job club-app-main), at most ${APP_SECONDS:-900} s"
    if [ $((looks % 10)) = 0 ] && head="$(later_on_main)"; then superseded "$head"; fi
    sleep 15
  done
}

# make_list: the list of the pair into $work/list, and the files in its order into `parts`. The merges are counted as promote.sh does.
make_list() {
  local name file number
  git init -q --bare "$work/history"
  number="$(timeout 60 git -C "$work/history" fetch -q --no-tags --filter=tree:0 "${HISTORY:-https://github.com/$repo}" "$commit" >&2 &&
    git -C "$work/history" rev-list --count --first-parent FETCH_HEAD)" || return 1
  echo "number $number" > "$work/list"
  parts=()
  for name in host app reader mark; do
    case "$name" in host) file="$dir/app/club_host" ;; app) file="$dir/app/club.so" ;; reader) file="$dir/clubd" ;; mark) file="$dir/app/host-now.txt" ;; esac
    echo "$name $(sha256sum "$file" | cut -d' ' -f1) $(stat -c %s "$file") $(stat -c %s "$file.sigstore.json")" >> "$work/list"
    parts+=("$file.sigstore.json" "$file")
  done
}

[[ "$commit" =~ ^[0-9a-f]{40}$ ]] || { echo "deploy: commit '$commit' is not 40 hex" >&2; exit 1; }
for file in clubd clubd.sha256 clubd.sigstore.json; do [ -s "$dir/$file" ] || fail "no $file in $dir" 3 "no_artifact"; done
sha="$(cut -d' ' -f1 "$dir/clubd.sha256")"
[[ "$sha" =~ ^[0-9a-f]{64}$ ]] || fail "clubd.sha256 holds no sha256" 3 bad_artifact
[ "$(sha256sum "$dir/clubd" | cut -d' ' -f1)" = "$sha" ] || fail "clubd does not match clubd.sha256" 3 sha_mismatch_local
bytes="$(stat -c %s "$dir/clubd.sigstore.json")"
[ "$bytes" -le 1048576 ] && [ "$(jq -s 'length' "$dir/clubd.sigstore.json")" = 1 ] ||
  fail "the bundle is not one JSON value of at most 1 MiB" 3 bad_bundle
if ! gh attestation verify "$dir/clubd" --bundle "$dir/clubd.sigstore.json" --repo "$repo" \
  --signer-workflow "$repo/.github/workflows/ci.yml" --source-ref refs/heads/main --source-digest "$commit" \
  --deny-self-hosted-runners > /dev/null 2>&1; then
  fail "the provenance bundle does not verify for $commit on refs/heads/main" 3 provenance_failed_local
fi
echo "clubd sha256 $sha, commit $commit, provenance bundle $bytes bytes: verified here"
if head="$(later_on_main)"; then superseded "$head"; fi
sent=no

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
(umask 077 && printf '%s\n' "$DEPLOY_KEY" > "$work/key" && printf '%s\n' "$DEPLOY_KNOWN_HOSTS" > "$work/known_hosts")
ssh_vm() {
  ssh -F /dev/null -i "$work/key" -p "$DEPLOY_PORT" -o UserKnownHostsFile="$work/known_hosts" -o StrictHostKeyChecking=yes \
    -o IdentitiesOnly=yes -o IdentityAgent=none -o BatchMode=yes -o ConnectTimeout=20 -o ServerAliveInterval=30 \
    -o ServerAliveCountMax=10 -o LogLevel=ERROR "$DEPLOY_USER@$DEPLOY_HOST" "$@"
}

# status OUT: the VM's status into OUT, tried a few times when ssh cannot connect.
# not_connected FILE: ssh's stderr in FILE says it never reached the VM's forced command (no connection, or closed before login), so
# nothing ran there and the same command may be sent again.
not_connected() {
  grep -q -E -e '^ssh: (connect to host|Could not resolve hostname)|^kex_exchange_identification|banner exchange' \
    -e '^Connection (closed|reset) by .* port' "$1"
}

# status OUT: the VM's status into OUT. A connection that never reached the VM is tried again after each of reach_waits; then 254
# (the VM is unreachable). It speaks on stderr alone: what wait_result prints is taken as the result line.
status() {
  local wait rc tries=0
  for wait in 0 "${reach_waits[@]}"; do
    [ "$wait" = 0 ] || { echo "deploy: the VM is not reachable; status again in $wait s" >&2; sleep "$wait"; }
    rc=0
    ssh_vm status < /dev/null > "$1" 2> "$work/status.err" || rc=$?
    [ "$rc" = 255 ] && not_connected "$work/status.err" || return "$rc"
    hand_over "the VM is not reachable (status)" "$tries"
    tries=$((tries + 1))
  done
  public < "$work/status.err" >&2
  return 254
}

rc=0
status "$work/before" || rc=$?
[ "$rc" != 254 ] || fail "the VM is not reachable (status, ${#reach_waits[@]} retries over $reach_total s)" unreachable unreachable
[ "$rc" = 0 ] || fail "status before the deploy failed (exit $rc)" 3 status_failed
public < "$work/before"
order="deploy $sha $commit $bytes"
parts=("$dir/clubd.sigstore.json" "$dir/clubd")
if [ "$(field "$(grep '^result=status ' "$work/before" || true)" pair || true)" = on ]; then
  if [ ! -d "$dir/app" ]; then
    fetch_app || echo "deploy: this run has no artifact club-app-main (its job failed, found nothing to sign, or took too long)"
    if head="$(later_on_main)"; then superseded "$head"; fi
  fi
  for file in club_host club.so host-now.txt; do
    for part in "$file" "$file.sha256" "$file.sigstore.json"; do
      [ -s "$dir/app/$part" ] || fail "not deployable yet: no signed $file for $commit; nothing was sent, and what runs stays" 3 no_signed_app
    done
  done
  for file in club_host club.so host-now.txt; do
    attested "$dir/app/$file" || fail "app/$file is not whole, or its provenance bundle does not verify for $commit" 3 provenance_failed_local
  done
  tries=1
  until make_list; do
    [ "$tries" -lt 3 ] || fail "the merges on main could not be counted" 3 number_unknown
    tries=$((tries + 1))
    rm -rf "$work/history"
    sleep 20
  done
  sha="$(sha256sum "$dir/app/club.so" | cut -d' ' -f1)"
  order="pair $commit $(sha256sum "$work/list" | cut -d' ' -f1) $(stat -c %s "$work/list")"
  parts=("$work/list" "${parts[@]}")
  echo "the application goes up as a file of its own: club.so sha256 $sha, $(head -n 1 "$work/list")"
fi
last_before="$(sed -n 's/^last: //p' "$work/before")"
live_commit="$(sed -n 's/^result=status .* commit=\([0-9a-f]\{40\}\) .*/\1/p' "$work/before")"
if [ -n "$live_commit" ] && [ "$live_commit" != "$commit" ] &&
  [ "$(gh api "repos/$repo/compare/$commit...$live_commit" --jq .status 2> /dev/null || true)" = ahead ]; then
  echo "deploy: production runs $live_commit, a later commit than $commit: nothing to do"
  say_summary "superseded: production runs $live_commit"
  exit 0
fi

# wait_result: follows `status` until the VM's last result is a new one for this sha and this commit (another commit may have the same file); prints it. A
# recovery after a reboot or a killed run may name no commit: that counts for this one, since the club may be down.
wait_result() {
  local start=$SECONDS last live
  while [ $((SECONDS - start)) -lt "$poll_seconds" ]; do
    sleep 30
    status "$work/poll" || continue
    last="$(sed -n 's/^last: //p' "$work/poll")"
    if [ -n "$last" ] && [ "$last" != "$last_before" ] && 
      [[ "$last" == *" sha=$sha "* && ( "$last" == *" commit=$commit "* || "$last" != *" commit="* ) ]]; then
      public < "$work/poll" >&2
      printf '%s\n' "$last"
      return 0
    fi
    # a pair that a newer one replaced on the VM leaves no last result there: production runs a later commit in the end
    live="$(sed -n 's/^result=status .* commit=\([0-9a-f]\{40\}\) .*/\1/p' "$work/poll")"
    if [ "${order%% *}" = pair ] && [ -n "$live" ] && [ "$live" != "$commit" ] &&
      [ "$(gh api "repos/$repo/compare/$commit...$live" --jq .status 2> /dev/null || true)" = ahead ]; then
      printf 'result=superseded sha=%s commit=%s reason=newer_commit superseded_by=%s\n' "$sha" "$commit" "$live"
      return 0
    fi
  done
  return 1
}

start=$SECONDS
delay=20
connects=0
while :; do
  rc=0
  cat "${parts[@]}" | ssh_vm "$order" > "$work/out" 2> "$work/err" || rc=$?
  public < "$work/out"
  line="$(grep '^result=' "$work/out" | tail -n 1 || true)"
  if [ "$rc" = 255 ] && not_connected "$work/err"; then
    public < "$work/err" >&2
    hand_over "the VM is not reachable (deploy)" "$connects"
    connects=$((connects + 1))
    [ "$connects" -le "${#reach_waits[@]}" ] || fail "the VM is not reachable (deploy, ${#reach_waits[@]} retries)" unreachable unreachable
    wait="${reach_waits[$((connects - 1))]}"
    echo "deploy: the connection never reached the VM (nothing ran there); again in $wait s"
    sleep "$wait"
    continue
  fi
  sent=yes
  if [ "$rc" = 255 ] || [ "$rc" = 9 ] || [ -z "$line" ]; then
    echo "deploy: no result (exit $rc); the deploy goes on on the VM, following status"
    line="$(wait_result)" || fail "no result within $poll_seconds s" 9 no_result
    rc="$(result_code "$line")"
    public <<< "$line"
  fi
  [ "$rc" = 8 ] && [ $((SECONDS - start + delay)) -le "$retry_seconds" ] || break
  echo "deploy: the VM is busy or not reachable; again in $delay s"
  sleep "$delay"
  delay=$((delay * 2 > 240 ? 240 : delay * 2))
  # Another place may have taken a later commit meanwhile: this one must not go in after it.
  if head="$(later_on_main)"; then superseded "$head"; fi
done
if [ "$rc" = 0 ] && [[ "$line" =~ ^result=superseded\ .*\ superseded_by=([0-9a-f]{40}|-)(\ |$) ]]; then
  by="${BASH_REMATCH[1]/#-/one it does not name}"
  echo "deploy: the VM had a later commit waiting, $by, and takes that one: nothing to do"
  say_summary "superseded on the VM by $by"
  exit 0
fi
if [ "$rc" = 0 ] && [ "$(result_code "$line")" = 10 ]; then
  rc=10
elif [ "$rc" = 0 ] && [ "$(result_code "$line")" != 0 ]; then
  echo "deploy: the VM answered 0 with a result line this job does not read as deployed: counted as a failure"
  rc=9
fi
if [ "$rc" = 0 ]; then
  status "$work/after" && public < "$work/after"
  note=""
  merged="$(date -u -d "${MERGED_AT:-}" +%s 2> /dev/null || true)"
  if [ -n "${MERGED_AT:-}" ] && [[ "$merged" =~ ^[0-9]+$ ]]; then
    now="$(date -u +%s)"
    note="merge -> serving: $((now - merged)) s"
    note="$note (merged $(date -u -d "@$merged" +%Y-%m-%dT%H:%M:%SZ), result $(date -u -d "@$now" +%Y-%m-%dT%H:%M:%SZ))"
    echo "$note"
  fi
  if [ -n "$(host_note "$line")" ]; then
    echo "::notice title=deploy::$(host_note "$line")"
    waiting_changes "$(field "$line" host_commit || true)"
    note="$(host_note "$line")${note:+. $note}"
  fi
  if [ -n "$(page_note "$line")" ]; then
    echo "::warning title=deploy::$(page_note "$line")"
    note="$(page_note "$line")${note:+. $note}"
  fi
  report 0 "$line" "$note"
fi
report "$rc" "${line:-result=refused sha=$sha commit=$commit reason=no_result exit=$rc}"
