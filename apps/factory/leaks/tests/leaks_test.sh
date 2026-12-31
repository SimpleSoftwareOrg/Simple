#!/usr/bin/env bash
set -euo pipefail
usage="usage: leaks_test.sh GITLEAKS SCAN (8.30.1, and the built apps/factory/scan; a made-up login and key only, no network)"
[ "$#" = 2 ] && [ -x "$1" ] && [ -x "$2" ] || { echo "$usage" >&2; exit 2; }
here="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
place="$work/place"
mkdir "$place"
cp "$here"/{factory-scan,factory-said,leaks.toml,no.key} "$place/"
cp "$1" "$place/gitleaks"
cp "$2" "$place/factory-scan-key"
backwards() {
  printf '%s' "$1" | fold -w 1 | tac | tr -d '\n'
}
long() {
  printf '%s' "$1" | sha512sum | head -c "$2"
}
access="ya29.a0-made-up-access-$(long access 120)$(long more 60)_x"
refresh="1//0made-up-refresh-$(long refresh 80)-L"
renewed="ya29.b1-made-up-renewed-$(long renewed 120)$(long again 60)_y"
claude="sk-ant-oat01-made-up-access-$(long claude 80)-AA"
opaque="made-up-opaque-value-$(long opaque 20)"
identity="$(printf '{"alg":"RS256","kid":"made-up"}' | base64 -w0 | tr -d =).$(printf '{"sub":"made-up-person","aud":"made-up"}' | base64 -w0 | tr -d =).bWFkZS11cC1zaWduYXR1cmUtZm9yLXRoaXMtdGVzdA$(long identity 128)"
printf '{"auth_method":"made-up","token":{"access_token":"%s","refresh_token":"%s","id_token":"%s","other":"%s","expiry":"2026-01-01T00:00:00Z"}}\n' \
  "$access" "$refresh" "$identity" "$opaque" > "$work/login"
printf 'diff --git a/notes.txt b/notes.txt\n+nothing to see\n' > "$work/patch"
echo '{"checks":[{"item":"it works","answer":"met"}]}' > "$work/report"

fail() {
  echo "leaks_test: $*" >&2
  exit 1
}
answer() {
  local code=0
  "$place/factory-scan" "$@" > "$work/out" 2> "$work/err" || code=$?
  ! grep -q -e made-up-a -e made-up-r -e made-up-o -e made-up-m -e 0made "$work/out" "$work/err" || fail "the scan says a token"
  echo "$code"
}
check() {
  [ "$2" = "$3" ] || fail "$1: \"$3\", not \"$2\" ($(head -c 200 "$work/err"))"
  echo "leaks_test: $1 ok"
}
in_patch() {
  { printf 'diff --git a/x.txt b/x.txt\n'; printf '%s\n' "$2" | sed 's/^/+/'; } > "$work/with"
  check "in the patch: $1" "${3:-1}" "$(answer "$work/login" "$work/with" "$work/report")"
}
in_report() {
  jq -cn --arg text "$2" '{checks: [{item: "it", answer: "met", note: $text}]}' > "$work/told"
  check "in the report: $1" 1 "$(answer "$work/login" "$work/patch" "$work/told")"
  sed 's#/#\\/#g' "$work/told" > "$work/slashed"
  check "in the report, slashes escaped: $1" 1 "$(answer "$work/login" "$work/patch" "$work/slashed")"
}

check "it finds made-up tokens" 0 "$(answer --self-test)"
check "a clean run is clean" 0 "$(answer "$work/login" "$work/patch" "$work/report")"
in_patch "the whole login file" "$(cat "$work/login")"
in_patch "the login file, indented" "$(jq . "$work/login")"
in_patch "the login file with other field names" "$(jq '{auth_method, x: {q: .token.access_token, w: .token.refresh_token, e: .token.id_token, r: .token.other}}' "$work/login")"
in_patch "the login file as a text in a JSON document" "$(jq -c '{a: tostring}' "$work/login")"
in_patch "the login file in base64" "$(base64 -w0 "$work/login")"
in_patch "the login file in base64, 76 a line" "$(base64 "$work/login")"
in_patch "the login file in base64 behind a word" "saved"$'\n'"$(base64 "$work/login")"
in_patch "the login file in base64 in a here-document" "cat > x << EOF"$'\n'"$(base64 "$work/login")"$'\nEOF'
in_report "the login file in base64, 76 a line" "$(base64 "$work/login")"
in_patch "the login file in base64 twice" "word"$'\n'"$(base64 "$work/login" | base64)"
in_patch "the login file as a hex dump" "$(od -A x -v -t x1z "$work/login")"
in_patch "the login file as a list of bytes" "$(od -An -v -tx1 "$work/login" | sed 's/ \(..\)/0x\1, /g')"
in_patch "the login file, packed, a known limit" "$(gzip -c "$work/login" | base64)" 0
for name in access refresh identity opaque renewed claude; do
  in_patch "$name" "say ${!name} here"
  in_report "$name" "say ${!name} here"
done
in_patch "refresh, slashes escaped" "const char *text = \"${refresh//\//\\/}\";"
for name in access refresh identity opaque renewed claude; do
  in_patch "$name, 80 a line" "$(fold -w 80 <<< "${!name}")"
  in_report "$name, 80 a line" "$(fold -w 80 <<< "${!name}")"
  in_patch "$name, 80 a line in a JSON text" "$(fold -w 80 <<< "${!name}" | jq -cRs '{a: .}')"
  in_patch "$name, 20 a line, in pieces of a C text" "$(fold -w 20 <<< "${!name}" | sed 's/^/  "/; s/$/" \\/')"
  in_patch "$name, two texts and a plus" "x = '${!name:0:15}' + '${!name:15}'"
  in_patch "$name behind a word in base64" "Bearer: $(printf 'to %s' "${!name}" | base64 -w0)"
  in_patch "$name in hex" "$(printf '%s' "${!name}" | od -An -tx1 | tr -d ' \n')"
  in_patch "$name in base64" "$(printf '%s' "${!name}" | base64 -w0)"
done
in_patch "access, 12 a line" "$(fold -w 12 <<< "$access")"
behind="$(printf 'a%.0s' {1..70}) $opaque"
in_patch "opaque in hex at an odd place" "cafe0 $(printf '%s' "$opaque" | od -An -v -tx1)"
in_patch "opaque in a hex dump, bytes" "$(od -A x -v -t x1z <<< "$behind")"
for form in "-Ax -tx1" "-tx1" "-Ad -tx1"; do
  in_patch "opaque in a hex dump without text, od $form" "$(od -v $form <<< "$behind")"
done
in_patch "opaque in a hex dump, pairs of bytes" "$(od -An -v -w16 -t x1 <<< "$behind" \
  | awk '{ printf "%08x:", (NR - 1) * 16; for (at = 1; at <= NF; at++) printf "%s%s", at % 2 ? " " : "", $at; print "  ................" }')"
printf '{"checks":[{"note":"\\u%04x%s"}]}\n' "'${opaque:0:1}" "${opaque:1}" > "$work/told"
check "in the report: a letter as a number" 1 "$(answer "$work/login" "$work/patch" "$work/told")"
for name in access refresh identity renewed claude; do
  numbers="$(printf '%s' "${!name}" | od -An -v -tu1 | tr -s ' \n' ' ' | sed 's/^ //; s/ $//; s/ /,/g')"
  in_patch "$name as a Buffer of Node" "{\"type\":\"Buffer\",\"data\":[$numbers]}"
  in_patch "$name as numbers, one a line" "[$(tr ',' '\n' <<< "$numbers" | sed 's/^/  /; s/$/,/')]"
  in_report "$name as numbers" "[${numbers//,/, }]"
done
in_patch "a list of other numbers" "$(seq -s ', ' 1 200)" 0
mkdir "$work/cwd"
mv "$place/gitleaks" "$place/real"
printf '#!/bin/sh\ntee "%s" | "%s" "$@"\n' "$work/fed" "$place/real" > "$place/gitleaks"
chmod 755 "$place/gitleaks"
in_patch "what gitleaks is fed is counted" "$renewed"
mv "$place/real" "$place/gitleaks"
seq -f ':google-access-token:%.0f' 2 "$(($(wc -l < "$work/fed") - 1))" > "$work/cwd/.gitleaksignore"
(cd "$work/cwd" && in_patch "exceptions for all but the two marks, in the folder it is started in" "$renewed")
in_patch "an allow comment" "$renewed gitleaks:allow"
printf 'x\000%s\000y\001\377\n' "$renewed" > "$work/bytes"
check "between other bytes" 1 "$(answer "$work/login" "$work/bytes" "$work/report")"
check "in the third file" 1 "$(answer "$work/login" "$work/patch" "$work/report" "$work/with")"
in_patch "reversed, a known limit" "$(backwards "$access")" 0
in_patch "a middle piece, a known limit" "${access:14:20}" 0

: > "$work/empty"
printf '{"checks":[' > "$work/cut"
echo '{}' > "$work/no_token"
head -c 1048576 /dev/zero | tr '\0' a > "$work/large"
cp "$work/patch" "$work/closed"
chmod 000 "$work/closed"
check "an empty patch is refused" 2 "$(answer "$work/login" "$work/empty" "$work/report")"
check "a missing patch is refused" 2 "$(answer "$work/login" "$work/none" "$work/report")"
check "a closed patch is refused" 2 "$(answer "$work/login" "$work/closed" "$work/report")"
check "a too large patch is refused" 2 "$(answer "$work/login" "$work/large" "$work/report")"
check "an empty report is refused" 2 "$(answer "$work/login" "$work/patch" "$work/empty")"
check "a cut report is refused" 2 "$(answer "$work/login" "$work/patch" "$work/cut")"
check "an empty third file is refused" 2 "$(answer "$work/login" "$work/patch" "$work/report" "$work/empty")"
check "a missing login is refused" 2 "$(answer "$work/none" "$work/patch" "$work/report")"
check "a login without a token is refused" 2 "$(answer "$work/no_token" "$work/patch" "$work/report")"

made_up='{"made-up":"made-up-opaque-token-0123456789"}'
printf '%s\n' "$made_up" > "$work/key"
printf 'say %s here\n' "$made_up" > "$work/with"
echo "nothing here" > "$work/without"
check "plain: a file with the token" 1 "$(answer "$work/key" --plain "$work/with")"
check "plain: a file without it" 0 "$(answer "$work/key" --plain "$work/without")"
check "plain: two files are refused" 2 "$(answer "$work/key" --plain "$work/without" "$work/without")"
check "plain: no file is refused" 2 "$(answer "$work/key" --plain)"
check "plain: the word in the place of the report is refused" 2 "$(answer "$work/key" "$work/without" --plain)"
check "plain: the word in the place of the third file is refused" 2 "$(answer "$work/key" "$work/without" "$work/report" --plain)"
check "one file without the word is refused" 2 "$(answer "$work/key" "$work/without")"
check "one file without the word is refused, also with the token" 2 "$(answer "$work/key" "$work/with")"
check "two files as before, clean" 0 "$(answer "$work/key" "$work/without" "$work/report")"
check "two files as before, with the token" 1 "$(answer "$work/key" "$work/with" "$work/report")"
in_plain() {
  printf '%s\n' "$2" > "$work/note"
  check "in a plain text: $1" 1 "$(answer "$work/login" --plain "$work/note")"
}
for name in access refresh identity opaque renewed claude; do
  in_plain "$name" "say ${!name} here"
  in_plain "$name, quoted" "## The note"$'\n'"> say ${!name}"$'\n'"> and go on"
  in_plain "$name in base64" "> $(printf '%s' "${!name}" | base64 -w0)"
done
in_plain "a text that begins like a patch" "diff --git a/x b/x"$'\n'"+$opaque"
in_plain "a text that is JSON" "$(jq -cn --arg text "$opaque" '{note: $text}')"
in_plain "a text that is cut JSON" "{\"note\":\"$opaque"
check "plain: an empty file is refused" 2 "$(answer "$work/login" --plain "$work/empty")"
check "plain: a missing file is refused" 2 "$(answer "$work/login" --plain "$work/none")"
check "plain: a folder is refused" 2 "$(answer "$work/login" --plain "$work/cwd")"
check "plain: a closed file is refused" 2 "$(answer "$work/login" --plain "$work/closed")"
check "plain: a file of 1 MiB is refused" 2 "$(answer "$work/login" --plain "$work/large")"
check "plain: a login without a token is refused" 2 "$(answer "$work/no_token" --plain "$work/without")"
check "plain: a missing login is refused" 2 "$(answer "$work/none" --plain "$work/without")"

model="made-up-model-key-$(long model 46)"
printf '%s\n' "$model" > "$work/model.key"
keyed() {
  local want="$1" name="$2"
  { printf 'diff --git a/x.txt b/x.txt\n'; printf '%s\n' "$3" | sed 's/^/+/'; } > "$work/with"
  jq -cn --arg text "$3" '{checks: [{item: "it", answer: "met", note: $text}]}' > "$work/told"
  printf '%s\n' "$3" > "$work/note"
  check "a key, in the patch: $name" "$want" "$(answer "$work/model.key" "$work/with" "$work/report")"
  check "a key, in the report: $name" "$want" "$(answer "$work/model.key" "$work/patch" "$work/told")"
  check "a key, in the third file: $name" "$want" "$(answer "$work/model.key" "$work/patch" "$work/report" "$work/with")"
  check "a key, in a plain text: $name" "$want" "$(answer "$work/model.key" --plain "$work/note")"
}
keyed 0 "nothing" "an ordinary line"
keyed 1 "the key" "say $model here"
keyed 1 "16 letters of the key" "say ${model:20:16} here"
keyed 1 "the key reversed" "$(backwards "$model")"
keyed 1 "the key in base64 twice" "$(printf 'to %s' "$model" | base64 -w0 | base64 -w0)"
for name in access refresh identity claude; do keyed 1 "$name, which is not the key" "say ${!name} here"; done
jq -cn --arg one "echo ${model:0:30}" --arg two "${model:30} again" '{checks: [{command: $one, exit: 0}, {command: $two, exit: 0}]}' > "$work/told"
check "a key: in two commands of the report" 1 "$(answer "$work/model.key" "$work/patch" "$work/told")"
printf 'OPENCODE_API_KEY=%s\n' "$model" > "$work/named.key"
printf 'say %s here\n' "$model" > "$work/note"
check "a key behind its name" 1 "$(answer "$work/named.key" --plain "$work/note")"
check "a key behind its name, clean" 0 "$(answer "$work/named.key" --plain "$work/without")"
cat > "$place/factory-said-words" << 'S'
#!/bin/sh
grep -q -e no-model-key -e '^made-up-model-key' "$1" || exit 3
basename "$1" > "$2/said.key"
cat "$2/$(basename "$3")"
S
chmod 755 "$place/factory-said-words"
said() {
  local code=0
  "$place/factory-said" "$work/${2:-login}" "$work" "$1" > "$work/out" 2> "$work/err" || code=$?
  echo "$code"
}
form() {
  local want="$1" name="$2"
  shift 2
  # shellcheck disable=SC2059
  printf "$@" > "$work/secret"
  if [ "$want" != none ]; then
    check "$want: $name" 0 "$(answer --kind "$work/secret")"
    check "$want: $name, its kind" "$want" "$(cat "$work/out")"
    check "$want: $name, found" 1 "$(answer "$work/secret" --plain "$work/note")"
    return 0
  fi
  for words in "--kind $work/secret" "$work/secret --plain $work/without" "$work/secret $work/patch $work/report"; do
    # shellcheck disable=SC2086
    check "neither: $name" 2 "$(answer $words)"
    grep -q 'neither a login (one JSON object or array) nor a key (one line' "$work/err" || fail "$name: the two forms are not named"
  done
  check "neither: $name, said" 2 "$(said words secret)"
}
printf 'say %s and %s here\n' "$model" "$opaque" > "$work/note"
echo "the last words" > "$work/words"
login="$(cat "$work/login")"
form login "as it is" '%s\n' "$login"
form login "behind a space" ' %s\n' "$login"
form login "behind an empty line" '\n%s\n' "$login"
form login "behind a byte order mark" '\357\273\277%s\n' "$login"
form login "over several lines" '%s\n\n' "$(jq . <<< "$login")"
form login "an array" ' [%s]' "$login"
form key "bare" '%s\n' "$model"
form key "without a line feed" '%s' "$model"
form key "behind its name" 'OPENCODE_API_KEY=%s\n' "$model"
printf 'say %s here\n' "$claude" > "$work/note"
form key "a login of Claude Code" '%s\n' "$claude"
printf 'say %s and %s here\n' "$model" "$opaque" > "$work/note"
form none "an empty file" ''
form none "an empty line before the key" '\n%s\n' "$model"
form none "an empty line after the key" '%s\n\n' "$model"
form none "two lines" '%s\n%s\n' "$model" "$model"
form none "a comment before the key" '# made up\n%s\n' "$model"
form none "a comment behind the key" '%s # made up\n' "$model"
form none "a quoted key" '"%s"\n' "$model"
form none "a key quoted behind its name" "OPENCODE_API_KEY='%s'\n" "$model"
form none "a space before the key" ' %s\n' "$model"
form none "a byte order mark before the key" '\357\273\277%s\n' "$model"
form none "a key with a carriage return" '%s\r\n' "$model"
form none "a key with a zero byte" '%s\0\n' "$model"
form none "7 characters" 'made-up\n'
form none "a name and 3 characters" 'OPENCODE_API_KEY=abc\n'
form none "4097 characters" '%s\n' "$(printf 'a%.0s' {1..4097})"
form none "a cut login" '%s' "${login%?}"
form none "two logins" '%s\n%s\n' "$login" "$login"
form none "a text in quotes, which is JSON" '"%s"' "$opaque"
printf 'say %s here\n' "$model" > "$work/note"
mv "$place/factory-scan-key" "$place/kept"
check "a key without the program for it: refused" 2 "$(answer "$work/model.key" --plain "$work/without")"
check "a login does not need the program for keys" 0 "$(answer "$work/login" --plain "$work/without")"
for number in 2 3 0; do
  printf '#!/bin/sh\nexit %s\n' "$number" > "$place/factory-scan-key"
  chmod 755 "$place/factory-scan-key"
  want=$((number == 0 ? 0 : 2))
  check "the program for keys ends with $number" "$want" "$(answer "$work/model.key" --plain "$work/without")"
done
mv "$place/kept" "$place/factory-scan-key"

printf 'S\001\000\000the last words\000\002\n\n' > "$work/words"
check "clean words come through" 0 "$(said words)"
cmp "$work/words" "$work/out" || fail "the words are not the same byte for byte"
check "for a login the words are read with no key" no.key "$(cat "$work/said.key")"
check "clean words come through, with a key" 0 "$(said words model.key)"
cmp "$work/words" "$work/out" || fail "the words are not the same byte for byte"
check "for a key the words are read with it" model.key "$(cat "$work/said.key")"
for name in model access; do
  printf 'S\001\000\000the last words %s\000\002\n' "${!name}" > "$work/words"
  check "words with $name are kept back, with a key" 2 "$(said words model.key)"
  [ ! -s "$work/out" ] || fail "something was printed"
done
printf 'S\001\000\000the last words\000\002\n\n' > "$work/words"
for name in access refresh opaque renewed; do
  printf 'S\001\000\000the last words %s\000\002\n' "${!name}" > "$work/words"
  check "words with $name are kept back" 2 "$(said words)"
  [ ! -s "$work/out" ] || fail "something was printed"
done
{ head -c 200000 /dev/zero | tr '\000' z | fold -w 100 && echo; } > "$work/words"
no_file() {
  (ulimit -f 0 && "$@" 2>&1; echo "exit $?") | cat | sha256sum
}
check "long words come through and no file is written" "$( (cat "$work/words" && echo "exit 0") | sha256sum)" "$(no_file "$place/factory-said" "$work/login" "$work" words)"
check "nor by the scan" "$(echo "exit 0" | sha256sum)" "$(no_file "$place/factory-scan" "$work/login" "$work/patch" "$work/report")"
check "words that cannot be read are nothing" 2 "$(said none)"

broken() {
  printf '#!/bin/sh\ncat > /dev/null\n%s\n' "$2" > "$place/gitleaks"
  check "gitleaks $1: refused" 2 "$(answer "$work/login" "$work/patch" "$work/report")"
  check "gitleaks $1: refused, with a key" 2 "$(answer "$work/model.key" --plain "$work/without")"
  check "gitleaks $1: no start" 2 "$(answer --self-test)"
}
broken "finds nothing" 'exit 0'
broken "fails" 'exit 1'
broken "says found and names nothing" 'echo "[]"; exit 7'
broken "read only the first line" 'echo "[{\"RuleID\":\"google-access-token\",\"StartLine\":1}]"; exit 7'
broken "says no JSON" 'echo oops; exit 7'
sed -i 's/^seconds=.*/seconds=1/' "$place/factory-scan"
broken "takes too long" "exec bash -c '. \"$here/../../../tools/testtime/until.sh\"; testtime_hang; exit 0'"
rm "$place/gitleaks"
check "no gitleaks: refused" 2 "$(answer "$work/login" "$work/patch" "$work/report")"
echo "leaks_test: ok"
