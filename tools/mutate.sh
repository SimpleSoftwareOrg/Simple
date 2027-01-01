#!/usr/bin/env bash
# Plants one mistake after the other in the sources of a package and asks its tests and its fuzz run whether they see it.
#
#   bash tools/mutate.sh SOURCES TESTS FUZZ < LIST      from the root of the repository; the lists are in tests/mutate.sh of the packages
#
# SOURCES: the folder of the files, with its last /. TESTS: the targets of the directed tests, with spaces between. FUZZ: the target of the fuzz, or -
# for none; it starts from the inputs in tests/seeds/NAME/ of its package when that folder is there.
# LIST: one mistake a line, NAME@FILE@OLD@NEW; \n stands for the end of a line. OLD must stand once in FILE.
# One line is printed for each mistake, and SURVIVORS n at the end: how many were not seen by a test, or not by the fuzz run, or could not be planted.
# After each one the file is as it was. Exit 0: SURVIVORS 0; 1: some; 2: a wrong call.
set -uo pipefail
export LC_ALL=C
[ "$#" = 3 ] && [ -d "$1" ] && [ -n "$2" ] || { echo "usage: mutate.sh SOURCES/ TESTS FUZZ < LIST" >&2; exit 2; }
sources=$1 fuzz=$3
read -ra tests <<< "$2"
kept=$(mktemp)
file=''
back() { [ -z "$file" ] || cat "$kept" > "$file"; file=''; }
trap 'back; rm "$kept"' EXIT
trap 'exit 130' INT TERM
build() { # build MODE TARGET...: the files that were built, one a line
  GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build "${@:2}" --target-platforms "toolchains//:$1" --console simple --show-full-output 2>/dev/null \
    < /dev/null | sed 's/^[^ ]* *//' | while IFS= read -r built; do [ ! -f "$built" ] || printf '%s\n' "$built"; done
}
ask_tests() {
  local built failed
  mapfile -t built < <(build linux_release "${tests[@]/%/_results}")
  if [ "${#built[@]}" != "${#tests[@]}" ]; then echo "BUILD FAILED"; return; fi
  failed=$(cat "${built[@]}" | jq -s '[.[] | select(has("status") and .status != "pass")] | length') || { echo "BUILD FAILED"; return; }
  if [ "$failed" = 0 ]; then echo SURVIVED; else echo "$failed failed"; fi
}
ask_fuzz() {
  local program seeds=() folder=${fuzz#//}
  if [ "$fuzz" = - ]; then echo killed; return; fi
  program=$(build linux_fuzz "${fuzz}__bin" | tail -n 1)
  if [ -z "$program" ]; then echo "BUILD FAILED"; return; fi
  folder=${folder/://tests/seeds/}
  if [ -d "$folder" ]; then seeds=("-seed_inputs=$(printf '%s\n' "$folder"/* | paste -sd,)"); fi
  if setarch -R "$program" -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 -artifact_prefix=buck-out/mutate- "${seeds[@]}" 2>&1 < /dev/null | grep '^Done' > /dev/null
  then echo SURVIVED; else echo killed; fi
}
survivors=0
while IFS=@ read -r name path old new; do
  old=${old//'\n'/$'\n'} new=${new//'\n'/$'\n'}
  text=$(cat "$sources$path" && echo x) && text=${text%x}
  rest=${text#*"$old"}
  if [ -z "$old" ] || [ "$rest" = "$text" ] || [[ $rest == *"$old"* ]]; then echo "MISSING $name"; survivors=$((survivors + 1)); continue; fi
  cp "$sources$path" "$kept"; file=$sources$path
  printf '%s' "${text%%"$old"*}$new$rest" > "$file"
  seen=$(ask_tests) fuzzed=$(ask_fuzz)
  back
  [[ $seen == *" failed" && $fuzzed == killed ]] || survivors=$((survivors + 1))
  echo "$name | tests $seen | fuzz $fuzzed"
done
echo "SURVIVORS $survivors"
[ "$survivors" = 0 ]
