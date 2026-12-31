#!/usr/bin/env bash
# tools/realgit/run.sh [BASE]: runs every tests/real_git.sh that git knows in the repository of the current folder, a few side by side, with
# the git of this machine. Green only when git is 2.45 or newer, at least one test is there, and each ended with 0 in time and did not say
# that it was skipped. Each runs in a tree of its own that holds only the files it says it reads (only.sh), so what is not named is not there.
# With the commit BASE it leaves out a test when none of the files it reads and none of its programs (changed.sh) differs between BASE and HEAD.
# In doubt a test runs: when the step itself, the image, the toolchain or the CI's own file differs, or git or Buck2 cannot tell.
# README.md says how such a test is written.
set -euo pipefail
export LC_ALL=C
unset "${!GIT_@}"
here="$(cd "${BASH_SOURCE[0]%/*}" && pwd)"
one="${REALGIT_ONE_SECONDS:-240}" all="${REALGIT_ALL_SECONDS:-600}" build="${REALGIT_BUILD:-$here/build.sh}"
changed="${REALGIT_CHANGED:-$here/changed.sh}" side="${REALGIT_JOBS:-4}" base="${1:-}" limit_bin="${REALGIT_LIMIT:-}"
clock_file="${REALGIT_CLOCK_FILE:-}"
step=(tools/realgit .github/workflows/ci.yml .github/ci/image.sh .github/ci/in-image.sh .github/ci/setup.sh .github/ci/local.buckconfig
  .github/ci/worker-image gate .gitmodules .buckconfig .buckroot)
reds=0 number=0

stop() {
  echo "realgit: red: $*"
  exit 1
}

milliseconds() {
  if [ -n "$clock_file" ]; then
    local val
    read -r val < "$clock_file"
    echo "$val"
    return
  fi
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

reads_of() { # reads_of FILE: what it reads, one on each line: itself, and its lines "# reads:" and "# reads-list:", else the folder above tests/
  local file="$1" folder list
  awk '!/^#/ { below = 1 } /^# reads(-list)?:/ && (below || NF < 3) { bad = 1 }
    /^# reads(-list)?:/ { for (at = 3; at <= NF; at++) if ($at !~ /^[A-Za-z0-9_.*\/-]+$/) bad = 1 }
    END { exit bad }' "$file" || return 1
  folder="$(dirname "$(dirname "$file")")"
  grep -qE '^# reads(-list)?:' "$file" || { echo "$folder"; return; }
  echo "$file"
  sed -n 's/^# reads: *//p' "$file" | tr -s ' ' '\n'
  while read -r list; do # the first word of each line of a table
    echo "$list"
    awk '!/^#/ && NF { print $1 }' "$list" || return 1
  done < <(sed -n 's/^# reads-list: *//p' "$file" | tr -s ' ' '\n')
}

same() { # same PATH...: none of them differs between BASE and HEAD; not so when git cannot tell
  git diff --ignore-submodules=none --no-renames --quiet "$base" HEAD -- "$@" 2> /dev/null
}

red() { # red FILE MILLISECONDS REASON [OUTPUT]
  printf 'realgit: red %s (%d.%03d s): %s\n' "$1" $(($2 / 1000)) $(($2 % 1000)) "$3"
  [ -z "${4:-}" ] || tail -n 100 "$4" | cut -b 1-300 | sed 's/^/  | /'
}

run_one() { # run_one NUMBER FILE PROGRAM...
  local folder="$work/$1" file="$2" left_ms limit status=0 begun took
  shift 2
  left_ms=$((end - $(milliseconds)))
  if [ "$left_ms" -le 0 ]; then red "$file" 0 "not run, the $all s for all are over"; return; fi
  limit=$(((left_ms + 999) / 1000))
  [ "$limit" -le "$one" ] || limit="$one"
  mkdir -p "$folder/home" "$folder/tmp"
  if ! xargs -d '\n' bash "$here/only.sh" "$folder/tree" < "$folder.reads" > "$folder/said" 2>&1; then
    red "$file" 0 "what it reads cannot be laid out" "$folder/said"
    return
  fi
  begun="$(milliseconds)"
  cd "$folder/tree"
  env -i PATH="$PATH" LC_ALL=C HOME="$folder/home" TMPDIR="$folder/tmp" GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null GIT_TERMINAL_PROMPT=0 \
    "$limit_bin" "$limit" bash "$file" "$@" > "$folder/said" 2>&1 < /dev/null || status=$?
  cd "$root"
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

declare -A place=() left_out=()
targets=() asked=()
whole="$base"
if [ -n "$base" ] && ! same "${step[@]}"; then
  whole=""
  echo "realgit: all tests run: the step or what it builds with differs from $base, or git cannot tell"
fi
for file in "${files[@]}"; do
  number=$((number + 1))
  reads_of "$file" > "$work/$number.reads" || continue
  mapfile -t reads < "$work/$number.reads"
  if [ -n "$whole" ] && same "$file" "${reads[@]}"; then left_out[$file]=1; fi
done
if [ "${#left_out[@]}" -gt 0 ]; then # of these, a test whose programs differ runs too
  for file in "${!left_out[@]}"; do
    needs="$(needs_of "$file")" || { unset "left_out[$file]"; continue; }
    for target in $needs; do asked+=("$target"); done
  done
  if [ "${#asked[@]}" -gt 0 ]; then
    mapfile -t asked < <(printf '%s\n' "${asked[@]}" | sort -u)
    if ! bash "$changed" "$base" "${asked[@]}" > "$work/changed"; then
      echo "realgit: which programs differ from $base cannot be told: each test that needs one runs"
      printf '%s\n' "${asked[@]}" > "$work/changed"
    fi
    for file in "${!left_out[@]}"; do
      for target in $(needs_of "$file"); do
        if grep -qxF -- "$target" "$work/changed"; then unset "left_out[$file]"; break; fi
      done
    done
  fi
fi

if [ -n "$limit_bin" ]; then
  [ -f "$limit_bin" ] && [ -x "$limit_bin" ] || stop "limit program $limit_bin is not executable"
  limit_bin="$(cd "$(dirname "$limit_bin")" && pwd)/$(basename "$limit_bin")"
fi

due=0 # how many tests run: without one, nothing is built
for file in "${files[@]}"; do
  [ -z "${left_out[$file]:-}" ] || continue
  due=$((due + 1))
  if needs="$(needs_of "$file")"; then
    for target in $needs; do
      [ -z "${place[$target]+x}" ] || continue
      place[$target]=""
      targets+=("$target")
    done
  fi
done
if [ "$due" -gt 0 ] && [ -z "$limit_bin" ] && [ -z "${place[//tools/realgit:limit]+x}" ]; then
  place[//tools/realgit:limit]=""
  targets+=("//tools/realgit:limit")
fi
if [ "${#targets[@]}" -gt 0 ]; then
  begun="$(milliseconds)"
  bash "$build" "${targets[@]}" > "$work/listing" || { echo "realgit: red: the build ended with $?"; reds=$((reds + 1)); }
  while read -r target program; do [ -z "$target" ] || place["${target#simple}"]="$program"; done < "$work/listing"
  echo "realgit: ${#targets[@]} programs, built in $((($(milliseconds) - begun) / 1000)) s"
fi
if [ "$due" -gt 0 ] && [ -z "$limit_bin" ]; then
  limit_bin="${place[//tools/realgit:limit]:-}"
  [ -f "$limit_bin" ] && [ -x "$limit_bin" ] || stop "//tools/realgit:limit was not built"
fi

judge() { # judge NUMBER FILE: runs it with its programs, or says why not
  local file="$2" needs target programs=()
  if ! needs="$(needs_of "$file")"; then red "$file" 0 "it cannot be read, or a line \"# needs:\" in it is wrong"; return; fi
  if ! reads_of "$file" > /dev/null; then red "$file" 0 "a line \"# reads:\" in it is wrong"; return; fi
  for target in $needs; do
    programs+=("${place[$target]}")
    if [ ! -f "${place[$target]}" ]; then red "$file" 0 "$target was not built"; return; fi
  done
  run_one "$1" "$file" "${programs[@]}"
}

end=$(($(milliseconds) + all * 1000))
number=0
for file in "${files[@]}"; do
  number=$((number + 1))
  [ -z "${left_out[$file]:-}" ] || continue
  while [ "$(jobs -rp | wc -l)" -ge "$side" ]; do wait -n || true; done
  judge "$number" "$file" > "$work/$number.verdict" 2>&1 &
done
wait || true
number=0
for file in "${files[@]}"; do
  number=$((number + 1))
  if [ -n "${left_out[$file]:-}" ]; then echo "realgit: not run $file: nothing it reads differs from $base"; continue; fi
  cat "$work/$number.verdict"
  grep -qaE '^realgit: green ' "$work/$number.verdict" && continue
  reds=$((reds + 1))
  grep -qaE '^realgit: red ' "$work/$number.verdict" || echo "realgit: red $file: it gave no verdict"
done
[ "${#left_out[@]}" = 0 ] || version="${#left_out[@]} not run, $version"
echo "realgit: $number tests, $reds red, $version"
[ "$reds" = 0 ]
