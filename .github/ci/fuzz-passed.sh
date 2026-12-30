#!/usr/bin/env bash
# .github/ci/fuzz-passed.sh: list of fuzz runs that already passed with the exact same inputs.
#   key BIN SCRIPT GIVEN UNNAMED SYM IMAGE KIND SEED TRIES SECCOMP FUZZ_SH  prints 64-hex key, or exits 1 if any input is missing/invalid
#   ok FILE [NOW]                                                    exit 0 when FILE is valid and not older than 14 days
#   lookup FILE KEY [NOW]                                            prints PASSED_RUN when KEY is valid and fresh in FILE
#   fetch OUT [NOW]                                                  fetches and joins up to 3 newest valid fuzz-passed artifacts; never fails
#   join OLD OUT RUN_ID [NOW] PASSED_FILES...                        merges shard reports with OLD, keeping fresh used entries
set -euo pipefail
export LC_ALL=C
max_age=$((14 * 86400))
max_skew=86400
hex_re='^[0-9a-f]{64}$'
num_re='^[1-9][0-9]*$'
img_re='^sha256:[0-9a-f]{64}$'
hdr_re='^# fuzz-passed v1 run=[1-9][0-9]* created=[1-9][0-9]*$'
now_or() {
  local value="${1:-}"
  if [ -n "$value" ]; then [[ "$value" =~ $num_re ]] || exit 1; printf '%s' "$value"
  else date -u +%s; fi
}
sha_of() {
  local line
  [ -s "$1" ] || return 1
  line="$(sha256sum "$1")" || return 1
  printf '%s' "${line%% *}"
}
fresh() {
  local stamp="$1" now="$2"
  [[ "$stamp" =~ $num_re ]] && [ "$stamp" -le "$((now + max_skew))" ] && [ "$((now - stamp))" -le "$max_age" ]
}
cmd_key() {
  [ $# -eq 11 ] || return 1
  local bin="$1" script="$2" given="$3" unnamed="$4" sym="$5" image="$6" kind="$7" seed="$8" tries="$9" seccomp="${10}" fuzz_sh="${11}"
  local bin_h script_h sym_h sec_h fuzz_h nunnamed words runs tier_runs seconds opts manifest="" entry h count=0
  [[ "$image" =~ $img_re && "$seed" =~ $num_re && "$tries" =~ $num_re ]] || return 1
  [ "$kind" = ordinary ] || [ "$kind" = long ] || return 1
  [ -s "$given" ] && [ -f "$unnamed" ] || return 1
  nunnamed="$(grep -c "" "$unnamed" || true)"
  [ "$((nunnamed + 0))" -eq 0 ] || return 1
  bin_h="$(sha_of "$bin")" && script_h="$(sha_of "$script")" && sym_h="$(sha_of "$sym")" && sec_h="$(sha_of "$seccomp")" && fuzz_h="$(sha_of "$fuzz_sh")" || return 1
  mapfile -d '' words < "$given"
  [ "${#words[@]}" -ge 3 ] || return 1
  runs="${words[0]}" tier_runs="${words[1]}" seconds="${words[2]}"
  [[ "$runs" =~ $num_re && "$tier_runs" =~ $num_re && "$seconds" =~ $num_re ]] || return 1
  [ "$kind" = long ] || [ "$runs" -ge "$tries" ] || return 1
  opts="-seed=$seed"
  [ "$kind" != long ] || opts="-seed=$seed -len_control=0"
  for entry in "${words[@]:3}"; do
    [ -f "$entry" ] && [[ "$entry" != *$'\n'* ]] || return 1
    h="$(sha256sum "$entry")" || return 1
    manifest+="${h%% *}"$'\n'
    count=$((count + 1))
  done
  {
    printf 'fuzz-passed-key-v2\nbin=%s\nscript=%s\nfuzz_sh=%s\nsymbolizer=%s\nimage=%s\nseccomp=%s\n' "$bin_h" "$script_h" "$fuzz_h" "$sym_h" "$image" "$sec_h"
    printf 'kind=%s\nseed=%s\ntries=%s\nruns=%s\ntier_runs=%s\nseconds=%s\noptions=%s\nunnamed=0\ncorpus_count=%s\n' \
      "$kind" "$seed" "$tries" "$runs" "$tier_runs" "$seconds" "$opts" "$count"
    [ "$count" -eq 0 ] || printf '%s' "$manifest" | LC_ALL=C sort | sed 's/^/corpus=/'
  } | sha256sum | cut -d' ' -f1
}
cmd_ok() {
  local file="$1" now first created
  now="$(now_or "${2:-}")" || return 1
  [ -s "$file" ] || return 1
  read -r first < "$file" || return 1
  [[ "$first" =~ $hdr_re ]] || return 1
  created="${first##*created=}"
  fresh "$created" "$now" || return 1
  awk -F'\t' '
    NR == 1 { next }
    /\r/ { exit 1 }
    !(NF == 4 && $1 ~ /^[0-9a-f]{64}$/ && $2 ~ /^simple\/\/[^ \t:]+:[^ \t:]+$/ && $3 ~ /^[1-9][0-9]*$/ && $4 ~ /^[1-9][0-9]*$/ && !seen[$1]++) { exit 1 }' "$file"
}
cmd_lookup() {
  local file="$1" key="$2" now
  now="$(now_or "${3:-}")" || return 1
  [[ "$key" =~ $hex_re ]] || return 1
  cmd_ok "$file" "$now" || return 1
  awk -F'\t' -v key="$key" -v now="$now" -v max_age="$max_age" -v max_skew="$max_skew" '
    NR > 1 && $1 == key {
      if ($3 <= now + max_skew && now - $3 <= max_age) { print $4; found = 1 }
      exit
    }
    END { exit (found ? 0 : 1) }' "$file"
}
fetch_api() {
  local limit=$((90 - SECONDS))
  [ "$limit" -gt 0 ] || return 1
  [ "$limit" -le 20 ] || limit=20
  timeout "$limit" gh api "$@" 2> /dev/null
}
trusted_run() {
  local run_id="$1" branch="$2" sha="$3" status
  [[ "$run_id" =~ $num_re && "$sha" =~ ^[0-9a-f]+$ ]] || return 1
  fetch_api "repos/$GITHUB_REPOSITORY/actions/runs/$run_id" | jq -e --arg branch "$branch" --arg sha "$sha" '
    .path == ".github/workflows/ci.yml" and .status == "completed" and .conclusion == "success"
    and .repository.id != null and .head_repository.id == .repository.id
    and .head_branch == $branch and .head_sha == $sha
    and (if $branch == "main" then (.event == "push" or .event == "workflow_dispatch") else .event == "merge_group" end)' > /dev/null 2>&1 || return 1
  status="$(fetch_api "repos/$GITHUB_REPOSITORY/compare/$sha...main" --jq '.status')" || return 1
  [ "$status" = ahead ] || [ "$status" = identical ]
}
join_rows() { # join_rows RUN_ID CREATED NOW [--old FILE]... [--shard FILE]...
  local run_id="$1" created="$2" now="$3"
  shift 3
  local -a args=()
  while [ $# -gt 0 ]; do
    case "$1" in
      --old) args+=("kind=old" "$2"); shift 2 ;;
      --shard) args+=("kind=shard" "$2"); shift 2 ;;
      *) args+=("kind=old" "$1"); shift ;;
    esac
  done
  printf '# fuzz-passed v1 run=%s created=%s\n' "$run_id" "$created"
  awk -F'\t' -v OFS='\t' -v run_id="$run_id" -v now="$now" -v max_age="$max_age" -v max_skew="$max_skew" '
    function is_fresh(t) { return (t + 0 > 0 && t <= now + max_skew && now - t <= max_age) }
    kind == "old" && FNR == 1 { next }
    kind == "old" {
      if (NF == 4 && is_fresh($3) && (!($1 in last) || $3 + 0 > last[$1] + 0)) {
        old_ok[$1] = 1; target[$1] = $2; last[$1] = $3; run[$1] = $4
      }
      next
    }
    NF != 4 || /\r/ { next }
    $2 !~ /^[0-9a-f]{64}$/ || $3 !~ /^simple\/\/[^ \t:]+:[^ \t:]+$/ || $4 !~ /^[0-9]+$/ { next }
    $1 == "new" {
      fresh_new[$2] = 1; target[$2] = $3; last[$2] = now; run[$2] = run_id; next
    }
    $1 == "used" && ($2 in old_ok) && !($2 in fresh_new) {
      target[$2] = $3; last[$2] = now
    }
    END {
      for (key in last) print key, target[key], last[key], run[key]
    }' "${args[@]}" | LC_ALL=C sort
}
cmd_fetch() {
  local out="$1" now work list run_id branch sha created_iso created url count idx first_run="" first_branch="" first_hdr first_hdr_run first_created
  local -a good=()
  SECONDS=0
  now="$(now_or "${2:-}")" || { : > "$out"; echo "fuzz-passed: invalid time; every program runs"; exit 0; }
  : > "$out"
  work="$(mktemp -d)"
  trap 'rm -rf "$work"' EXIT
  list="$(fetch_api "repos/$GITHUB_REPOSITORY/actions/artifacts?name=fuzz-passed&per_page=30" --jq '
    [.artifacts[] | select(.name == "fuzz-passed") | select(.expired | not)
      | select(.archive_download_url != null)
      | select(.workflow_run.repository_id != null and .workflow_run.head_repository_id == .workflow_run.repository_id)
      | select(.workflow_run.head_branch == "main" or ((.workflow_run.head_branch // "") | startswith("gh-readonly-queue/main/")))
      | "\(.workflow_run.id)\t\(.workflow_run.head_branch)\t\(.workflow_run.head_sha)\t\(.created_at)\t\(.archive_download_url)"][0:20][]')" || list=""
  while IFS=$'\t' read -r run_id branch sha created_iso url; do
    [ "${#good[@]}" -lt 3 ] || break
    [ -n "$url" ] || continue
    if [ "$SECONDS" -ge 90 ]; then
      echo "fuzz-passed: time limit reached with ${#good[@]} usable list(s)"
      break
    fi
    created="$(date -u -d "$created_iso" +%s 2> /dev/null || true)"
    fresh "$created" "$now" || { echo "fuzz-passed: $url is older than 14 days or invalid"; continue; }
    trusted_run "$run_id" "$branch" "$sha" || { echo "fuzz-passed: $url is not a green trusted run on main"; continue; }
    idx="$((${#good[@]} + 1))"
    if fetch_api "$url" > "$work/zip" && unzip -p "$work/zip" fuzz-passed.tsv > "$work/new-$idx" 2> /dev/null && cmd_ok "$work/new-$idx" "$now"; then
      good+=("$work/new-$idx")
      [ -n "$first_run" ] || { first_run="$run_id"; first_branch="$branch"; }
      continue
    fi
    echo "fuzz-passed: $url is not usable"
  done <<< "$list"
  if [ "${#good[@]}" -eq 0 ]; then
    echo "fuzz-passed: none usable; every program runs"
    exit 0
  fi
  first_hdr="$(head -n 1 "${good[0]}")"
  first_created="${first_hdr##*created=}"
  first_hdr_run="${first_hdr#*run=}"
  first_hdr_run="${first_hdr_run%% *}"
  join_rows "$first_hdr_run" "$first_created" "$now" "${good[@]}" > "$out"
  count="$(awk 'NR > 1 { n++ } END { print n + 0 }' "$out")"
  echo "fuzz-passed: $count passed runs from ${#good[@]} list(s) (newest run $first_run, $first_branch)"
  exit 0
}
cmd_join() {
  [ $# -ge 4 ] || { echo "usage: fuzz-passed.sh join OLD OUT RUN_ID NOW [PASSED...]" >&2; exit 2; }
  local old="$1" out="$2" run_id="$3" now="$4"
  shift 4
  [[ "$run_id" =~ $num_re && "$now" =~ $num_re ]] || { echo "fuzz-passed: bad run id or time" >&2; exit 2; }
  local use_old=/dev/null files=() args=() file count
  if cmd_ok "$old" "$now" 2> /dev/null; then use_old="$old"; fi
  args=(--old "$use_old")
  for file in "$@"; do
    [ -s "$file" ] && { files+=("$file"); args+=(--shard "$file"); }
  done
  join_rows "$run_id" "$now" "$now" "${args[@]}" > "$out"
  count="$(awk 'NR > 1 { n++ } END { print n + 0 }' "$out")"
  echo "fuzz-passed: wrote $count entries from ${#files[@]} shard files"
}
case "${1:-}" in
  key) shift; cmd_key "$@" ;;
  ok) shift; cmd_ok "$@" ;;
  lookup) shift; cmd_lookup "$@" ;;
  fetch) shift; cmd_fetch "$@" ;;
  join) shift; cmd_join "$@" ;;
  *) echo "usage: .github/ci/fuzz-passed.sh key|ok|lookup|fetch|join ..." >&2; exit 2 ;;
esac