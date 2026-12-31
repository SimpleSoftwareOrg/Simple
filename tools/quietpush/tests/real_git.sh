#!/usr/bin/env bash
# needs: //tools/quietpush:quietpush //tools/quietpush:qp_answer
set -euo pipefail
fail() { printf 'quietpush: %s\n' "$*" >&2; exit 1; }
quietpush=$1
answer=$2
command -v curl > /dev/null 2>&1 || fail "no curl"
command -v openssl > /dev/null 2>&1 || fail "no openssl"
work=$TMPDIR/quietpush
home=$work/home
mkdir -p "$home/phones" "$work/watched"
printf '201\n' > "$work/code"
"$answer" "$work/port" "$work/rec" "$work/code" &
answer_pid=$!
trap 'kill "$answer_pid" 2>/dev/null; wait "$answer_pid" 2>/dev/null || true' EXIT
until [ -s "$work/port" ]; do kill -0 "$answer_pid" 2>/dev/null || fail "the answer server died"; done
port=$(od -An -tu2 "$work/port" | tr -d ' ')
openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out "$home/key.pem" 2>/dev/null
openssl pkey -in "$home/key.pem" -pubout -out "$home/pub.pem" 2>/dev/null
{
  printf 'home %s\n' "$home"
  printf 'file %s\n' "$work/watched/log"
  printf 'contact https://example.org\n'
  printf 'line alarm\n'
  printf 'host 127[.]0[.]0[.]1\n'
} > "$home/settings"
phone() { printf '{"endpoint":"http://127.0.0.1:%s%s"}\n' "$port" "$2" > "$home/phones/$1.json"; }
count() { awk 'BEGIN{n=0} /^REQ /{n=n+1} END{print n}' "$work/rec"; }

hex_of_url64() { # what stands on stdin as base64url, in hex
  local text
  text=$(tr -- '-_' '+/')
  case $(( ${#text} % 4 )) in 2) text="${text}==" ;; 3) text="${text}=" ;; esac
  printf '%s' "$text" | base64 -d | od -An -v -tx1 | tr -d ' \n'
}

verify_vapid() {
  local auth token input sig raw point own rhex shex
  auth=$(grep -m1 'Authorization:' "$work/rec" | tr -d '\r')
  token=${auth#* t=}; token=${token%%,*}
  input=${token%.*}
  sig=${token##*.}
  raw=$(printf '%s' "$sig" | hex_of_url64)
  point=$(printf '%s' "${auth#*, k=}" | hex_of_url64)
  own=$(openssl pkey -in "$home/key.pem" -pubout -outform DER | tail -c 65 | od -An -v -tx1 | tr -d ' \n')
  [ "${#point}" -eq 130 ] && [ "$point" = "$own" ] || fail "k= is not the public key of the file"
  rhex=${raw:0:64}
  shex=${raw:64}
  printf 'asn1 = SEQUENCE:seq\n[seq]\nr = INTEGER:0x%s\ns = INTEGER:0x%s\n' "$rhex" "$shex" > "$work/asn1.cnf"
  openssl asn1parse -genconf "$work/asn1.cnf" -out "$work/sig.der" -noout
  printf '%s' "$input" > "$work/signinput"
  openssl dgst -sha256 -verify "$home/pub.pem" -signature "$work/sig.der" "$work/signinput" 2>&1 | grep -q 'Verified OK' || fail "the signature did not verify"
}

phone one /box/one
"$quietpush" send "$home/settings"
grep -q 'REQ /box/one' "$work/rec" || fail "no request to /box/one"
grep -q 'TTL: 3600' "$work/rec" || fail "no TTL: 3600"
grep -q 'Urgency: high' "$work/rec" || fail "no Urgency: high"
grep -q 'Content-Length: 0' "$work/rec" || fail "no Content-Length: 0"
grep -q 'Authorization: vapid t=' "$work/rec" || fail "no Authorization"
verify_vapid

printf 'location\n' > "$HOME/.curlrc"
printf '307\n' > "$work/code"
before=$(count)
if "$quietpush" send "$home/settings"; then fail "a 307 was taken"; fi
[ "$(count)" -eq $((before + 1)) ] || fail "a 307 caused more than one request"
grep -q 'REQ /after' "$work/rec" && fail "curl followed the 307"

printf '410\n' > "$work/code"
if "$quietpush" send "$home/settings"; then fail "a 410 was taken"; fi
[ -e "$home/phones/one.gone" ] || fail "410 did not retire the phone"
[ ! -e "$home/phones/one.json" ] || fail "410 left the phone file"

printf '404\n' > "$work/code"
phone two /box/two
if "$quietpush" send "$home/settings"; then fail "a 404 was taken"; fi
[ -e "$home/phones/two.gone" ] || fail "404 did not retire the phone"

printf '201\n' > "$work/code"
phone three /box/three
printf 'seed\n' > "$work/watched/log"
"$quietpush" follow "$home/settings"
printf 'alarm first\n' >> "$work/watched/log"
"$quietpush" follow "$home/settings"
before=$(count)
[ "$before" -gt 0 ] || fail "the first follow sent nothing"
printf 'alarm second\n' >> "$work/watched/log"
"$quietpush" follow "$home/settings"
[ "$(count)" -eq "$before" ] || fail "a second follow within least sent"

echo "quietpush: message, signature and codes checked with real curl and openssl"
