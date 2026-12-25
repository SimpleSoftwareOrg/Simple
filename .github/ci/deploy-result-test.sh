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
9|result=status sha=@S commit=@C prev=@S active=active
9|result=deployedx sha=@S reason=already_live
9|deployed sha=@S reason=already_live
9|
EOF
[ "$bad" = 0 ] && echo "deploy-result: $n result lines read as expected"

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
