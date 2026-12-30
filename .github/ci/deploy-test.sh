#!/usr/bin/env bash
# .github/ci/deploy-test.sh: deploy.sh against stand-ins of ssh, gh and sleep: what it does when the VM cannot be reached from its runner, with
# and without a second job to come (AGAIN), and that a `deploy` is never sent twice once a connection was made; and that ci.yml's
# `deploy-again` is the same job as `deploy` but for that. Run by the `checks` job.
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
  up:deploy*) cat > /dev/null; echo "result=deployed $result reason=ok watch=ok pulls=ok" ;;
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
  no:deploy*) cat > /dev/null; echo "result=refused $result reason=provenance_failed"; exit 3 ;;
  cut:deploy*) cat > /dev/null; echo "client_loop: send disconnect: Broken pipe" >&2; exit 255 ;;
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
  "api repos/o/r/compare/"*) echo ahead ;;
  "issue list"*) [ -z "${OPEN_ISSUE:-}" ] || echo "$OPEN_ISSUE" ;;
  "issue create"* | "issue comment"*) echo "$*" | sed -n 1p >> "$WORK/issues"; echo "$*" >> "$WORK/public" ;;
  "issue close"*) echo "$3" >> "$WORK/closed"; echo "$*" >> "$WORK/public" ;;
  *) echo "unexpected gh: $*" >&2; exit 1 ;;
esac
GH
printf '#!/bin/sh\necho "$1" >> "$WORK/slept"\n' > "$work/bin/sleep"
chmod +x "$work"/bin/*
export PATH="$work/bin:$PATH" WORK="$work" SHA="$sha" COMMIT="$commit" GITHUB_REPOSITORY=o/r GITHUB_OUTPUT="$work/output"
export DEPLOY_KEY=k DEPLOY_KNOWN_HOSTS=h DEPLOY_HOST=vm DEPLOY_PORT=1 DEPLOY_USER=u GITHUB_STEP_SUMMARY="$work/summary"

n=0 bad=0
try() { # try NAME AGAIN STEPS WANT: WANT is "exit, deploys that reached the VM, issues, handed over"
  local code=0 got sent
  n=$((n + 1))
  rm -f "$work"/{connections,issues,slept,output,summary,closed,public}
  touch "$work"/{connections,issues,slept,output,closed,public}
  tr ' ' '\n' <<< "$3" > "$work/steps"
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
if again.get("if") != "needs.deploy.outputs.unreachable == 'true'" or again.get("needs") != ["promote", "deploy"]: bad.append("deploy-again must run only when deploy handed over")
users = [name for name, job in jobs.items() if any("AGAIN" in s.get("env", {}) for s in job["steps"])]
if users != ["deploy"]: bad.append(f"only deploy may hand over, not {users}")
for line in bad: print("deploy-test: " + line)
sys.exit(1 if bad else 0)
PY
[ "$bad" = 0 ] || exit 1
echo "deploy-test: $n of $n cases and the job deploy-again ok"
