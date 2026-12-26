#!/usr/bin/env bash
# tools/realgit/run.sh: runs every tests/real_git.sh that git knows in the repository of the current folder, one after the other, with the
# git of this machine. Green only when git is 2.45 or newer, at least one test is there, and each ended with 0 in time and did not say
# that it was skipped. README.md says how such a test is written.
set -euo pipefail
export LC_ALL=C
unset "${!GIT_@}"
here="$(cd "${BASH_SOURCE[0]%/*}" && pwd)"
one="${REALGIT_ONE_SECONDS:-120}" all="${REALGIT_ALL_SECONDS:-600}" build="${REALGIT_BUILD:-$here/build.sh}"
reds=0 number=0

stop() {
  echo "realgit: red: $*"
  exit 1
}

milliseconds() {
  local now="$EPOCHREALTIME"
  echo $((10#${now/./} / 1000))
}

needs_of() { # needs_of FILE: its programs, one on each line; fails when a line is wrong, stands below the head, or there are over 16
  awk '
    !/^#/ { below = 1 }
    !/^# needs:/ { next }
    below || NF < 3 { bad = 1 }
    { for (at = 3; at <= NF; at++) if ($at ~ /^\/\/[A-Za-z0-9_.\/-]+:[A-Za-z0-9_.-]+$/) { print $at; count++ } else bad = 1 }
    END { exit (bad || count > 16) }' "$1"
}

red() { # red FILE MILLISECONDS REASON [OUTPUT]
  reds=$((reds + 1))
  printf 'realgit: red %s (%d.%03d s): %s\n' "$1" $(($2 / 1000)) $(($2 % 1000)) "$3"
  [ -z "${4:-}" ] || tail -n 100 "$4" | cut -b 1-300 | sed 's/^/  | /'
}

run_one() { # run_one FILE PROGRAM...
  local file="$1" folder="$work/$number" left_ms limit status=0 begun took
  shift
  left_ms=$((end - $(milliseconds)))
  if [ "$left_ms" -le 0 ]; then red "$file" 0 "not run, the $all s for all are over"; return; fi
  limit=$(((left_ms + 999) / 1000))
  [ "$limit" -le "$one" ] || limit="$one"
  mkdir -p "$folder/home" "$folder/tmp"
  begun="$(milliseconds)"
  env -i PATH="$PATH" LC_ALL=C HOME="$folder/home" TMPDIR="$folder/tmp" GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null GIT_TERMINAL_PROMPT=0 \
    python3 -I -B "$here/limit.py" "$limit" bash "$file" "$@" > "$folder/said" 2>&1 < /dev/null || status=$?
  took=$(($(milliseconds) - begun))
  if [ "$status" = 124 ]; then red "$file" "$took" "did not end within $limit s" "$folder/said"
  elif [ "$status" != 0 ]; then red "$file" "$took" "ended with $status" "$folder/said"
  elif grep -qiwa skipped "$folder/said"; then red "$file" "$took" "it says that something was skipped" "$folder/said"
  else printf 'realgit: green %s (%d.%03d s)\n' "$file" $((took / 1000)) $((took % 1000)); fi
  rm -rf -- "$folder" || true
}

command -v git > /dev/null 2>&1 || stop "there is no git in the search path"
version="$(git version)" || stop "git does not start"
[[ "$version" =~ ^git\ version\ ([0-9]+)\.([0-9]+) ]] || stop "\"$version\" is no version of git"
((10#${BASH_REMATCH[1]} * 1000 + 10#${BASH_REMATCH[2]} >= 2045)) || stop "$version is older than 2.45"
root="$(git rev-parse --show-toplevel)" || stop "this folder is in no repository"
cd "$root"
mapfile -d '' -t files < <(git ls-files -z -- ':(glob)**/tests/real_git.sh')
[ "${#files[@]}" -gt 0 ] || stop "git knows no tests/real_git.sh here"
work="$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/realgit.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT

declare -A place=()
targets=()
for file in "${files[@]}"; do
  if needs="$(needs_of "$file")"; then
    for target in $needs; do
      [ -z "${place[$target]+x}" ] || continue
      place[$target]=""
      targets+=("$target")
    done
  fi
done
if [ "${#targets[@]}" -gt 0 ]; then
  begun=$SECONDS
  bash "$build" "${targets[@]}" > "$work/listing" || { echo "realgit: red: the build ended with $?"; reds=$((reds + 1)); }
  while read -r target program; do [ -z "$target" ] || place["${target#simple}"]="$program"; done < "$work/listing"
  echo "realgit: ${#targets[@]} programs, built in $((SECONDS - begun)) s"
fi

end=$(($(milliseconds) + all * 1000))
for file in "${files[@]}"; do
  number=$((number + 1))
  if ! needs="$(needs_of "$file")"; then red "$file" 0 "it cannot be read, or a line \"# needs:\" in it is wrong"; continue; fi
  programs=() missing=""
  for target in $needs; do
    programs+=("${place[$target]}")
    [ -f "${place[$target]}" ] || missing="$target"
  done
  if [ -n "$missing" ]; then red "$file" 0 "$missing was not built"; continue; fi
  run_one "$file" "${programs[@]}"
done
echo "realgit: $number tests, $reds red, $version"
[ "$reds" = 0 ]
