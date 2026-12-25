#!/usr/bin/env bash
# .github/ci/deploy-result.sh: sourced by deploy.sh (and deploy-result-test.sh). result_code LINE prints the exit code that a result
# line of the VM's forced command (simple-private deploy/vm/clubd-deploy-root) stands for: 0 deployed, 3 refused, 4 blocked,
# 5 rolled back with the old binary healthy and watched, 6 rolled back but the old binary's watch or pulls failed, 7 rolled back and
# the old binary is not healthy, 8 busy, 9 a line it does not understand, 10 deployed but the page is not right. Only a well-formed line counts: an unknown or malformed line
# is 9 (a failure), never 0. The fields are matched as words, so `old_watch=ok` is not read as `watch=ok`.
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

# public: standard input as strangers may read it. The log, the summary and the issues of this repository are public, so none of them
# says which way the page is wrong: page= is ok, unchecked or failed, a reason about the page is page_failed, and a sentence about it
# that is not ": ok" goes. The words themselves stand in the server's own log, which the result line names.
public() {
  sed -E -e '/^(last: )?result=/!{/[Cc]lub page|page check|the page (server )?listens/{/: ok$/!s/.*/the page check: see the log on the server/}}' \
    -e 's/(^|[ (])page=(ok|unchecked)([ ).:]|$)/\1page:\2\3/g; s/page=[^ ):]*/page=failed/g; s/(^|[ (])page:(ok|unchecked)([ ).:]|$)/\1page=\2\3/g' \
    -e 's/page_[a-z_]+/page_failed/g'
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
