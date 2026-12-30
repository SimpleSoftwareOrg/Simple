#!/usr/bin/env bash
# .github/ci/deploy-result.sh: sourced by deploy.sh (and deploy-result-test.sh). result_code LINE prints the exit code that a result
# line of the VM's forced command (simple-private deploy/vm/clubd-deploy-root) stands for: 0 deployed, 3 refused, 4 blocked,
# 5 rolled back with the old binary healthy and watched, 6 rolled back but the old binary's watch or pulls failed, 7 rolled back and
# the old binary is not healthy, 8 busy, 9 a line it does not understand, 10 deployed but the page is not right. Only a well-formed line counts: an unknown or malformed line
# is 9 (a failure), never 0. superseded (a newer pair took its place on the VM) is 0 with superseded_by=<commit>, or - when the VM cannot name it. The fields are matched as words, so `old_watch=ok` is not read as `watch=ok`.
#   deployed     reason=already_live; or reason=ok with watch=ok and pulls=ok|unchecked (pulls=ok may come with skipped=<a,b>)
#                With page=off (nobody answers on the page's port) or page=open (it answers without a sign-in) that is 10; page=ok,
#                page=unchecked (see page_note) and no page= at all (a deployer or settings without a page) are 0; any other word is 9.
#   refused      reason=busy is 8; any other reason (status_check_failed:<why>, pull_check_unavailable, ...) is 3
#   rolled_back  old_health=ok, old_watch=ok and pulls=ok|unchecked is 5 (any reason, also reason=pulls:status_failed); old_health=ok
#                with old_watch or pulls failed or unknown is 6; old_health failed or unknown, or none (interrupted run), is 7.
#                The older form old_pulls=ok|failed:<why> is read as pulls.

# field LINE KEY: the value of KEY=... in LINE (the first one), or nothing.
field() {
  local word
  for word in $1; do
    case "$word" in "$2="*) printf '%s\n' "${word#"$2"=}"; return 0 ;; esac
  done
  return 1
}

# page_code LINE: what the page of a deployed line makes of it: 0, 10 or 9.
page_code() {
  local page
  page="$(field "$1" page)" || { echo 0; return; }
  case "$page" in ok | unchecked) echo 0 ;; off | open) echo 10 ;; *) echo 9 ;; esac
}

# known_lines: every line the VM's deployer says, as regular expressions; @N a number, @S a sha256, @C a commit, @I the number of a run,
# @T a time, @W a word, @E how a status command ended, @R why a version was refused or taken back. A line it says anew belongs here and in deploy-result-test.sh; until then the job is as green, without its words.
status_words='(yes|no|failed:([0-9]+|box|copy|form))'
reason_words='((health|watch|old_health):[a-z0-9_]+|pulls:(status_failed|no_pull:[a-z0-9_,]+)|status_check_failed:([0-9]+|box|copy|form)|prev_cannot_open:code=[0-9]+|[a-z0-9_]+)'
known_lines() {
  sed -e 's/@N/[0-9]{1,12}/g' -e 's/@S/[0-9a-f]{64}/g' -e 's/@C/([0-9a-f]{40}|unknown|-)/g' -e 's/@I/[0-9]{8}-[0-9]{6}-[0-9]+/g' \
    -e 's/@T/([0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9:]{8}Z|-?[0-9]+)/g' \
    -e 's/@H/([0-9]{1,12}|unknown)/g' -e 's/@W/[a-z0-9_:,]+/g' -e "s/@E/$status_words/g" -e "s/@R/$reason_words/g" << 'EOF'
the page check: see the log on the server
(live binary|clubd\.prev) @S, recorded: (@S|unknown) @C (@T|unknown)
service [a-z]+; event file (present|missing)
interrupted run waiting for recovery: [a-z_]+
last: none
received @N bytes, sha256 matches, commit @C
scripts: clubd-deploy-root @S, sandbox\.sh @S
provenance: built from @C by [A-Za-z0-9_-]+/[A-Za-z0-9_-]+/\.github/workflows/[a-z0-9_-]+\.yml on refs/heads/[a-z0-9_/-]+ \(Sigstore bundle, verified offline\)
provenance: not checked \(PROVENANCE=off\)
configured outside systems:( [a-z0-9_]+)+
rehearsal: live @S against new @S on copies of the live event file, reads [0-9-]{10} to [0-9-]{10}, policy [a-z_]+
  no work image: the copies go into memory
  the live build deleted or replaced blobs of its copy
  reads( [a-z_]+=[a-z0-9_]+)+
  actions (that no rehearsal reads \(reads\.py knows them neither as a read nor as a write\)|new in this binary, not compared): [a-z_.,]+
  oneway=[a-z]+ \(open [a-z]*, after reads [a-z]*\)( unknown because [a-z_]+)?
(  the club page in the rehearsal|the club page before the stop|the club page after the switch): ok
  the binary names no version of JUI's files
  the files of JUI [0-9a-f]{12} are not there or not whole; no page is looked at, so this is only said
status command: [a-z.]+ @E, [a-z.]+ @E; pull check [a-z]+
pull check: (no outside system configured|off \(PULL_CHECK=off\)); pulls unchecked
pull check: status failed on a copy of the live file \(clubd\.prev ([0-9]+|box|copy|form), live ([0-9]+|box|copy|form)\)
pull check by [a-z.]+'s status
pull baseline: gated( [a-z0-9_]+)+; skipped( [a-z0-9_]+)+
pull [a-z0-9_]+ skipped: not healthy before the stop \(last successful pull @T, last failure @T\)
pull [a-z0-9_]+ ok \(last successful pull @T\)
pull [a-z0-9_]+: last_ok_utc -?[0-9]+ is not a time \(negative, or after now \+ 60 s\); not counted
the new binary is safe to switch to; going on
stopped the service at [0-9:]{8}Z
switched: clubd\.prev is @S; started again after @N s
start: the live file is open(, a torn end was cut)?
tools/list 200 after about @N s
health ok; clubd answered again @N s after the stop
watching for @N s \(every @N s\): no restart, clean journal, tools/list unchanged, event file growing
watch ok: the event file grew; pulls @W
another version is in its watch: this one gets ready beside it
takeover: @N in a row, no more: waiting for the end of the watch
takeover: clubd\.prev does not open the file after this version \(code @N\): waiting for the end of the watch
takeover: the watch of @S ends here, its last look was good; the way back stays @S
takeover: not switched \(@R\); the version that runs gets its whole watch now
taken over after @N s of the watch: a newer version comes
unexpected error in a takeover \(exit @N\): rolling back
WARNING: the (service|new binary in the rehearsal) needs more memory than is good for it; the figures are in the log on the server
ROLLBACK: @R
the previous binary cannot open the file the new one left: restored the copy taken at the stop \(new file kept in failed/@I\)
the previous binary cannot open the file the new one left and it was not restored \(archive=[a-z]+\)
unexpected error after the switch \(exit @N\): rolling back
an earlier run was interrupted in phase [a-z_]+ \(new @S, old @S\)
clubd\.prev opens the live data: put back
clubd\.prev does not open the live data \(code @N\): the new binary stays; a person must look
received the pair of commit @C: program @S, application @S, @N merges
way=attach why=same_host: the program that runs stays, only its application is exchanged
way=attach why=host_waits: the program that runs takes this application and stays; the newer program waits
way=stop why=first_app: the program that runs has no application of its own yet
way=stop why=host_needed: the program that runs does not take this application \((version|room|words|other)\)
way=stop why=host_now: the release says that its program must not wait
way=stop why=host_waited: a newer program waited for the morning
another deploy runs: this one waits on the server and goes in after it, unless a newer one comes
its turn
ended while it waited for its turn: it is started again
an earlier run was cut off and is put right: this one begins again
the newer program does not go in: the application is sent to the one that runs
the running program is @N merges behind; a newer one waits since [0-9-]{10}
  the exchange in the rehearsal: asked=@N unanswered=@N pressed=@N lost=@N doubled=@N, held for @H ms, back @H ms, again @H ms
ordered: order @N
exchanged without a stop: requests were held for @H ms
asked from outside during the exchange, every 100 ms: @N of @N without an answer
the program has answered nobody for @N s
WARNING: that is more than @N ms
(the club page after the exchange): ok
BACK: @R: the application before is ordered
the application before serves again, without a stop
the application before cannot read what the new one wrote: the new one stays, nothing is cut
it does not go back by an order: going back by a stop
an earlier run was interrupted after its order \(application @S, before (@S|-)\)
the new application was taken for good before the run was cut off: it stays, not watched to its end
the deploy that waited (cannot go on: given up|could not be started again; the next run or boot does it)
live application @S, before it (@S|-)
still waiting: clubd (has not begun yet|runs and does not listen yet|listens and gave no answer yet|answers, but not with its tools)
  at most @N s more
WATCH_TAKEOVER=@N counts as @N: KEEP_COPIES=@N keeps the copy of clubd\.prev no longer than that
takeover: a stop does not end a watch: waiting for its end
takeover: the application @S does not open the file after this version: waiting for the end of the watch
the version in its watch is gone, or its watch is over: this one begins again
the application that runs was not watched to its end, since a run was cut off: it runs for @N s more before it is a way back
  the way to the order is not root's alone: nothing is ordered there
  it is root's alone again
  the file of the application @S is not whole: it is not ordered
no order helps: going back by a stop
the (previous binary cannot open the file the new one left|new binary changed what the file held at the stop): (cut back to its length at the stop \(what was cut is|restored the copy taken at the stop \(new file) kept in failed/@I\)
the new binary changed what the file held at the stop and it was not restored \(archive=[a-z]+\)
the previous binary could not be tried on the live file \(code @N\): the file stays as it is
what the file held at the stop could not be read again
a blob is damaged that the copy of the stop does not have: it stays as it is
the mark that keeps clubd from starting on this file could not be written
the event file is damaged: clubd is NOT started on it; a person must look \(DEPLOY\.md, An interrupted deploy\)
state/phase could not be read: nothing done
clubd was started after the way back: the data is left alone
clubd\.prev is put back
clubd\.prev does not open the live data \(code @N\)(; a person must look|: the new binary stays)
the version that stayed serves
it is not known whether the version that stayed serves: nothing is cut; a person must look \(DEPLOY\.md, An interrupted deploy\)
the new binary does not serve \([a-z_ ]+\): the way back begins after all
recovered: the old binary serves
recovery: the service is not healthy \(@R\)
unreadable state/phase: set aside
state/phase is @N s old and from this boot: set aside as phase\.stale-@I, not acted on
  the work image is still attached: left for the next run or boot
  the work (image|area of run) [a-z.]*@I is still in use: left alone
EOF
}
hidden="a line that is not public was left out here (an error of the connection or of the server, or a new sentence)"

# result_words LINE: a result line, also after "last: ", with a ? for whatever has another form than the VM's fields. Of
# log= only the name of the file is said.
result_words() {
  local words word form said=""
  read -r -a words <<< "$1"
  for word in "${words[@]}"; do
    case "$word" in log=/*) word="log=${word##*/}" ;; esac
    case "$word" in
      log=*) form='log=([0-9]{8}-[0-9]{6}-[0-9]+-[a-z]+\.log|null)' ;;
      status=*) form="status=$status_words/$status_words" ;;
      reason=* | why=*) form="[a-z]+=$reason_words" ;;
      old_health=* | old_watch=* | pulls=* | old_pulls=*) form='[a-z_]+=([a-z]+|failed:([a-z0-9_]+|no_pull:[a-z0-9_,]+))' ;;
      key=*) form='key=[A-Za-z0-9_]+' ;;
      *=*) form='[a-z_]+=[A-Za-z0-9_,-]*' ;;
      *) form='last:|missing_config|disk_for_copies|disk_for_work|memory_for_work|work_mb_too_small' ;;
    esac
    if ! [[ "$word" =~ ^($form)$ ]]; then [[ "$word" =~ ^([a-z_]+=) ]] && word="${BASH_REMATCH[1]}?" || word="?"; fi
    said="$said${said:+ }$word"
  done
  printf '%s\n' "$said"
}

# public: standard input as strangers may read it: the log, the summary and the issues of this repository are public. Only the lines of
# known_lines and result lines come through; anything else, an error of ssh, sudo or bash above all, is the one sentence `hidden`, once
# for several in a row. It never fails, and nothing is decided on what it prints: result_code reads the line as the VM said it.
public() {
  local line known before=""
  known="$(known_lines | paste -sd '|')" || known=""
  while IFS= read -r line || [ -n "$line" ]; do
    if [[ "$line" =~ ^(last:\ )?result=[a-z_]+(\ |$) ]]; then line="$(result_words "$line")"
    elif ! [[ -n "$known" && "$line" =~ ^($known)$ ]]; then line="$hidden"; fi
    [ "$line" = "$hidden" ] && [ "$before" = "$hidden" ] || printf '%s\n' "$line"
    before="$line"
  done < <(page_words)
  return 0
}

# page_words: standard input without the way the page is wrong: page= is ok, unchecked or failed, a reason about the page is
# page_failed, and a sentence about it that is not ": ok" goes. The words themselves stand in the server's own log.
page_words() {
  sed -E -e '/^(last: )?result=/!{/[Cc]lub page|page check|the page (server )?listens/{/: ok$/!s/.*/the page check: see the log on the server/}}' \
    -e 's/(^|[ (])page=(ok|unchecked)([ ).:]|$)/\1page:\2\3/g; s/page=[^ ):]*/page=failed/g; s/(^|[ (])page:(ok|unchecked)([ ).:]|$)/\1page=\2\3/g' \
    -e 's/page_[a-z_]+/page_failed/g'
}

# host_note LINE: one sentence for a deploy whose application is live while the program under it stays behind, or nothing: a merged change of
# the program looks deployed then and is not.
host_note() {
  local behind
  behind="$(field "$1" host_behind || true)"
  if [[ "$1" = result=deployed\ * && "$behind" =~ ^[1-9][0-9]{0,8}$ ]]; then echo "live, the host waits: $behind changes"; fi
}

# page_note LINE: one sentence for a page= that is not ok, or nothing.
page_note() {
  case "$(field "$1" page || true)" in
    unchecked) echo "deployed, but it is not known whether the page is right (page=unchecked): look at it" ;;
    off | open) echo "deployed, but the page check failed; the server's own log says why" ;;
  esac
}

result_code() {
  local line="$1" result reason sha pulls skipped
  read -r result _ <<< "$line"
  sha="$(field "$line" sha || true)"
  reason="$(field "$line" reason || true)"
  pulls="$(field "$line" pulls || field "$line" old_pulls || true)"
  skipped="$(field "$line" skipped || true)"
  if [ -n "$skipped" ] && { [ "$pulls" != ok ] || ! [[ "$skipped" =~ ^[a-z0-9_]+(,[a-z0-9_]+)*$ ]]; }; then echo 9; return; fi
  case "$result" in
    result=deployed)
      [[ "$sha" =~ ^[0-9a-f]{64}$ ]] || { echo 9; return; }
      if [ "$reason" = already_live ]; then page_code "$line"
      elif [ "$reason" = ok ] && [ "$(field "$line" watch || true)" = ok ] &&
        { [ "$pulls" = ok ] || [ "$pulls" = unchecked ]; }; then page_code "$line"
      else echo 9
      fi ;;
    result=superseded) [[ "$(field "$line" superseded_by || true)" =~ ^([0-9a-f]{40}|-)$ ]] && echo 0 || echo 9 ;;
    result=blocked) [ -n "$reason" ] && echo 4 || echo 9 ;;
    result=refused)
      if [ "$reason" = busy ]; then echo 8
      elif [ -n "$reason" ]; then echo 3
      else echo 9
      fi ;;
    result=rolled_back)
      case "$(field "$line" old_health || true)" in
        ok)
          local watch
          watch="$(field "$line" old_watch || echo ok)"
          if [ "$watch" = ok ] && { [ "$pulls" = ok ] || [ "$pulls" = unchecked ]; }; then echo 5
          else echo 6
          fi ;;
        *) echo 7 ;;
      esac ;;
    *) echo 9 ;;
  esac
}

# close_failed REPO LINE RUN_URL: after a deploy that ended deployed, closes every open issue labelled deploy:failed (an unreachable
# VM, a rollback, no result) with a comment giving the deployed result line and the run; production is fine again, the issue keeps
# the record. deploy:blocked and deploy:urgent are left open for a person. Failures of gh are reported and ignored.
close_failed() {
  local repo="$1" line="$2" run="$3" number body
  body="$(printf 'A later deploy ended deployed, so this failure no longer holds:\n\n```\n%s\n```\n\nrun %s' "$line" "$run")"
  for number in $(gh issue list -R "$repo" --label deploy:failed --state open --limit 20 --json number --jq '.[].number' 2> /dev/null ||
    true); do
    [[ "$number" =~ ^[0-9]+$ ]] || continue
    if gh issue close "$number" -R "$repo" --comment "$body" > /dev/null 2>&1; then echo "deploy: closed issue #$number (deploy:failed)"
    else echo "deploy: could not close issue #$number (deploy:failed)" >&2; fi
  done
}
