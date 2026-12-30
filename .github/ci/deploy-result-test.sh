#!/usr/bin/env bash
# .github/ci/deploy-result-test.sh: the exit code result_code (deploy-result.sh) gives each kind of result line of the VM's forced
# command, old and new forms; an unknown or malformed line must never read as deployed; and close_failed closes each open
# deploy:failed issue (through a stand-in gh) and goes on when gh fails. Run by the `checks` job.
set -euo pipefail
. "$(dirname "$0")/deploy-result.sh"
s=8e8312ce27cdc4f575057457943d8439bb85b66c9e0251be2838bb06bd3dc71b
c=a29770552d19575902bf51ab45a433e1be0c72fa
bad=0 n=0
while IFS='|' read -r want line; do
  [ -n "$want" ] || continue
  n=$((n + 1))
  line="${line//@S/$s}"
  line="${line//@C/$c}"
  got="$(result_code "$line")"
  [ "$got" = "$want" ] || { echo "deploy-result: want $want, got $got: $line"; bad=1; }
done << 'EOF'
0|result=deployed sha=@S commit=@C live=@S reason=already_live log=/var/log/clubd-deploy/x.log
0|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=unchecked log=/x
0|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok log=/x
0|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok skipped=viva,website log=/x
0|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok page=ok log=/x
0|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok page=unchecked memory=warn log=/x
0|result=deployed sha=@S commit=@C live=@S reason=already_live page=ok log=/x
10|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok page=off log=/x
10|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=unchecked page=open log=/x
10|result=deployed sha=@S commit=@C live=@S reason=already_live page=off log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok page=fine log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok page= log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=failed:no_pull:pos page=ok log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=failed:no_pull:pos page=off log=/x
5|result=rolled_back sha=@S commit=@C live=@S reason=health:page_open data=kept archive=ok old_health=ok old_watch=ok pulls=ok page=off log=/x
3|result=refused sha=@S commit=@C live=@S reason=page_answer log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=failed:no_pull:pos log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no pulls=ok log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no old_watch=ok pulls=ok log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok watch=ok pulls=unchecked skipped=pos log=/x
9|result=deployed sha=@S commit=@C live=@S reason=ok watch=ok pulls=ok skipped=Pos;x log=/x
9|result=deployed sha=- commit=@C reason=already_live
9|result=deployed sha=@S commit=@C live=@S reason=something_new log=/x
9|result=deployed
4|result=blocked sha=@S commit=@C live=@S reason=format code=EVHOST_CATALOG log=/x
4|result=blocked sha=@S commit=@C live=@S reason=oneway_change oneway=unknown log=/x
4|result=blocked sha=@S commit=@C live=@S reason=rehearsal why=new_not_ready log=/x
4|result=blocked sha=@S commit=@C live=@S reason=rehearsal why=reads_unanswered log=/x
4|result=blocked sha=@S commit=@C live=@S reason=rehearsal why=live_not_started log=/x
9|result=blocked sha=@S
3|result=refused sha=@S commit=@C live=@S reason=reads_unanswered log=/x
8|result=refused sha=@S commit=@C live=@S reason=busy log=/x
8|result=refused sha=@S commit=@C live=@S reason=busy
3|result=refused sha=@S commit=@C live=@S reason=status_check_failed:2 log=/x
3|result=refused sha=@S commit=@C live=@S reason=status_check_failed:timeout log=/x
3|result=refused sha=@S commit=@C live=@S reason=status_command_lost log=/x
3|result=refused sha=@S commit=@C live=@S reason=pull_check_unavailable status=ok/missing log=/x
3|result=refused sha=@S commit=@C live=@S reason=provenance_failed log=/x
3|result=refused sha=- reason=bad_command
3|result=refused sha=@S reason=no_result_from_helper exit=1
9|result=refused sha=@S
5|result=rolled_back sha=@S commit=- live=@S reason=requested data=kept archive=ok old_health=ok old_watch=ok pulls=unchecked log=/x
5|result=rolled_back sha=@S commit=@C live=@S reason=health data=kept archive=ok old_health=ok old_watch=ok pulls=ok log=/x
5|result=rolled_back sha=@S commit=@C live=@S reason=pulls:status_failed data=kept archive=ok old_health=ok old_watch=ok pulls=ok log=/x
5|result=rolled_back sha=@S commit=@C live=@S reason=pulls:no_pull:pos data=kept archive=ok old_health=ok old_watch=ok pulls=ok skipped=viva log=/x
5|result=rolled_back sha=@S commit=@C live=@S reason=health data=k old_health=ok old_pulls=ok log=/x
6|result=rolled_back sha=@S commit=@C live=@S reason=pulls:status_failed data=kept archive=ok old_health=ok old_watch=ok pulls=failed:status_failed log=/x
6|result=rolled_back sha=@S commit=@C live=@S reason=health data=kept archive=ok old_health=ok old_watch=failed:restart pulls=unchecked log=/x
6|result=rolled_back sha=@S commit=@C live=@S reason=pulls:no_pull:pos data=kept archive=ok old_health=ok old_watch=ok pulls=failed:no_pull:pos,viva log=/x
6|result=rolled_back sha=@S commit=@C live=@S reason=rollback_check_error data=kept old_health=ok old_watch=unknown pulls=unchecked log=/x
6|result=rolled_back sha=@S commit=@C live=@S reason=pulls:no_pull:pos,access,website,viva data=kept archive=ok old_health=ok old_pulls=failed:no_pull:pos,access,website,viva log=/x
6|result=rolled_back sha=@S commit=@C live=@S reason=health old_health=ok log=/x
7|result=rolled_back sha=@S commit=@C live=@S reason=health data=kept archive=ok old_health=failed:no_start pulls=unchecked log=/x
7|result=rolled_back sha=@S commit=@C live=@S reason=rollback_error old_health=unknown log=/x
7|result=rolled_back sha=@S live=@S reason=interrupted_run why=x log=/x
0|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=unchecked page=ok watched=184 taken_over_by=@C log=/x
0|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok page=ok took_over=@S log=/x
0|result=deployed sha=@S commit=@C live=@S reason=already_live watch=running log=/x
5|result=rolled_back sha=@S commit=@C live=@S reason=watch:restart took_over=@S data=kept archive=ok old_health=ok old_watch=ok pulls=ok log=/x
0|result=deployed sha=@S commit=@C live=@S reason=ok oneway=no way=attach way_why=host_waits in_a_row=12 host_behind=41 host_waits=2026-01-02 held_ms=52 watch=ok pulls=ok page=ok log=/x
0|result=superseded sha=@S commit=@C live=@S reason=newer_commit superseded_by=@C log=/x
0|result=superseded sha=@S commit=@C live=@S reason=newer_commit superseded_by=- log=/x
9|result=superseded sha=@S commit=@C live=@S reason=newer_commit log=/x
9|result=status sha=@S commit=@C prev=@S active=active
9|result=deployedx sha=@S reason=already_live
9|deployed sha=@S reason=already_live
9|
EOF
[ "$bad" = 0 ] && echo "deploy-result: $n result lines read as expected"

# public: every line the VM's deployer can say in an ordinary run comes through as it is, but of log= only
# the name of the file; about the page only that it is ok
said="$(sed -e "s/@S/$s/g" -e "s/@C/$c/g" << 'EOF'
live binary @S, recorded: @S @C 2026-01-02T03:04:05Z
clubd.prev @S, recorded: unknown unknown unknown
service active; event file present
interrupted run waiting for recovery: none
last: none
last: result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok page=ok log=/x/20260102-030405-678-deploy.log
last: result=rolled_back sha=@S live=@S reason=interrupted_by_reboot swapped=yes unverified=yes why=prev_cannot_open:code=20
result=status sha=@S commit=@C prev=@S active=active held=no
result=status sha=@S commit=@C prev=@S active=active
received 7860856 bytes, sha256 matches, commit @C
scripts: clubd-deploy-root @S, sandbox.sh @S
provenance: built from @C by SimpleSoftwareOrg/Simple/.github/workflows/ci.yml on refs/heads/main (Sigstore bundle, verified offline)
provenance: not checked (PROVENANCE=off)
configured outside systems: pos access website viva
configured outside systems: none
rehearsal: live @S against new @S on copies of the live event file, reads 2026-01-02 to 2026-03-04, policy regressions
  no work image: the copies go into memory
  the live build deleted or replaced blobs of its copy
  reads calls=812 equal=811 changed=1 strict_changed=0 regressed=0 removed=0 live_errors=24 verdict=pass policy=regressions
  actions that no rehearsal reads (reads.py knows them neither as a read nor as a write): calendar.content,inbox.get
  actions new in this binary, not compared: calendar.content
another version is in its watch: this one gets ready beside it
takeover: 3 in a row, no more: waiting for the end of the watch
takeover: clubd.prev does not open the file after this version (code 20): waiting for the end of the watch
takeover: the watch of @S ends here, its last look was good; the way back stays @S
takeover: not switched (held); the version that runs gets its whole watch now
taken over after 184 s of the watch: a newer version comes
unexpected error in a takeover (exit 1): rolling back
result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=unchecked page=ok watched=184 taken_over_by=@C log=20260102-030405-678-deploy.log
result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok page=ok took_over=@S log=20260102-030405-678-deploy.log
  oneway=no (open no, after reads no)
  oneway=unknown (open no, after reads unknown) unknown because reads_unanswered
  the club page in the rehearsal: ok
  the binary names no version of JUI's files
  the files of JUI 0123456789ab are not there or not whole; no page is looked at, so this is only said
status command: live yes, new yes; pull check on
status command: live no, new failed:124; pull check unchecked
pull check: no outside system configured; pulls unchecked
pull check: off (PULL_CHECK=off); pulls unchecked
pull check: status failed on a copy of the live file (clubd.prev 0, live 2)
pull check by clubd.prev's status
pull baseline: gated pos access; skipped website viva
pull baseline: gated pos access website viva; skipped none
pull viva skipped: not healthy before the stop (last successful pull 0, last failure 2026-01-02T03:04:05Z)
pull viva ok (last successful pull 2026-01-02T03:04:05Z)
pull viva: last_ok_utc -5 is not a time (negative, or after now + 60 s); not counted
the new binary is safe to switch to; going on
the club page before the stop: ok
stopped the service at 03:04:05Z
switched: clubd.prev is @S; started again after 2 s
start: the live file is open
start: the live file is open, a torn end was cut
tools/list 200 after about 1 s
health ok; clubd answered again 3 s after the stop
the club page after the switch: ok
watching for 60 s (every 5 s): no restart, clean journal, tools/list unchanged, event file growing
watch ok: the event file grew; pulls ok
watch ok: the event file grew; pulls unchecked
WARNING: the service needs more memory than is good for it; the figures are in the log on the server
WARNING: the new binary in the rehearsal needs more memory than is good for it; the figures are in the log on the server
result=deployed sha=@S commit=@C live=@S reason=ok oneway=no watch=ok pulls=ok skipped=viva,website page=unchecked memory=warn log=/x/20260102-030405-678-deploy.log
result=refused sha=@S commit=@C reason=held
result=refused sha=@S commit=@C live=@S reason=config missing_config log=/x/20260102-030405-678-deploy.log
result=refused sha=@S commit=@C live=@S reason=config key=PULL_SYSTEMS log=/x/20260102-030405-678-deploy.log
result=refused sha=@S commit=@C live=@S reason=pull_check_unavailable status=yes/failed:form log=/x/20260102-030405-678-deploy.log
result=blocked sha=@S commit=@C live=@S reason=format code=EVHOST_CATALOG log=/x/20260102-030405-678-deploy.log
result=refused sha=@S commit=@C live=@S reason=status_check_failed:124 log=/x/20260102-030405-678-deploy.log
result=refused sha=@S commit=@C live=@S reason=ui_files version=0123456789ab log=/x/20260102-030405-678-deploy.log
result=refused sha=@S commit=@C live=@S reason=disk disk_for_copies log=/x/20260102-030405-678-deploy.log
result=refused sha=@S commit=@C live=- reason=busy log=/dev/null
result=rolled_back sha=@S commit=@C live=@S reason=pulls:no_pull:pos,viva data=kept archive=ok old_health=ok old_watch=ok pulls=failed:no_pull:pos log=/x/20260102-030405-678-deploy.log
result=rolled_back sha=@S commit=@C live=@S reason=pulls:status_failed data=restored archive=ok old_health=ok old_watch=ok pulls=failed:status_failed log=/x/20260102-030405-678-deploy.log
result=rolled_back sha=@S commit=@C live=@S reason=health:get_not_405 data=kept archive=ok old_health=ok old_watch=failed:event_file_stalled pulls=unchecked log=/x/20260102-030405-678-deploy.log
result=rolled_back sha=@S commit=- live=@S reason=requested data=kept archive=ok old_health=failed:no_start_line pulls=unchecked log=/x/20260102-030405-678-rollback.log
result=rolled_back sha=@S commit=@C live=@S reason=interrupted_run why=old_health:service_failed log=/x/20260102-030405-678-deploy.log
ROLLBACK: watch:event_file_stalled
ROLLBACK: internal_error
ROLLBACK: pulls:no_pull:pos,viva
the previous binary cannot open the file the new one left: restored the copy taken at the stop (new file kept in failed/20260102-030405-678)
the previous binary cannot open the file the new one left and it was not restored (archive=failed)
unexpected error after the switch (exit 1): rolling back
an earlier run was interrupted in phase switched (new @S, old @S)
clubd.prev opens the live data: put back
clubd.prev does not open the live data (code 21): the new binary stays; a person must look
recovered: the old binary serves
recovery: the service is not healthy (old_health:no_start_line)
unreadable state/phase: set aside
state/phase is 9001 s old and from this boot: set aside as phase.stale-20260102-030405-678, not acted on
received the pair of commit @C: program @S, application @S, 1234 merges
way=attach why=same_host: the program that runs stays, only its application is exchanged
way=attach why=host_waits: the program that runs takes this application and stays; the newer program waits
way=stop why=first_app: the program that runs has no application of its own yet
way=stop why=host_needed: the program that runs does not take this application (version)
way=stop why=host_now: the release says that its program must not wait
way=stop why=host_waited: a newer program waited for the morning
another deploy runs: this one waits on the server and goes in after it, unless a newer one comes
its turn
ended while it waited for its turn: it is started again
an earlier run was cut off and is put right: this one begins again
the newer program does not go in: the application is sent to the one that runs
the running program is 41 merges behind; a newer one waits since 2026-01-02
  the exchange in the rehearsal: asked=812 unanswered=0 pressed=60 lost=0 doubled=0, held for 52 ms, back 48 ms, again unknown ms
asked from outside during the exchange, every 100 ms: 0 of 26 without an answer
the program has answered nobody for 21 s
still waiting: clubd answers, but not with its tools
  at most 90 s more
WATCH_TAKEOVER=9 counts as 4: KEEP_COPIES=5 keeps the copy of clubd.prev no longer than that
takeover: a stop does not end a watch: waiting for its end
takeover: the application @S does not open the file after this version: waiting for the end of the watch
the version in its watch is gone, or its watch is over: this one begins again
ordered: order 7
exchanged without a stop: requests were held for 52 ms
exchanged without a stop: requests were held for unknown ms
WARNING: that is more than 250 ms
the club page after the exchange: ok
BACK: health:tools_list_changed: the application before is ordered
the application before serves again, without a stop
the application before cannot read what the new one wrote: the new one stays, nothing is cut
it does not go back by an order: going back by a stop
the application that runs was not watched to its end, since a run was cut off: it runs for 412 s more before it is a way back
  the way to the order is not root's alone: nothing is ordered there
  it is root's alone again
  the file of the application @S is not whole: it is not ordered
no order helps: going back by a stop
the previous binary cannot open the file the new one left: cut back to its length at the stop (what was cut is kept in failed/20260102-030405-678)
the new binary changed what the file held at the stop: restored the copy taken at the stop (new file kept in failed/20260102-030405-678)
the new binary changed what the file held at the stop and it was not restored (archive=none)
the previous binary could not be tried on the live file (code 36): the file stays as it is
what the file held at the stop could not be read again
a blob is damaged that the copy of the stop does not have: it stays as it is
the mark that keeps clubd from starting on this file could not be written
the event file is damaged: clubd is NOT started on it; a person must look (DEPLOY.md, An interrupted deploy)
state/phase could not be read: nothing done
clubd was started after the way back: the data is left alone
clubd.prev is put back
clubd.prev does not open the live data (code 20); a person must look
clubd.prev does not open the live data (code 20): the new binary stays
the version that stayed serves
it is not known whether the version that stayed serves: nothing is cut; a person must look (DEPLOY.md, An interrupted deploy)
the new binary does not serve (no_answer): the way back begins after all
an earlier run was interrupted after its order (application @S, before @S)
the new application was taken for good before the run was cut off: it stays, not watched to its end
the deploy that waited cannot go on: given up
the deploy that waited could not be started again; the next run or boot does it
live application @S, before it -
result=status sha=@S commit=@C prev=@S active=active held=no pair=on app=@S
result=refused sha=@S commit=@C live=@S reason=app_refused takes_not=room log=/x/20260102-030405-678-pair.log
result=superseded sha=@S commit=@C live=@S reason=newer_commit superseded_by=@C log=/x/20260102-030405-678-pair.log
result=deployed sha=@S commit=@C live=@S reason=ok oneway=no way=attach way_why=host_waits in_a_row=12 host_behind=41 host_waits=2026-01-02 held_ms=52 watch=ok pulls=ok page=ok log=/x/20260102-030405-678-pair.log
  the work image is still attached: left for the next run or boot
  the work image work.20260102-030405-678 is still in use: left alone
  the work area of run 20260102-030405-678 is still in use: left alone
EOF
)"
if ! diff <(sed 's#log=/x/#log=#; s#log=/dev/null#log=null#' <<< "$said") <(public <<< "$said"); then echo "deploy-result: a known line of the VM does not come through (< is what it said)"; bad=1; fi

# any other line, an error of ssh, sudo or bash above all, becomes one fixed sentence; in a result line only the word that does not fit goes
while IFS= read -r line; do
  [ "$(public <<< "$line")" = "$hidden" ] || { echo "deploy-result: public: $(public <<< "$line")"; bad=1; }
done << 'EOF'
sudo: unable to resolve host made-up-host: Name or service not known
/made/up/helper: line 12: /made/up/file: No such file or directory
bash: line 1: made-up-host: command not found
way=stop why=host_now: made up host
way=attach why=host_now: the release says that its program must not wait
Connection closed by 192.0.2.7 port 1022
Connection closed by 2001:db8::7 port 1022
ssh: connect to host made-up-host.example port 1022: Connection refused
client_loop: send disconnect: Broken pipe
the club page made-up-host: ok
service active; event file present on made-up-host
ROLLBACK: 2001:db8::7
ROLLBACK: made-up-host:22
status command: live made-up-host, new 2001:db8::7; pull check on
recovery: the service is not healthy (2001:db8::7)
last: sudo: made-up-host
::error title=x::made-up-host
result=
EOF
[ "$(printf 'sudo: a\nsudo: b\nhealth ok; clubd answered again 3 s after the stop\nsudo: c' | public)" = "$hidden
health ok; clubd answered again 3 s after the stop
$hidden" ] || { echo "deploy-result: public: errors one after the other are not one sentence"; bad=1; }
[ "$(public <<< "last: result=deployed sha=$s reason=ok why=made-up.example 192.0.2.7 * new=1 page=ok log=/x/20260102-030405-678-deploy.log")" = \
  "last: result=deployed sha=$s reason=ok why=? ? ? new=1 page=ok log=20260102-030405-678-deploy.log" ] || { echo "deploy-result: public: a result line with a foreign word"; bad=1; }
while read -r word want; do # a value in a result line that the VM never writes
  got="$(public <<< "result=refused sha=$s $word commit=$c")"
  [ "$got" = "result=refused sha=$s $want commit=$c" ] || { echo "deploy-result: public: $word gives: $got"; bad=1; }
done << 'EOF'
log=/made/up/made-up-host.log log=?
log=/x/20260102-030405-678-made.up.example.log log=?
log=/x/20260102-030405-678-deploy.log/made-up-host log=?
status=/made/up/file status=?
status=made-up-host/yes status=?
status=yes/failed:192.0.2.7 status=?
status=yes/no/yes status=?
status=no/failed:124 status=no/failed:124
status=failed:copy/failed:box status=failed:copy/failed:box
reason=2001:db8::7 reason=?
reason=made-up-host:22 reason=?
reason=made-up-host reason=?
reason=health:made:up reason=?
reason=pulls:no_pull:made-up-host reason=?
reason=something_new reason=something_new
key=2001:db8::7 key=?
key=/made/up/file key=?
key=made-up-host key=?
key=PULL_CHECK key=PULL_CHECK
why=2001:db8::7 why=?
old_health=2001:db8::7 old_health=?
pulls=failed:2001:db8::7 pulls=?
madeuphost ?
EOF
[ "$(printf '\377\001 made-up-host' | public)" = "$hidden" ] && [ -z "$(public < /dev/null)" ] || { echo "deploy-result: public: bytes that are no text, or nothing"; bad=1; }
[ "$bad" = 0 ] && echo "deploy-result: public lets the known lines through and no other"

calls="$(mktemp)"
trap 'rm -f "$calls"' EXIT
gh() {
  printf '%s\n' "$*" >> "$calls"
  case "$1 $2" in
    "issue list") printf '91\n93\n' ;;
    "issue close") [ "$3" != 93 ] ;;
  esac
}
said="$(close_failed o/r "result=deployed sha=$s reason=ok" https://run 2> /dev/null)"
closes="$(grep -c '^issue close' "$calls" || true)"
listed="$(grep -c -e '^issue list -R o/r --label deploy:failed --state open' "$calls" || true)"
if [ "$closes" != 2 ] || [ "$listed" != 1 ] || [ "$said" != "deploy: closed issue #91 (deploy:failed)" ] ||
  ! grep -q -e "^issue close 91 -R o/r --comment A later deploy ended deployed" "$calls"; then
  echo "deploy-result: close_failed: $closes closes, $listed lists, said '$said'"; bad=1
fi
gh() { return 1; }
close_failed o/r "result=deployed" https://run > /dev/null 2>&1 || { echo "deploy-result: close_failed failed when gh fails"; bad=1; }
[ "$bad" = 0 ] && echo "deploy-result: close_failed closes each open deploy:failed issue"
exit "$bad"
