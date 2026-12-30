#!/usr/bin/env bash
# .github/ci/deploy-test.sh: deploy.sh against stand-ins of ssh, gh and sleep: what it does when the VM cannot be reached from its runner, with
# and without a second job to come (AGAIN), and that a `deploy` is never sent twice once a connection was made; and that ci.yml's
# `deploy-again` is the same job as `deploy` but for that. And which way the release goes up: as one clubd, byte for byte as ever, until the VM's
# status says pair=on and the run has the two parts; then as a pair. Run by the `checks` job.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/bin" "$work/clubd"
hidden="$(. "$here/deploy-result.sh"; echo "${hidden:-}")"
commit=a29770552d19575902bf51ab45a433e1be0c72fa
later=b39881663e20686013c062bc56b544f2cf1d83ab
echo binary > "$work/clubd/clubd"
(cd "$work/clubd" && sha256sum clubd > clubd.sha256 && echo '{}' > clubd.sigstore.json)
sha="$(cut -d' ' -f1 "$work/clubd/clubd.sha256")"

# ssh: the next word of STEPS says what this connection does; the last one is repeated.
cat > "$work/bin/ssh" << 'SSH'
#!/usr/bin/env bash
command="${*: -1}"
step="$(head -n 1 "$WORK/steps")"
[ "$(wc -l < "$WORK/steps")" = 1 ] || sed -i 1d "$WORK/steps"
echo "$step ${command%% *}" >> "$WORK/connections"
result="sha=$SHA commit=$COMMIT live=$SHA"
case "$step:$command" in
  dark:*) echo "ssh: connect to host vm port 1: Connection timed out" >&2; exit 255 ;;
  up:status) printf 'result=status sha=x commit=- active=active\nlast: none\n' ;;
  done:status) printf 'result=status sha=x commit=- active=active\nlast: result=deployed %s reason=ok watch=ok pulls=ok\n' "$result" ;;
  up:deploy*) cat > "$WORK/stdin"; echo "$command" > "$WORK/command"; echo "result=deployed $result reason=ok watch=ok pulls=ok" ;;
  loud:status) printf 'sudo: unable to resolve host made-up-host: Name or service not known\nresult=status sha=x commit=- active=active\nlast: result=deployed %s reason=already_live page=ok log=/x\n' "$result" ;;
  loud:deploy*) cat > /dev/null; echo "/made/up/helper: line 7: made-up-host: No such file or directory"; echo "Connection closed by 192.0.2.7 port 1022" >&2
    echo "result=deployed $result reason=ok oneway=no watch=ok pulls=ok page=ok why=made-up-host.example log=/x" ;;
  shut:*) echo "Connection closed by 192.0.2.7 port 1022" >&2; exit 255 ;;
  lost:status) echo "Connection closed by 192.0.2.7 port 1022" >&2; exit 1 ;;
  page-*:status) printf 'result=status sha=x commit=- active=active\nlast: result=deployed %s reason=ok watch=ok pulls=ok page=%s log=/x\n' "$result" "${step#page-}" ;;
  page-*:deploy*) cat > /dev/null; page="${step#page-}"
    printf '  the club page in the rehearsal: %s, of the live binary ok\nthe club page after the switch: %s\n' "$page" "$page"
    echo "result=deployed $result reason=ok watch=ok pulls=ok page=$page log=/x"
    [ "$page" = ok ] || echo "WARNING: the club page stands $page (page=$page): it answers without a sign-in, or nobody answers" ;;
  back-*:status) printf 'result=status sha=x commit=- active=active\nlast: result=rolled_back %s reason=health:page_%s page=%s\n' "$result" "${step#back-}" "${step#back-}" ;;
  back-*:deploy*) cat > /dev/null; echo "ROLLBACK: watch:page_${step#back-}"
    echo "result=rolled_back $result reason=watch:page_${step#back-} old_health=ok old_watch=ok pulls=ok page=${step#back-} log=/x"; exit 5 ;;
  busy:deploy*) cat > /dev/null; echo "result=refused $result reason=busy"; exit 8 ;;
  # the VM knows the pair (on-: its status says so), or has it in it and does not take it yet (off-)
  on*:status) printf 'result=status sha=x commit=- active=active held=no pair=on\nlast: none\n' ;;
  off*:status) printf 'result=status sha=x commit=- active=active held=no pair=off\nlast: none\n' ;;
  # the last result is another commit's, which has the same club.so, and a minute later the one of this commit
  same:status) printf 'result=status sha=x commit=- active=active held=no pair=on\nlast: result=deployed sha=%s commit=%s live=x reason=ok watch=ok pulls=ok\n' "$APP" "$LATER" ;;
  mine:status) printf 'result=status sha=x commit=- active=active held=no pair=on\nlast: result=rolled_back sha=%s commit=%s live=x reason=watch:x old_health=ok old_watch=ok pulls=ok\n' "$APP" "$COMMIT" ;;
  # the machine was started again meanwhile: the recovery names no commit
  dead:status) printf 'result=status sha=x commit=- active=inactive held=no pair=on\nlast: result=rolled_back sha=%s live=x reason=interrupted_by_reboot swapped=yes old_health=failed:service_inactive pulls=unchecked\n' "$APP" ;;
  nobody:pair*) cat > /dev/null; echo "result=superseded sha=$APP commit=$COMMIT live=$SHA reason=newer_commit superseded_by=- log=/x" ;;
  later:status) printf 'result=status sha=x commit=%s prev=x active=active held=no pair=on\nlast: result=deployed sha=%064d reason=ok\n' "$LATER" 0 ;;
  *-up:deploy* | *-up:pair*) cat > "$WORK/stdin"; echo "$command" > "$WORK/command"
    [ "${command%% *}" = deploy ] || result="sha=$APP commit=$COMMIT live=$SHA"
    echo "result=deployed $result reason=ok watch=ok pulls=ok" ;;
  on-behind:pair*) cat > "$WORK/stdin"; echo "$command" > "$WORK/command"
    echo "result=deployed sha=$APP commit=$COMMIT live=$SHA reason=ok watch=ok pulls=ok way=attach way_why=host_waits host_behind=41 host_waits=2026-01-02 host_commit=$RUNS log=/x" ;;
  over:pair*) cat > /dev/null; echo "another deploy runs: this one waits on the server and goes in after it, unless a newer one comes"
    echo "result=superseded sha=$APP commit=$COMMIT live=$SHA reason=newer_commit superseded_by=$LATER log=/x" ;;
  down:deploy*) cat > /dev/null; echo "result=refused $result reason=service_not_active log=/x"; exit 3 ;;
  no:deploy*) cat > /dev/null; echo "result=refused $result reason=provenance_failed"; exit 3 ;;
  cut:deploy* | cut:pair*) cat > /dev/null; echo "client_loop: send disconnect: Broken pipe" >&2; exit 255 ;;
  *) echo "unexpected ssh: $step:$command" >&2; exit 1 ;;
esac
SSH
cat > "$work/bin/gh" << 'GH'
#!/usr/bin/env bash
case "$*" in
  "attestation verify"*) ;;
  "api repos/o/r/commits/main"*)
    head="${HEAD_BEFORE:-$COMMIT}"
    [ ! -s "$WORK/connections" ] || head="$HEAD_AFTER"
    [ "$head" != unread ] || exit 1
    echo "$head" ;;
  "api --paginate repos/o/r/compare/$RUNS...$COMMIT"*) [ -z "${NO_LIST:-}" ] || exit 1; printf '%s\n' "$LATER" "$COMMIT" ;;
  "api repos/o/r/commits?sha=$COMMIT&path=lib/io&"*) echo "$LATER The door closes::error::##[error]"; echo "$RUNS An older one" ;;
  "api repos/o/r/commits?sha=$COMMIT&path=lib/rt&"*) echo "$LATER The door closes::error::##[error]" ;;
  "api repos/o/r/commits?sha=$COMMIT&path="*) ;;
  "api repos/o/r/compare/"*) echo ahead ;;
  # club-app-main: JOBS has a word for each look, the status of that job (none: no such job), and `there` when its files are; the last one is repeated
  "api --paginate repos/o/r/actions/runs/77/jobs"*)
    read -r first rest <<< "$(cat "$WORK/jobs")"
    echo "$first" >> "$WORK/looked"
    [ -z "$rest" ] || echo "$rest" > "$WORK/jobs"
    case "$first" in unread) exit 1 ;; none) ;; there) echo completed ;; *) echo "$first" ;; esac ;;
  "run download 77 -R o/r -n club-app-main -D $WORK/clubd/app")
    [ "$(tail -n 1 "$WORK/looked")" = there ] || { mkdir -p "$WORK/clubd/app"; echo half > "$WORK/clubd/app/club.so"; exit 1; }
    cp -r "$WORK/signed" "$WORK/clubd/app" ;;
  "issue list"*) [ -z "${OPEN_ISSUE:-}" ] || echo "$OPEN_ISSUE" ;;
  "issue create"* | "issue comment"*) echo "$*" | sed -n 1p >> "$WORK/issues"; echo "$*" >> "$WORK/public" ;;
  "issue close"*) echo "$3" >> "$WORK/closed"; echo "$*" >> "$WORK/public" ;;
  *) echo "unexpected gh: $*" >&2; exit 1 ;;
esac
GH
printf '#!/bin/sh\necho "$1" >> "$WORK/slept"\n' > "$work/bin/sleep"
cat > "$work/bin/git" << 'GIT'
#!/bin/sh
case "$*" in
  *" fetch "*"$COMMIT") echo >> "$WORK/fetched"; [ "$(wc -l < "$WORK/fetched")" -gt "${FETCH_FAILS:-0}" ] ;;
  *" rev-list --count --first-parent FETCH_HEAD") echo 1234 ;;
  init*) ;;
  *) echo "unexpected git: $*" >&2; exit 1 ;;
esac
GIT
chmod +x "$work"/bin/*
export PATH="$work/bin:$PATH" WORK="$work" SHA="$sha" COMMIT="$commit" GITHUB_REPOSITORY=o/r GITHUB_OUTPUT="$work/output"
export GITHUB_RUN_ID=77 LATER="$later" APP=- RUNS=00000000000000000000000000000000000000aa
export DEPLOY_KEY=k DEPLOY_KNOWN_HOSTS=h DEPLOY_HOST=vm DEPLOY_PORT=1 DEPLOY_USER=u GITHUB_STEP_SUMMARY="$work/summary"

n=0 bad=0
try() { # try NAME AGAIN STEPS WANT: WANT is "exit, deploys that reached the VM, issues, handed over"
  local code=0 got sent
  n=$((n + 1))
  rm -f "$work"/{command,stdin,fetched,looked,connections,issues,slept,output,summary,closed,public}
  touch "$work"/{connections,issues,slept,output,closed,public}
  tr ' ' '\n' <<< "$3" > "$work/steps"
  echo "${JOBS:-none}" > "$work/jobs"
  AGAIN="$2" HEAD_AFTER="${HEAD_AFTER:-$commit}" "$here/deploy.sh" "$work/clubd" "$commit" > "$work/said" 2>&1 || code=$?
  sent="$(grep -c -v -e '^dark ' -e '^shut ' -e ' status$' "$work/connections" || true)"
  got="$code, $sent, $(wc -l < "$work/issues"), $(grep -cx unreachable=true "$work/output" || true)"
  [ "$got" = "$4" ] || { bad=1; echo "deploy-test: $1: expected $4, got $got"; tail -n 5 "$work/said"; }
}
slept() { awk '{ sum += $1 } END { print sum + 0 }' "$work/slept"; }
try "reached and deployed" yes "up" "0, 1, 0, 0"
try "unreachable, a second job comes" yes "dark" "0, 0, 0, 1"
[ "$(slept)" = 120 ] || { bad=1; echo "deploy-test: the first job waited $(slept) s, not 120"; }
[ "$(head -n 1 "$work/summary")" = "not deployed, handed over" ] || { bad=1; echo "deploy-test: the first job's summary does not begin: not deployed, handed over"; }
GITHUB_OUTPUT=/dev/full try "the handover cannot be written" yes "dark" "1, 0, 1, 0"
GITHUB_OUTPUT=/dev/null try "the handover is lost" yes "dark" "1, 0, 1, 0"
GITHUB_OUTPUT='' try "there is nowhere to write the handover" yes "dark" "1, 0, 1, 0"
try "unreachable from the second job too" no "dark" "1, 0, 1, 0"
[ "$(slept)" = 620 ] || { bad=1; echo "deploy-test: the second job waited $(slept) s, not 620"; }
try "the second job reaches it" no "up" "0, 1, 0, 0"
try "reached on the third try" yes "dark dark up" "0, 1, 0, 0"
try "status answers, then no deploy gets through" yes "up dark" "0, 0, 0, 1"
HEAD_AFTER=unread try "unreachable, and main's head cannot be read" yes "dark" "1, 0, 1, 0"
[ "$(slept)" = 620 ] || { bad=1; echo "deploy-test: without a handover the first job waited $(slept) s, not 620"; }
HEAD_AFTER=unread try "no handover, and the VM answers later" yes "dark dark dark dark dark up" "0, 1, 0, 0"
HEAD_BEFORE="$later" try "a push between the handover and the second job" no "up" "0, 0, 0, 0"
[ ! -s "$work/connections" ] || { bad=1; echo "deploy-test: the outdated second job connected to the VM"; }
HEAD_AFTER="$later" try "unreachable, and main has a later commit" yes "dark" "0, 0, 0, 0"
try "busy, then unreachable: a deploy was sent" yes "up busy dark" "1, 1, 1, 0"
HEAD_AFTER="$later" try "busy, then main has a later commit" yes "up busy up" "0, 1, 0, 0"
try "busy, then free" yes "up busy up" "0, 2, 0, 0"
try "the connection breaks during the deploy" yes "up cut up done" "0, 1, 0, 0"
try "the connection breaks, one status does not get through, then the result is good" yes "up cut dark done" "0, 1, 0, 0"
try "the same with a status that never gets through at first" no "up cut dark dark dark dark dark dark dark done" "0, 1, 0, 0"
try "the connection breaks, one status does not get through, then it was taken back" no "up cut dark back-off" "1, 1, 1, 0"
grep -q 'URGENT: deploy rolled back' "$work/issues" || { bad=1; echo "deploy-test: a way back after an unreachable status is not read as one"; }
try "the VM refuses" yes "up no" "1, 1, 1, 0"
cp "$work/issues" "$work/issues.refused"

neutral="the page check failed; the server's own log says why"
page() { # page NAME STEPS WANT CLOSED SAID: with an open deploy:failed issue 91; CLOSED is how many were closed, SAID a line of the log
  OPEN_ISSUE=91 try "$1" no "$2" "$3"
  [ "$(wc -l < "$work/closed")" = "$4" ] || { bad=1; echo "deploy-test: $1: closed $(wc -l < "$work/closed") issues, not $4"; }
  grep -q -e "$5" "$work/said" || { bad=1; echo "deploy-test: $1: the log has no line $5"; tail -n 5 "$work/said"; }
  # the log, the summary and the issues are public: none may say which way the page is wrong, or that it can be reached
  if cat "$work"/{said,summary,public} | grep -Eiw -e 'open|off|away|page_(open|off|away|words|answer)|stands|sign-in|nobody'; then
    bad=1; echo "deploy-test: $1: the lines above are public and say how the page stands"
  fi
}
page "the page is right" "up page-ok" "0, 1, 0, 0" 1 "closed issue #91"
! grep -q -e '^::warning' -e '^::error' "$work/said" || { bad=1; echo "deploy-test: a page that is right gives a warning"; }
page "a deployer without page=" "up" "0, 1, 0, 0" 1 "closed issue #91"
page "the page was not looked at" "up page-unchecked" "0, 1, 0, 0" 0 "^::warning title=deploy::.*page=unchecked"
grep -q 'no deploy:failed issue is closed' "$work/said" || { bad=1; echo "deploy-test: nothing says that the issue is left"; }
grep -q 'page=unchecked' "$work/summary" && grep -q 'not known whether' "$work/summary" || { bad=1; echo "deploy-test: the summary does not say that the page was not looked at"; }
page "the page is away" "up page-off" "1, 1, 1, 0" 0 "^::error title=deploy::.*$neutral"
grep -q "$neutral" "$work/summary" && grep -q "$neutral" "$work/public" && grep -q 'page=failed' "$work/public" ||
  { bad=1; echo "deploy-test: the summary or the issue does not say that the page check failed"; }
cp "$work/public" "$work/public.off"
page "the page is open" "up page-open" "1, 1, 1, 0" 0 "^::error title=deploy::.*$neutral"
cmp -s "$work/public" "$work/public.off" || { bad=1; echo "deploy-test: the issue differs between the two ways a page is wrong"; }
page "the connection breaks, and status says that the page is away" "up cut up page-off" "1, 1, 1, 0" 0 "^::error title=deploy::.*$neutral"
page "taken back for its page" "up back-open" "1, 1, 1, 0" 0 "reason=watch:page_failed .*page=failed"
page "the last deploy was taken back for its page" "back-open page-ok" "0, 1, 0, 0" 1 "reason=health:page_failed"
page "a word this job does not know" "up page-ajar" "1, 1, 1, 0" 0 "page=failed"
! grep -q ajar "$work"/{said,summary,public} || { bad=1; echo "deploy-test: an unknown word about the page is public"; }

# errors of ssh, sudo and bash: one fixed sentence in all that is public, and never a reason for red
quiet() { # quiet NAME
  if cat "$work"/{said,summary,public} | grep -F -e made-up -e /made/up -e 192.0.2 -e sudo -e "Connection closed"; then bad=1; echo "deploy-test: $1: the lines above are public and say more than the known forms"; fi
  grep -q "$hidden" "$work/said" || { bad=1; echo "deploy-test: $1: nothing says that a line was left out"; }
}
try "a good deploy with errors around it" yes "loud loud up" "0, 1, 0, 0"
quiet "a good deploy with errors around it"
grep -q 'result=deployed .* why=? ' "$work/summary" || { bad=1; echo "deploy-test: the summary has no result line"; }
try "the status after a good deploy has an error in it" yes "up up loud" "0, 1, 0, 0"
quiet "the status after a good deploy has an error in it"
[ "$(tail -n 4 "$work/said" | grep -c -e '^result=status sha=x ' -e '^last: result=deployed .* page=ok ')" = 2 ] ||
  { bad=1; echo "deploy-test: the status after a good deploy is not printed"; }
try "closed before the sign-in" no "shut" "1, 0, 1, 0"
quiet "closed before the sign-in"
try "the deploy itself is closed before the sign-in" no "up shut" "1, 0, 1, 0"
quiet "the deploy itself is closed before the sign-in"
try "status fails" no "lost" "1, 0, 1, 0"

# the club is down: a refusal that needs a person now, and no other refusal is that
grep -q 'label deploy:failed ' "$work/issues.refused" && ! grep -q urgent "$work/issues.refused" || { bad=1; echo "deploy-test: a refused deploy is not deploy:failed alone"; }
try "the club is not running" no "up down" "1, 1, 1, 0"
grep -q 'label deploy:urgent --title URGENT: the club is down (clubd is not running): a person must look now' "$work/issues" ||
  { bad=1; echo "deploy-test: a club that is down is not deploy:urgent"; }

# the release in two parts. Until the VM asks for it, what goes up is what always went up: the same words, the same bytes.
as_ever() { # as_ever NAME STEPS
  try "$1" yes "$2" "0, 1, 0, 0"
  [ "$(cat "$work/command" 2> /dev/null)" = "deploy $sha $commit $(stat -c %s "$work/clubd/clubd.sigstore.json")" ] &&
    cat "$work/clubd/clubd.sigstore.json" "$work/clubd/clubd" | cmp -s - "$work/stdin" ||
    { bad=1; echo "deploy-test: $1: not the deploy of one clubd as ever: $(cat "$work/command")"; }
}
as_ever "one clubd, a VM that does not know the pair" "up"
not_yet() { # not_yet NAME: the VM takes pairs and this commit has none that is whole: nothing is sent, and the job is red
  try "$1" yes "on-up" "1, 0, 1, 0"
  grep -q 'label deploy:failed ' "$work/issues" && grep -q "^deploy: not deployable yet: no signed .* for $commit; nothing was sent" "$work/said" &&
    grep -q "reason=no_signed_app" "$work/summary" && [ ! -e "$work/command" ] || { bad=1; echo "deploy-test: $1: not said as that"; }
}
not_yet "one clubd, a VM that takes the pair"
mkdir "$work/clubd/app"
for file in club_host club.so host-now.txt; do
  echo "made-up $file" > "$work/clubd/app/$file"
  (cd "$work/clubd/app" && sha256sum "$file" > "$file.sha256" && printf '{"of":"%s"}\n' "$file" > "$file.sigstore.json")
done
APP="$(cut -d' ' -f1 "$work/clubd/app/club.so.sha256")"
for gone in club.so club.so.sigstore.json club_host.sigstore.json host-now.txt; do
  mv "$work/clubd/app/$gone" "$work/gone"
  not_yet "$gone is not there, a VM that takes the pair"
  as_ever "$gone is not there, a VM that does not know the pair" "up"
  mv "$work/gone" "$work/clubd/app/$gone"
done
as_ever "two parts, a VM that does not know the pair" "up"
as_ever "two parts, a VM that knows the pair and does not take it yet" "off-up"
pairs() { # pairs NAME STEPS WANT
  try "$1" yes "$2" "$3"
  : > "$work/list"
  for part in host:app/club_host app:app/club.so reader:clubd mark:app/host-now.txt; do
    file="$work/clubd/${part#*:}"
    echo "${part%%:*} $(sha256sum "$file" | cut -d' ' -f1) $(stat -c %s "$file") $(stat -c %s "$file.sigstore.json")"
  done | sed '1i number 1234' > "$work/list"
  a="$work/clubd/app"
  [ "$(cat "$work/command" 2> /dev/null)" = "pair $commit $(sha256sum "$work/list" | cut -d' ' -f1) $(stat -c %s "$work/list")" ] &&
    cat "$work/list" "$a/club_host.sigstore.json" "$a/club_host" "$a/club.so.sigstore.json" "$a/club.so" "$work/clubd/clubd.sigstore.json" \
      "$work/clubd/clubd" "$a/host-now.txt.sigstore.json" "$a/host-now.txt" | cmp -s - "$work/stdin" ||
    { bad=1; echo "deploy-test: $1: not the pair: $(cat "$work/command")"; }
}
pairs "two parts, a VM that takes the pair" "on-up" "0, 1, 0, 0"
! grep -q "the host waits" "$work/said" "$work/summary" || { bad=1; echo "deploy-test: a program that is not behind is called waiting"; }
pairs "the application is live, the program under it waits" "on-behind" "0, 1, 0, 0"
grep -q "^::notice title=deploy::live, the host waits: 41 changes$" "$work/said" && grep -q "^live, the host waits: 41 changes" "$work/summary" ||
  { bad=1; echo "deploy-test: nothing says how many changes of the program are not live"; }
grep -qx "deploy: merged under the program and not live yet: 1" "$work/said" && grep -qxF "  ${later:0:9} The door closes: :error: :## [error]" "$work/said" && ! grep -q "An older one" "$work/said" ||
  { bad=1; echo "deploy-test: the changes that wait are not listed, each once and none that is live"; }
NO_LIST=1 pairs "the list of the changes that wait cannot be read" "on-behind" "0, 1, 0, 0"
grep -qx "deploy: the list of the changes that wait could not be read" "$work/said" || { bad=1; echo "deploy-test: nothing says that the list is missing"; }
[ "$(wc -c < "$work/command")" -le 161 ] || { bad=1; echo "deploy-test: the order of a pair is longer than the 160 characters that the VM reads"; }
FETCH_FAILS=2 pairs "the merges are counted at the third try" "on-up" "0, 1, 0, 0"
FETCH_FAILS=3 try "the merges cannot be counted" yes "on-up" "1, 0, 1, 0"
OPEN_ISSUE=91 try "a newer pair took its place on the VM" yes "on over" "0, 1, 0, 0"
[ ! -s "$work/closed" ] && grep -q "superseded on the VM by $later" "$work/summary" || { bad=1; echo "deploy-test: a pair that was replaced closes an issue, or the summary does not say it"; }
try "the connection breaks while the pair waits, and a later commit runs in the end" yes "on cut later" "0, 1, 0, 0"
grep -q "superseded on the VM by $later" "$work/summary" || { bad=1; echo "deploy-test: a pair that was replaced unseen is not read as that"; }
OPEN_ISSUE=91 try "a newer pair took its place, and the VM cannot name it" yes "on nobody" "0, 1, 0, 0"
[ ! -s "$work/closed" ] && grep -q "superseded on the VM by one it does not name" "$work/summary" || { bad=1; echo "deploy-test: a pair that was replaced by one without a name closes an issue, or the summary does not say it"; }
OPEN_ISSUE=91 try "the connection breaks, and another commit with the same club.so ends first" yes "on cut same same mine" "1, 1, 1, 0"
[ ! -s "$work/closed" ] && grep -q "result=rolled_back" "$work/summary" || { bad=1; echo "deploy-test: the result of another commit is taken for this one's"; }
try "the connection breaks, and the recovery after a reboot names no commit" yes "on cut dead" "1, 1, 1, 0"
grep -q 'label deploy:urgent ' "$work/issues" && [ "$(slept)" = 30 ] || { bad=1; echo "deploy-test: a club that is down after a reboot is not urgent at the first look"; }

# the files are signed by another job of the same run: fetched only for a VM that takes the pair, and waited for only then
mv "$work/clubd/app" "$work/signed"
fetched() { # fetched NAME JOBS SECONDS: they come, after that many seconds of waiting
  JOBS="$2" pairs "$1" "on-up" "0, 1, 0, 0"
  [ "$(slept)" = "$3" ] || { bad=1; echo "deploy-test: $1: waited $(slept) s, not $3"; }
  rm -rf "$work/clubd/app"
}
fetched "the files are there" "there" 0
fetched "they are signed a little later" "queued in_progress there" 30
fetched "the jobs cannot be read at first" "unread none there" 30
rm -rf "$work/clubd/app"
missing() { # missing NAME JOBS SECONDS
  JOBS="$2" not_yet "$1"
  [ "$(slept)" = "$3" ] || { bad=1; echo "deploy-test: $1: waited $(slept) s, not $3"; }
  [ ! -e "$work/clubd/app" ] || { bad=1; echo "deploy-test: $1: half of the files are left"; }
}
missing "the signing failed" "in_progress completed" 45
fetched "one download fails after the signing" "completed completed there" 30
rm -rf "$work/clubd/app"
missing "no such job in this run" "none" 60
APP_SECONDS=0 missing "the signing takes too long" "in_progress" 0
JOBS=in_progress as_ever "the files are not signed yet, a VM that does not take the pair" "up"
[ "$(slept)" = 0 ] && [ ! -e "$work/looked" ] || { bad=1; echo "deploy-test: a VM that takes clubd alone waits for the pair"; }
HEAD_AFTER="$later" JOBS=in_progress try "main has a later commit while the signing goes on" yes "on-up" "0, 0, 0, 0"
[ "$(slept)" = 135 ] || { bad=1; echo "deploy-test: an outdated deploy waited $(slept) s for the signing, not 135"; }
HEAD_AFTER="$later" JOBS=there try "main has a later commit when the files are there" yes "on-up" "0, 0, 0, 0"
rm -rf "$work/clubd/app"; mv "$work/signed" "$work/clubd/app"

echo more >> "$work/clubd/app/club.so"
try "club.so is not what its sha256 says" yes "on-up" "1, 0, 1, 0"

python3 - "$here/../workflows/ci.yml" << 'PY' || bad=1
import sys, yaml
jobs = yaml.safe_load(open(sys.argv[1]))["jobs"]
first, again = jobs["deploy"], jobs["deploy-again"]
def plain(job):
    steps = [{k: v for k, v in s.items() if k not in ("id", "name")} for s in job["steps"]]
    for s in steps:
        if "env" in s: s["env"] = {k: v for k, v in s["env"].items() if k != "AGAIN"}
    return {**{k: v for k, v in job.items() if k not in ("if", "needs", "outputs", "steps")}, "steps": steps}
bad = []
if plain(first) != plain(again): bad.append("deploy-again must be the same job as deploy")
if again.get("if") != "needs.deploy.outputs.unreachable == 'true'" or sorted(again.get("needs")) != ["deploy", "promote"]: bad.append("deploy-again must run only when deploy handed over")
users = [name for name, job in jobs.items() if any("AGAIN" in s.get("env", {}) for s in job["steps"])]
if users != ["deploy"]: bad.append(f"only deploy may hand over, not {users}")
# no deploy waits for the job that signs the program and the application: when that one fails, a deploy would be skipped and nobody would hear of it
for name in ("deploy", "deploy-again", "deploy-fallback"):
    needs = jobs[name]["needs"]
    if "club-app-main" in ([needs] if isinstance(needs, str) else needs): bad.append(f"{name} must not need club-app-main: deploy.sh waits for it itself")
    if jobs[name]["permissions"].get("actions") != "read": bad.append(f"{name} must be able to read the files of the run")
for line in bad: print("deploy-test: " + line)
sys.exit(1 if bad else 0)
PY
[ "$bad" = 0 ] || exit 1
echo "deploy-test: $n of $n cases and the job deploy-again ok"
