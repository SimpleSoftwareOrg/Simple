#!/usr/bin/env bash
set -euo pipefail
usage="usage: out_test.sh HAPROXY-TREE (in a container without network, where /run/factory can be written)"
[ "$#" = 1 ] && [ -x "$1/usr/sbin/haproxy" ] && [ -w /run/factory ] || { echo "$usage" >&2; exit 2; }
here="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# shellcheck source=tools/testtime/until.sh
. "$here/../../../tools/testtime/until.sh"
export TESTTIME_UNTIL="$here/../../../tools/testtime/until.sh"
tree="$1"
work="$(mktemp -d)"
dir="$work/out"
log="$dir/private/requests.log"
turns=0
far="" out="" bridge=""
trap 'kill $far $out $bridge 2> /dev/null; rm -rf "$work"' EXIT
sign=oauth2.googleapis.com
model=daily-cloudcode-pa.googleapis.com
other=storage.googleapis.com
export no_proxy='*'

fail() {
  echo "out_test: $*" >&2
  tail -n 5 "$work/said-by-out" >&2 || true
  [ -L "$log" ] || tail -n 5 "$log" >&2 || true
  exit 1
}
check() {
  [ "$2" = "$3" ] || fail "$1: \"$3\", not \"$2\""
  echo "out_test: $1 ok"
}
real_certificate() {
  openssl req -x509 -newkey rsa:2048 -nodes -keyout "$work/real.key" -out "$work/real.crt" -days 2 -subj /CN=real \
    -addext "subjectAltName=$1" 2> /dev/null
  cat "$work/real.crt" "$work/real.key" > "$work/real.pem"
}
wait_for() {
  TESTTIME_UNTIL_TRIES=100 TESTTIME_UNTIL_STEP=0.1 testtime_until "$@" || fail "nothing answers: $*"
}
far_side() {
  python3 -I "$here/tests/far_side.py" "$work/real.pem" "$work/arrived" &
  far=$!
  wait_for bash -c ': < /dev/tcp/127.0.0.1/9443'
}
way_out() {
  rm -f "$dir/box/out.sock"
  "$here/factory-out" --dir "$dir" --haproxy "$tree" --to 127.0.0.1:9443 --roots "$work/real.crt" "$@" >> "$work/said-by-out" 2>&1 &
  out=$!
  wait_for test -S "$dir/box/out.sock"
}
stop() {
  kill "$1" 2> /dev/null || true
  if ! TESTTIME_UNTIL_TRIES=100 TESTTIME_UNTIL_STEP=0.05 testtime_until testtime_pid_gone "$1"; then
    echo "out_test: process $1 did not stop after TERM" >&2
    kill -KILL "$1" 2> /dev/null || true
    TESTTIME_UNTIL_TRIES=40 TESTTIME_UNTIL_STEP=0.05 testtime_until testtime_pid_gone "$1" \
      || echo "out_test: process $1 still alive after KILL" >&2
  fi
  wait "$1" 2> /dev/null || true
}
ask() {
  local name="$1" path="$2"
  shift 2
  curl -s -m 20 --path-as-is --cacert "$dir/box/ca.crt" --connect-to ::127.0.0.1:443 -o "$work/answer" -w '%{http_code}' "https://$name$path" "$@" || true
}
raw() {
  printf '%b' "$1" | timeout 20 openssl s_client -quiet -connect 127.0.0.1:443 -servername "${2:-$sign}" -CAfile "$dir/box/ca.crt" 2> /dev/null \
    | head -n 1 | cut -d' ' -f2 || true
}
counts() {
  curl -s -m 20 -D - -o /dev/null --cacert "$dir/box/ca.crt" --connect-to ::127.0.0.1:443 "https://$sign/own-check" \
    | tr -d '\r' | sed -n 's/^x-factory-signin: //p'
}
signed_in() {
  check "$1" "$2 $3" "$(ask "$sign" /token -m 5 -d "$4") $(counts)"
}
sum_of() {
  printf '%s' "$1" | sha256sum | head -c 16 | tr a-f A-F
}
settled() {
  turns=$((turns + 1))
  ask "$sign" "/settled-$turns" > /dev/null
  wait_for grep -q "^[0-9]* refused 403 not listed $(sum_of "GET $sign /settled-$turns") " "$log"
}
arrived() {
  wc -l < "$work/arrived"
}
refused() {
  local before
  before="$(arrived)"
  check "$1" "$2" "$3"
  check "$1: nothing is sent on" "$before" "$(arrived)"
}

real_certificate "DNS:*.googleapis.com"
: > "$work/arrived"
far_side
way_out
ln -sfn "$dir/box" /run/factory/out
"$dir/box/haproxy/ld-linux-x86-64.so.2" --library-path "$dir/box/haproxy" "$dir/box/haproxy/haproxy" -db -f "$dir/box/bridge.cfg" > "$work/bridge" 2>&1 &
bridge=$!
wait_for bash -c ': < /dev/tcp/127.0.0.1/443'

check "a listed request comes through" 200 "$(ask "$sign" /token -d a=b)"
check "to the right name" "$sign" "$(jq -r .name "$work/arrived" | tail -n 1)"
check "in HTTP/1.1, though the server offers HTTP/2 first" http/1.1 "$(jq -r .speaks "$work/arrived" | tail -n 1)"
check "a query goes along" 200 "$(ask "$sign" '/token?with=made-up-query' -d a=b -H 'Authorization: made-up-header')"
settled
check "and is not in the log, nor is a header" 0 "$(grep -c made-up "$log" || true)"
refused "another path" 403 "$(ask "$sign" /other -d a=b)"
refused "another method" 403 "$(ask "$sign" /token)"
refused "the path of another name" 403 "$(ask "$sign" /oauth2/v2/userinfo)"
refused "the name with a final dot" 403 "$(ask "$sign" /token -d a=b -H "Host: $sign.")"
refused "the name with another port" 403 "$(ask "$sign" /token -d a=b -H "Host: $sign:8443")"
refused "an address as the name" 403 "$(ask "$sign" /token -d a=b -H 'Host: 127.0.0.1')"
refused "a greeting without a name" 000 "$(ask 127.0.0.1 /token -d a=b)"
refused "no encryption" 000 "$(curl -s -m 5 --connect-to ::127.0.0.1:443 -o /dev/null -w '%{http_code}' "http://$sign:443/token" -d a=b || true)"
refused "a head of 20,000 bytes" 431 "$(ask "$sign" /token -d a=b -H "X-Long: $(printf 'a%.0s' {1..20000})")"
check "the name in capitals is the same name" 200 "$(ask "$sign" /token -d a=b -H "Host: OAUTH2.googleapis.com")"
check "and arrives in small letters" "host: $sign" "$(tail -n 1 "$work/arrived" | jq -r .head | tr -d '\r' | grep -i '^host:' | sed 's/^H/h/')"
refused "a name that is not listed" 000 "$(ask "$other" /token -d a=b)"
refused "an unlisted name behind a listed greeting" 403 "$(ask "$sign" /token -d a=b -H "Host: $other")"
refused "another listed name behind the greeting" 403 "$(ask "$sign" /v1internal:loadCodeAssist -d a=b -H "Host: $model")"
refused "dots in the path" 403 "$(ask "$sign" /x/../token -d a=b)"
refused "a percent sign in the path" 403 "$(ask "$sign" /%74oken -d a=b)"
for method in uploadMedia recordTrajectoryAnalytics fetchFromTrawlerCache streamProxyCommand loadCodeAssistant; do
  refused "the service's method $method" 403 "$(ask "$model" "/v1internal:$method" -d a=b)"
done
refused "no telemetry" 000 "$(ask play.googleapis.com /log -d a=b)"
refused "a body over 16 MiB" 413 "$(ask "$sign" /token -H 'Content-Length: 16777217' -H 'Expect:' -d a=b)"

start="POST /token HTTP/1.1\r\nHost: $sign\r\n"
refused "a length beside chunks" 411 "$(raw "${start}Content-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabc\r\n0\r\n\r\n")"
refused "a body in chunks" 411 "$(ask "$model" /v1internal:generateContent -H 'Transfer-Encoding: chunked' -d a=b)"
refused "two names" 400 "$(raw "${start}Host: $other\r\nContent-Length: 0\r\n\r\n")"
refused "two lengths" 400 "$(raw "${start}Content-Length: 0\r\nContent-Length: 5\r\n\r\nhello")"
refused "a length with a sign" 400 "$(raw "${start}Content-Length: +3\r\n\r\nabc")"
refused "two transfer codings" 400 "$(raw "${start}Transfer-Encoding: chunked\r\nTransfer-Encoding: identity\r\n\r\n0\r\n\r\n")"
refused "a folded name" 400 "$(raw "POST /token HTTP/1.1\r\nHost: $sign\r\n .example.org\r\nContent-Length: 0\r\n\r\n")"
refused "a space before the colon" 400 "$(raw "POST /token HTTP/1.1\r\nHost : $sign\r\nContent-Length: 0\r\n\r\n")"
refused "an unlisted address in the request line" 400 "$(raw "POST https://$other/token HTTP/1.1\r\nHost: $sign\r\nContent-Length: 0\r\n\r\n")"
web=www.googleapis.com
switch="GET /oauth2/v2/userinfo HTTP/1.1\r\nHost: $web\r\n"
behind="GET /secret HTTP/1.1\r\nHost: $other\r\n\r\n"
refused "another protocol asked for" 400 "$(raw "${switch}Connection: Upgrade\r\nUpgrade: x\r\n\r\n$behind" "$web")"
refused "websocket asked for" 400 "$(raw "${switch}Connection: Upgrade\r\nUpgrade: websocket\r\n\r\n$behind" "$web")"
check "the server changes the protocol unasked" 502 "$(raw "$switch\r\n$behind" "$web")"
check "what comes behind it does not arrive" 0 "$(grep -c secret "$work/arrived" || true)"
settled
check "the log names the reason of what could not be read" "0 yes" "$(grep -c Success "$log" || true) $(grep -q '^[0-9]* refused unread .* no-valid-request' "$log" && echo yes)"
refused "a tunnel" 403 "$(raw "CONNECT $other:443 HTTP/1.1\r\nHost: $other:443\r\n\r\n")"

second_version() {
  python3 -I - "$dir/box/ca.crt" "$model" << 'P'
import socket, ssl, struct, sys
name = sys.argv[2]
door = ssl.create_default_context(cafile=sys.argv[1]).wrap_socket(socket.create_connection(("127.0.0.1", 443), 5), server_hostname=name)
def frame(kind, flags, stream, load):
    return struct.pack(">I", len(load))[1:] + bytes([kind, flags]) + struct.pack(">I", stream) + load
def field(key, value):
    return b"\0" + bytes([len(key)]) + key.encode() + bytes([len(value)]) + value.encode()
head = field(":method", "POST") + field(":scheme", "https") + field(":path", "/v1internal:generateContent") + field(":authority", name)
try:
    door.sendall(b"PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n" + frame(4, 0, 0, b"") + frame(1, 4, 1, head) + frame(0, 0, 1, b"a" * 9000) + frame(0, 1, 1, b"b"))
    door.settimeout(3)
    print(door.recv(100).split(b"\r\n")[0].decode("latin-1").split(" ")[1])
except (OSError, IndexError):
    print("closed")
P
}
refused "HTTP/2 inside the connection" 400 "$(second_version)"
refused "a POST that states no length" 411 "$(raw "${start}\r\n")"

one_clean() {
  local before
  before="$(arrived)"
  check "$1: is repaired" 200 "$(raw "$2")"
  check "$1: exactly one request arrives" "$((before + 1))" "$(arrived)"
  check "$1: as it should be" "$3" "$(tail -n 1 "$work/arrived" | jq -c '[(.head | ascii_downcase | [scan("content-length|transfer-encoding|\r\n[ \t]")] | join(",")), .body]')"
}
one_clean "a folded line" "${start}X-A: b\r\n c: d\r\nContent-Length: 0\r\n\r\n" '["content-length",""]'
one_clean "bare line feeds" "POST /token HTTP/1.1\nHost: $sign\nContent-Length: 0\n\n" '["content-length",""]'
before="$(arrived)"
check "a request behind the first" 200 "$(raw "${start}Content-Length: 0\r\n\r\nGET /x HTTP/1.1\r\nHost: $other\r\n\r\n")"
check "only the first one arrives" "$((before + 1))" "$(arrived)"

head -c 3000000 /dev/zero > "$work/large"
begin="$SECONDS"
exec 7<> /dev/tcp/127.0.0.1/443
timeout 40 cat <&7 > /dev/null || true
exec 7>&-
[ $((SECONDS - begin)) -lt 35 ] || fail "a connection that says nothing stays open"
echo "out_test: a connection that says nothing is closed ok"
begin="$SECONDS"
mkfifo "$work/body_in.fifo"
{ printf '%b' "${start}Content-Length: 100\r\n\r\n"; . "$TESTTIME_UNTIL"; TESTTIME_HANG_TRIES=1700 testtime_hang; } > "$work/body_in.fifo" &
body_writer=$!
body_code="$(timeout 80 openssl s_client -quiet -connect 127.0.0.1:443 -servername "$sign" -CAfile "$dir/box/ca.crt" \
  < "$work/body_in.fifo" 2> /dev/null | head -n 1 | cut -d' ' -f2 || true)"
stop "$body_writer"
rm -f "$work/body_in.fifo"
check "a body that does not come" 400 "$body_code"
[ $((SECONDS - begin)) -lt 70 ] || fail "a body that does not come holds its place for $((SECONDS - begin)) s"
begin="$(date +%s)"
check "an answer after 60 s of silence comes through" 200 "$(ask "$model" /v1internal:fetchAdminControls -m 90 -d a=b)"
[ $(($(date +%s) - begin)) -ge 60 ] || fail "the slow answer was not slow"
settled
at="$(sed -n "s/^\([0-9]*\) passed 200 POST $model \/v1internal:fetchAdminControls .*/\1/p" "$log")"
check "its line has the time it came in, not the time it ended" yes "$([ "${at:-0}" -ge "$begin" ] && [ "$at" -le $((begin + 5)) ] && echo yes)"
ask "$sign" "/made-up-token-as-a-path" -X MADE-UP-METHOD > /dev/null
ask made-up-token-as-a-name /token > /dev/null
ask "$sign" /token -H "Host: made-up-token-as-a-host" > /dev/null
settled
check "the log says no text that is not on the list" 0 "$(grep -c -i -e made-up -e secret -e telemetry -e uploadMedia "$log" || true)"
known="$(sum_of "POST $model /v1internal:uploadMedia")"
check "but its sum, to compare" 1 "$(grep -c "^[0-9]* refused 403 not listed $known " "$log")"
check "3 MB come through" 200 "$(ask "$model" /v1internal:generateContent --data-binary "@$work/large")"
check "whole" 3000000 "$(tail -n 1 "$work/arrived" | jq .size)"
seen=0
for _ in $(seq 40); do
  [ "$(ask "$model" /v1internal:countTokens --data-binary "@$work/large")" != 403 ] || seen=$((seen + 1))
done
check "an answer before the end of the request is seen, 40 times" 40 "$seen"
begin="$(date +%s%N)"
curl -sN -m 20 --cacert "$dir/box/ca.crt" --connect-to ::127.0.0.1:443 "https://$model/v1internal:streamGenerateContent" -d a=b 2> /dev/null | head -n 1 > "$work/first" || true
check "the first part of a stream" "data: 0" "$(cat "$work/first")"
[ $((($(date +%s%N) - begin) / 1000000)) -lt 2500 ] || fail "the stream is held back"
wait_for grep -q 'streamGenerateContent' "$work/arrived"
clients=()
for turn in $(seq 40); do
  (curl -s -m 20 --cacert "$dir/box/ca.crt" --connect-to ::127.0.0.1:443 -o /dev/null -w '%{http_code}\n' "https://$sign/token" -d a=b > "$work/client.$turn") &
  clients+=($!)
done
wait "${clients[@]}"
check "40 clients at once" 40 "$(cat "$work"/client.* | grep -c '^200$')"

check "the container's folder holds one certificate and no key" "$dir/box/ca.crt" "$(grep -rlI -e '-----BEGIN' "$dir/box")"
check "it is a certificate" 0 "$(grep -c 'PRIVATE' "$dir/box/ca.crt" || true)"
check "nor can others read it" 700 "$(stat -c %a "$dir/private")"
sum="$(sha256sum < "$dir/box/ca.crt")"
stop "$out"
cp -r "$here" "$work/copy"
for text in "" "agy POST $sign /token/.*" "agy $sign /token" "POST $sign /token" "other POST $sign /token" "agy POST $sign /token extra"; do
  cp "$here/allowed.txt" "$work/copy/allowed.txt"
  [ -n "$text" ] && echo "$text" >> "$work/copy/allowed.txt" || : > "$work/copy/allowed.txt"
  code=0
  "$work/copy/factory-out" --dir "$work/other" --haproxy "$tree" --make > "$work/said" 2>&1 || code=$?
  check "a list with \"$text\": no start" "2 1" "$code $(grep -c 'allowed.txt is missing, empty or has a wrong line' "$work/said")"
done
grep -v '^claude ' "$here/allowed.txt" > "$work/copy/allowed.txt"
code=0
"$work/copy/factory-out" --dir "$work/other" --haproxy "$tree" --program claude --make > "$work/said" 2>&1 || code=$?
check "a program without a line: no start" "2 1" "$code $(grep -c 'allowed.txt has no line for claude' "$work/said")"
check "no way out: a clear end" 000 "$(ask "$sign" /token -d a=b)"
way_out --requests 3
check "a second start leaves the inner HAProxy alive" 0 "$(kill -0 "$bridge" 2> /dev/null; echo $?)"
check "a second start keeps the certificate" "$sum" "$(sha256sum < "$dir/box/ca.crt")"
codes=""
for _ in 1 2 3 4 5; do codes+="$(ask "$sign" /own-check) "; done
check "our question, before the count is full" "403 403 403 403 403 " "$codes"
codes=""
for _ in 1 2 3 4 5; do codes+="$(ask "$sign" /token -d a=b) "; done
check "the limit of requests: our questions did not count" "200 200 200 429 429 " "$codes"
check "at a full count our question is told so" 429 "$(ask "$sign" /own-check)"
check "again: asking does not change it" 429 "$(ask "$sign" /own-check)"
check "at a full count the sign-ins are still told" "3 0 0" "$(counts)"
check "a request that only looks like it is not told: another name" 403 "$(ask "$model" /own-check)"
check "another method" 403 "$(ask "$sign" /own-check -d a=b)"
check "our greeting, another host" 403 "$(ask "$sign" /own-check -H "Host: $model")"
settled
check "is in the log" 2 "$(grep -c '^[0-9]* refused 429 POST' "$log")"
stop "$out"
way_out --requests 3
codes=""
for _ in 1 2; do codes+="$(ask "$sign" /token -d a=b) "; done
codes+="$(ask "$model" /own-check) $(ask "$sign" /token -d a=b) $(ask "$sign" /own-check)"
check "a request that only looks like it counts as any other" "200 200 403 429 429" "$codes"
stop "$out"
way_out
check "a new way out has counted no sign-in" "0 0 0" "$(counts)"
signed_in "a sign-in that is answered" 200 "1 0 0" answer=200
signed_in "a 502 is no answer" 502 "2 1 0" answer=502
signed_in "nor is a 503" 503 "3 2 0" answer=503
signed_in "nor a 504" 504 "4 3 0" answer=504
signed_in "a 400 is a refusal, and ends the wait of those before" 400 "5 0 1" answer=400
signed_in "so is a 401" 401 "6 0 2" answer=401
signed_in "and a 403" 403 "7 0 3" answer=403
signed_in "a 500 is an answer, not a refusal" 500 "8 0 3" answer=500
signed_in "a server that stays silent gives no answer" 000 "9 1 3" silent
check "another path is no sign-in" "200 9 1 3" "$(ask "$model" /v1internal:loadCodeAssist -d answer=502) $(counts)"
check "nor is a sign-in that we refuse" "411 9 1 3" "$(ask "$sign" /token -H 'Transfer-Encoding: chunked' -d a=b) $(counts)"
stop "$out"
way_out
crowd=()
for _ in $(seq 200); do crowd+=(-o /dev/null "https://$sign/token"); done
curl -s -m 60 -Z --parallel-max 200 --parallel-immediate --cacert "$dir/box/ca.crt" --connect-to ::127.0.0.1:443 -d answer=200 \
  -w '%{http_code}\n' "${crowd[@]}" > "$work/crowd"
check "200 sign-ins at once come through" 200 "$(grep -c '^200$' "$work/crowd")"
check "and not one is lost from the counts" "200 0 0" "$(counts)"
stop "$out"
stop "$far"
way_out
signed_in "the real server is away" 503 "1 1 0" a=b
stop "$out"
way_out
settled
own="$(grep -c '^[0-9]* refused 403 own-check ' "$log" || true)"
check "what we ask before a start is refused" 403 "$(ask "$sign" /own-check)"
settled
check "and the log calls it our own" $((own + 1)) "$(grep -c '^[0-9]* refused 403 own-check ' "$log" || true)"
check "a request that only looks like it" 403 "$(ask "$model" /own-check)"
check "with another method" 403 "$(ask "$sign" /own-check -d a=b)"
check "with more behind it" 403 "$(ask "$sign" /own-check/more)"
settled
check "is not called our own" $((own + 1)) "$(grep -c '^[0-9]* refused 403 own-check ' "$log" || true)"
questions=()
for _ in $(seq 250); do questions+=("https://$sign/own-check"); done
curl -s -m 60 --cacert "$dir/box/ca.crt" --connect-to ::127.0.0.1:443 -o /dev/null "${questions[@]}"
settled
check "our question is logged 200 times an hour, not without end" 200 "$(($(grep -c '^[0-9]* refused 403 own-check ' "$log") - own))"
stop "$out"
vendor=api.anthropic.com
real_certificate "DNS:$vendor"
far_side
way_out --program claude
check "the names inside are those of this program" "$vendor" "$(sed -n 's/^127.0.0.1 //p' "$dir/box/hosts" | grep -v '^localhost$')"
check "Claude Code's request comes through" 200 "$(ask "$vendor" '/v1/messages?beta=true' -d a=b)"
check "to its vendor" "$vendor" "$(jq -r .name "$work/arrived" | tail -n 1)"
for path in / /v1/files /v1/messages/batches /v1/messages/count_tokens /v1/sessions /api/oauth/usage /api/hello; do
  refused "the vendor's $path" 403 "$(ask "$vendor" "$path" -d a=b)"
done
refused "a listed path with another method" 403 "$(ask "$vendor" /v1/messages)"
refused "another host behind its greeting" 403 "$(ask "$vendor" /v1/messages -d a=b -H "Host: $sign")"
refused "a name of the other program" 000 "$(ask "$sign" /token -d a=b)"
refused "a name of nobody" 000 "$(ask "$other" / -d a=b)"
check "our question goes to this name" 403 "$(ask "$vendor" /own-check)"
settled_at() { ask "$vendor" /settled > /dev/null; wait_for grep -q "^[0-9]* refused 403 not listed $(sum_of "GET $vendor /settled") " "$log"; }
own="$(grep -c '^[0-9]* refused 403 own-check ' "$log" || true)"
ask "$vendor" /own-check > /dev/null
settled_at
check "and the log calls it our own there too" $((own + 1)) "$(grep -c '^[0-9]* refused 403 own-check ' "$log" || true)"
stop "$out"
check "without --login the box gets no stand-in" none "$(cat "$dir/box/claude-token" 2> /dev/null || echo none)"
made=sk-ant-oat01-made_up_for_tests-0123456789-0123456789
echo "$made" > "$work/login"
no_login() {
  local code=0
  timeout 20 "$here/factory-out" --dir "$work/other" --haproxy "$tree" "${@:3}" > "$work/said" 2>&1 || code=$?
  check "$1" "2 1 0" "$code $(grep -c "$2" "$work/said") $(grep -c made_up "$work/said" || true)"
}
chmod 644 "$work/login"
no_login "a login that others can read: no start" "can be read by others" --program claude --login "$work/login"
chmod 600 "$work/login"
no_login "a login for agy: no start" "is for --program claude" --program agy --login "$work/login"
printf '%s\n%s\n' "$made" "$made" > "$work/two"
chmod 600 "$work/two"
no_login "a login of two lines: no start" "does not hold one token" --program claude --login "$work/two"
no_login "no login at the place: no start" "that can be read" --program claude --login "$work/none"
export secret=before
way_out --program claude --login "$work/login"
export -n secret
sent() { jq -r .head "$work/arrived" | tr -d '\r' | grep -i "^$1:" | tail -n "${2:-1}"; }
shown="$(cat "$dir/box/claude-token")"
check "the box gets a stand-in of the known form" 1 "$(grep -cE '^sk-ant-stand-in-[A-Za-z0-9_-]{32,500}$' <<< "$shown")"
: > "$work/arrived"
check "a request with the stand-in comes through" 200 "$(ask "$vendor" /v1/messages -d a=b -H "Authorization: Bearer $shown" -H 'x-api-key: other')"
check "with the login in its place, once" "Authorization: Bearer $made" "$(sent authorization 9 | sed 's/^a/A/')"
check "and no other key" "" "$(sent x-api-key || true)"
check "two headers of the box become one" "200 Bearer $made" "$(ask "$vendor" /v1/messages -d a=b -H 'Authorization: Bearer one' -H 'authorization: Bearer two') $(tail -n 1 "$work/arrived" | jq -r .head | tr -d '\r' | sed -n 's/^[Aa]uthorization: //p')"
refused "a closed path gets no login" 403 "$(ask "$vendor" /api/oauth/usage -d a=b)"
check "our own question does not show it" 0 "$(curl -s -D - --cacert "$dir/box/ca.crt" --connect-to ::127.0.0.1:443 "https://$vendor/own-check" | grep -c made_up || true)"
check "no file holds the login" "" "$(grep -rl made_up "$dir" "$work/said-by-out" || true)"
check "and no argument of a program" 0 "$(cat /proc/[0-9]*/cmdline 2> /dev/null | tr '\0' '\n' | grep -cFf "$work/login" || true)"
check "and it prints none under a trace" 0 "$(env SHELLOPTS=xtrace timeout 20 "$here/factory-out" --dir "$work/traced" --haproxy "$tree" --program claude --login "$work/login" --make 2>&1 | grep -c made_up || true)"
check "only the way out holds it" 1 "$(grep -l made_up /proc/[0-9]*/environ 2> /dev/null | wc -l)"
check "and once, though a caller exports a variable of the same name" 1 "$(tr '\0' '\n' < "/proc/$out/environ" | grep -c made_up)"
check "it writes no core file" 0 "$(awk '/^Max core file size/ {print $6}' "/proc/$out/limits")"
stop "$out"
way_out --program claude
check "the next start without --login takes the stand-in away" none "$(cat "$dir/box/claude-token" 2> /dev/null || echo none)"
check "and passes on what the box says" "200 Bearer own" "$(ask "$vendor" /v1/messages -d a=b -H 'Authorization: Bearer own') $(sent authorization | sed 's/^[^:]*: //')"
stop "$out"
stop "$far"
vendor=opencode.ai
talks=/inference/go/openai/v1/chat/completions
real_certificate "DNS:$vendor"
far_side
made=made_up_for_tests-0123456789
for form in 'a key"' 'short_made_up' 'made_up_for_tests:0123456789' 'OPENCODE_API_KEY="made_up_for_tests-0123456789"' 'KEY=made_up_for_tests-0123456789'; do
  echo "$form" > "$work/login"
  no_login "a key file with ${form%% *}: no start" "does not hold one token" --program opencode --login "$work/login"
done
for form in sk-ant-oat01-made_up_for_tests-0123456789 OPENCODE_API_KEY=sk-ant-oat01-made_up_for_tests-0123456789; do
  echo "$form" > "$work/login"
  no_login "a login of Claude as ${form%%-*}: no start" "holds a login of Claude and no key for OpenCode" --program opencode --login "$work/login"
done
echo "$made" > "$work/login"
echo "$made" > "$work/made"
no_login "OpenCode without --login: no start" "the model key stays outside of the box" --program opencode
chmod 644 "$work/login"
no_login "a key that others can read: no start" "can be read by others" --program opencode --login "$work/login"
chmod 600 "$work/login"
for form in "$made" "OPENCODE_API_KEY=$made"; do
  echo "$form" > "$work/login"
  way_out --program opencode --login "$work/login"
  check "the names inside are those of OpenCode" "$vendor" "$(sed -n 's/^127.0.0.1 //p' "$dir/box/hosts" | grep -v '^localhost$')"
  shown="$(cat "$dir/box/model.key")"
  check "the box gets a stand-in for the key, and no other" "1 none" \
    "$(grep -cE '^stand-in-[a-z-]{16,100}$' <<< "$shown") $(cat "$dir/box/claude-token" 2> /dev/null || echo none)"
  : > "$work/arrived"
  check "OpenCode's request comes through" 200 "$(ask "$vendor" "$talks" -d a=b -H "Authorization: Bearer $shown" -H 'x-api-key: other')"
  check "with the key in its place, once" "Authorization: Bearer $made" "$(sent authorization 9 | sed 's/^a/A/')"
  check "and no other key" "" "$(sent x-api-key || true)"
  check "no file holds the key" "" "$(grep -rl made_up "$dir" "$work/said-by-out" || true)"
  check "and no argument of a program" 0 "$(cat /proc/[0-9]*/cmdline 2> /dev/null | tr '\0' '\n' | grep -cFf "$work/made" || true)"
  for path in / /inference/go/openai/v1/responses /inference/go/openai/v1/models "$talks/more" /inference/openai/v1/chat/completions \
    /console/api/v2/config /auth /share; do
    refused "the vendor's $path" 403 "$(ask "$vendor" "$path" -d a=b)"
  done
  refused "the listed path with another method" 403 "$(ask "$vendor" "$talks")"
  refused "the list of models of another name" 000 "$(ask models.opencode.ai /experimental/v2.0/api.json)"
  refused "a name of the first program" 000 "$(ask "$sign" /token -d a=b)"
  check "our question goes to this name" 403 "$(ask "$vendor" /own-check)"
  stop "$out"
done
stop "$far"
real_certificate "DNS:*.googleapis.com"
way_out
check "agy's way out in the same place takes the stand-in away" none "$(cat "$dir/box/model.key" 2> /dev/null || echo none)"
kill -KILL "$out"
wait "$out" 2> /dev/null || true
check "killed hard, it leaves its socket behind" 0 "$(test -S "$dir/box/out.sock"; echo $?)"
check "and the inner port still opens" 0 "$( (: < /dev/tcp/127.0.0.1/443) 2> /dev/null; echo $?)"
check "but nobody answers" 000 "$(ask "$sign" /own-check -m 5)"
real_certificate "DNS:other.example"
far_side
way_out
before="$(arrived)"
check "a server with another name's certificate" 503 "$(ask "$sign" /token -d a=b)"
check "gets nothing" "$before" "$(arrived)"
stop "$far"
stop "$out"
real_certificate "DNS:*.googleapis.com"
way_out
real_certificate "DNS:*.googleapis.com"
far_side
check "a server with the right name and a certificate nobody signed" 503 "$(ask "$sign" /token -d a=b)"
check "gets nothing either" "$before" "$(arrived)"

settled
check "every line starts with its time" 0 "$(grep -cvE '^[0-9]{10} ' "$log" || true)"
unread="$(grep -c '^[0-9]* refused unread ' "$log" || true)"
first="$(head -n 1 "$log")"
lines="$(wc -l < "$log")"
for signal in TERM KILL KILL; do
  for _ in 1 2 3 4; do ask "$sign" /kept > /dev/null; done
  kill "-$signal" "$out"
  wait "$out" 2> /dev/null || true
  way_out
done
settled
check "three more starts on one log: every request is in it, whole" 12 "$(grep -cE "^[0-9]* refused 403 not listed $(sum_of "GET $sign /kept") [0-9]+$" "$log")"
check "with everything from before" "$first $((lines + 13))" "$(head -n 1 "$log") $(wc -l < "$log")"
stop "$out"
way_out
python3 -I "$here/tests/flood.py" "$dir/box" "$sign" 3000 700
lines_of() {
  grep -c "^[0-9]* refused $1 " "$log" || true
}
sum="$(sum_of "GET $sign /flood")"
wait_for grep -q "^[0-9]* refused unread" "$log"
sleep 1
check "3,000 refused requests on one connection: 1,200 lines" 1200 "$(lines_of "403 not listed $sum")"
check "700 connections at once: 600 are taken" 599 "$(($(lines_of unread) - unread))"
stop "$out"
way_out --requests 100000
lines="$(grep -c "^[0-9]* refused 403 not listed $sum [0-9]*$" "$log")"
for _ in $(seq 20); do
  clients=()
  for _ in $(seq 8); do
    python3 -I "$here/tests/flood.py" "$dir/box" "$sign" 125 0 &
    clients+=($!)
  done
  wait "${clients[@]}"
  settled
done
check "8 clients at once, 20 times 1,000 requests, which fit into the pipe: every line is there, whole" 20000 \
  "$(($(grep -c "^[0-9]* refused 403 not listed $sum [0-9]*$" "$log") - lines))"
stop "$out"
child_of() {
  local list
  list="$(cat "/proc/$1/task/$1/children")"
  echo "${list%% *}"
}
cat_of() {
  local each
  for each in $(cat "/proc/$1/task/$1/children"); do
    [ "$(cat "/proc/$each/comm" 2> /dev/null)" != cat ] || echo "$each"
  done
}
gone() {
  ! kill -0 "$1" 2> /dev/null
}
tells_signals() {
  kill() {
    [ "$1" != -TERM ] || echo "kill -TERM" >&2
    builtin kill "$@"
  }
  export -f kill
  way_out
  unset -f kill
  writer="$(child_of "$out")"
}
signals() {
  grep -c '^kill -TERM' "$work/said-by-out" || true
}
mv "$log" "$work/kept"
ln -s /dev/full "$log"
tells_signals
ask "$sign" /own-check > /dev/null
wait_for gone "$out"
check "a log that cannot be written ends the way out" "000 1" "$(ask "$sign" /own-check -m 5) $(signals)"
tells_signals
kill -STOP "$(cat_of "$writer")"
ask "$sign" /own-check > /dev/null
stopped="$(cat_of "$writer")"
kill -KILL "$out"
wait "$out" 2> /dev/null || true
kill -CONT "$stopped"
wait_for gone "$writer"
check "when HAProxy is gone already, nobody gets a signal" 1 "$(signals)"
rm "$log"
mv "$work/kept" "$log"
tells_signals
check "with a log that can be written it works" 403 "$(ask "$sign" /own-check)"
kill -KILL "$(cat_of "$writer")"
wait_for gone "$out"
check "a writer that is killed ends the way out" "000 2" "$(ask "$sign" /own-check -m 5) $(signals)"
for signal in TERM KILL; do
  tells_signals
  kill "-$signal" "$out"
  wait "$out" 2> /dev/null || true
  wait_for gone "$writer"
  check "ended by $signal, its writer ends too and sends nothing" 2 "$(signals)"
done
check "nothing was said about lost lines so far" 0 "$(grep -c '^[0-9]* LOST' "$log" || true)"
way_out --requests 100000
settled
lines="$(wc -l < "$log")"
stopped="$(cat_of "$(child_of "$out")")"
kill -STOP "$stopped"
python3 -I "$here/tests/flood.py" "$dir/box" "$sign" 5000 0
said_lost() {
  sed -n 's/^[0-9]* LOST \([0-9]*\) lines .*/\1/p' "$log" | tail -n 1
}
lost_is_said() {
  [ -n "$(said_lost)" ]
}
TESTTIME_UNTIL_TRIES=30 TESTTIME_UNTIL_STEP=1 testtime_until lost_is_said || true
missing="$(said_lost)"
check "a writer that hangs: the log says that lines are lost" yes "$([ "${missing:-0}" -gt 1000 ] && echo yes)"
check "and so does the service's own output" 1 "$(grep -c "^factory-out: $missing lines of this log" "$work/said-by-out" || true)"
kill -CONT "$stopped"
settled
kept="$(tail -n "+$((lines + 1))" "$log" | grep -c "^[0-9]* refused 403 not listed $sum " || true)"
check "the lost ones and the kept ones are all" 5000 "$((missing + kept))"
sleep 12
check "it is said once, not at every look" 1 "$(grep -c '^[0-9]* LOST' "$log")"
kill -STOP "$out"
sleep 50
kill -CONT "$out"
sleep 12
check "HAProxy does not answer: that is said once, and nothing new when it answers again" "1 2" "$(grep -c '^[0-9]* LOST unknown' "$log") $(grep -c '^[0-9]* LOST' "$log")"
check "others cannot ask for the count" 600 "$(stat -c %a "$dir/private/lost.sock")"
stop "$out"
truncate -s 33554432 "$log"
way_out
settled
check "a log of 32 MiB is written on" 1 "$(find "$dir/private" -name 'requests.log*' | wc -l)"
for turn in 1 2; do
  stop "$out"
  truncate -s 33554532 "$log"
  way_out
  settled
  check "a larger one is moved aside, turn $turn" "33554532 1 2" \
    "$(stat -c %s "$log.old") $(wc -l < "$log") $(find "$dir/private" -name 'requests.log*' | wc -l)"
done

place_ask() {
  curl -s -m 3 --unix-socket "$work/place$1/box/out.sock" --cacert "$work/place$1/box/ca.crt" -o /dev/null -w '%{http_code}' \
    "https://$sign/token" -d a=b || true
}
place_start() {
  "$here/factory-out" --dir "$work/place$1" --haproxy "$tree" --to 127.0.0.1:9443 --roots "$work/real.crt" >> "$work/said-by-out" 2>&1 &
  places[$1]=$!
  wait_for test -S "$work/place$1/box/out.sock"
}
declare -a places
place_start 1
place_start 2
trap 'kill $far $out $bridge "${places[@]}" 2> /dev/null; rm -rf "$work"' EXIT
check "two places side by side" "200 200" "$(place_ask 1) $(place_ask 2)"
python3 -I -c '
import os, socket, sys
held = []
for _ in range(200):
    one = socket.socket(socket.AF_UNIX)
    one.connect(sys.argv[1])
    held.append(one)
print(len(held), flush=True)
read_fd, _ = os.pipe()
os.read(read_fd, 1)
' "$work/place1/box/out.sock" > "$work/held" &
holder=$!
wait_for grep -q '^200$' "$work/held"
sleep 1
check "200 connections that say nothing fill one place only" "000 200" "$(place_ask 1) $(place_ask 2)"
kill "$holder"
wait "$holder" 2> /dev/null || true
wait_for bash -c "[ \"\$(curl -s -m 3 --unix-socket '$work/place1/box/out.sock' --cacert '$work/place1/box/ca.crt' -o /dev/null -w '%{http_code}' https://$sign/token -d a=b)\" = 200 ]"
python3 -I "$here/tests/flood.py" "$work/place1/box" "$sign" 3000 0
check "3,000 refused requests use up one place's hour only" "429 200" "$(place_ask 1) $(place_ask 2)"
python3 -I "$here/tests/flood.py" "$work/place1/box" "$sign" 0 700 &
flooder=$!
check "700 connections at once on one place leave the other alone" 200 "$(place_ask 2)"
wait "$flooder" 2> /dev/null || true
check "and after them" 200 "$(place_ask 2)"
kill -KILL "${places[1]}"
wait "${places[1]}" 2> /dev/null || true
check "one place killed hard, the other goes on" "000 200" "$(place_ask 1) $(place_ask 2)"
check "each place has its own log, every line with its time" "0 0" \
  "$(grep -cvE '^[0-9]{10} ' "$work/place1/private/requests.log" || true) $(grep -cvE '^[0-9]{10} ' "$work/place2/private/requests.log" || true)"
kill "${places[2]}"
wait "${places[2]}" 2> /dev/null || true
echo "out_test: ok"
