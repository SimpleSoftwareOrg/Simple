#!/usr/bin/env bash
set -euo pipefail
usage="usage: out_test.sh HAPROXY-TREE (in a container without network, where /run/factory can be written)"
[ "$#" = 1 ] && [ -x "$1/usr/sbin/haproxy" ] && [ -w /run/factory ] || { echo "$usage" >&2; exit 2; }
here="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
tree="$1"
work="$(mktemp -d)"
dir="$work/out"
far="" out="" bridge=""
trap 'kill $far $out $bridge 2> /dev/null; rm -rf "$work"' EXIT
sign=oauth2.googleapis.com
model=daily-cloudcode-pa.googleapis.com
other=storage.googleapis.com
export no_proxy='*'

fail() {
  echo "out_test: $*" >&2
  tail -n 5 "$work/log" >&2 || true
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
  for _ in $(seq 100); do
    ! "$@" 2> /dev/null || return 0
    sleep 0.1
  done
  fail "nothing answers: $*"
}
far_side() {
  python3 -I "$here/tests/far_side.py" "$work/real.pem" "$work/arrived" &
  far=$!
  wait_for bash -c ': < /dev/tcp/127.0.0.1/9443'
}
way_out() {
  rm -f "$dir/box/out.sock"
  "$here/factory-out" --dir "$dir" --haproxy "$tree" --to 127.0.0.1:9443 --roots "$work/real.crt" "$@" > "$work/log" 2>&1 &
  out=$!
  wait_for test -S "$dir/box/out.sock"
}
stop() {
  kill "$1"
  wait "$1" 2> /dev/null || true
}
ask() {
  local name="$1" path="$2"
  shift 2
  curl -s -m 20 --path-as-is --cacert "$dir/box/ca.crt" --connect-to ::127.0.0.1:443 -o "$work/answer" -w '%{http_code}' "https://$name$path" "$@" || true
}
raw() {
  printf '%b' "$1" | timeout 5 openssl s_client -quiet -connect 127.0.0.1:443 -servername "${2:-$sign}" -CAfile "$dir/box/ca.crt" 2> /dev/null \
    | head -n 1 | cut -d' ' -f2 || true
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
check "a query goes along" 200 "$(ask "$sign" '/token?with=made-up-query' -d a=b -H 'Authorization: made-up-header')"
check "and is not in the log, nor is a header" 0 "$(grep -c made-up "$work/log" || true)"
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
check "the log names the reason of what could not be read" "0 yes" "$(grep -c Success "$work/log" || true) $(grep -q '^refused unread .* no-valid-request' "$work/log" && echo yes)"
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
check "a body that does not come" 400 "$(timeout 80 openssl s_client -quiet -connect 127.0.0.1:443 -servername "$sign" -CAfile "$dir/box/ca.crt" \
  < <(printf '%b' "${start}Content-Length: 100\r\n\r\n"; exec sleep 85) 2> /dev/null | head -n 1 | cut -d' ' -f2 || true)"
[ $((SECONDS - begin)) -lt 70 ] || fail "a body that does not come holds its place for $((SECONDS - begin)) s"
check "an answer after 60 s of silence comes through" 200 "$(ask "$model" /v1internal:fetchAdminControls -m 90 -d a=b)"
ask "$sign" "/made-up-token-as-a-path" -X MADE-UP-METHOD > /dev/null
ask made-up-token-as-a-name /token > /dev/null
ask "$sign" /token -H "Host: made-up-token-as-a-host" > /dev/null
check "the log says no text that is not on the list" 0 "$(grep -c -i -e made-up -e secret -e telemetry -e uploadMedia "$work/log" || true)"
known="$(printf 'POST %s /v1internal:uploadMedia' "$model" | sha256sum | head -c 16 | tr a-f A-F)"
check "but its sum, to compare" 1 "$(grep -c "^refused 403 not listed $known " "$work/log")"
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
sleep 3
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
for text in "" "POST $sign /token/.*" "$sign /token" "POST $sign /token extra"; do
  cp "$here/allowed.txt" "$work/copy/allowed.txt"
  [ -n "$text" ] && echo "$text" >> "$work/copy/allowed.txt" || : > "$work/copy/allowed.txt"
  code=0
  "$work/copy/factory-out" --dir "$work/other" --haproxy "$tree" --make > "$work/said" 2>&1 || code=$?
  check "a list with \"$text\": no start" "2 1" "$code $(grep -c 'allowed.txt is missing, empty or has a wrong line' "$work/said")"
done
check "no way out: a clear end" 000 "$(ask "$sign" /token -d a=b)"
way_out --requests 3
check "a second start leaves the inner HAProxy alive" 0 "$(kill -0 "$bridge" 2> /dev/null; echo $?)"
check "a second start keeps the certificate" "$sum" "$(sha256sum < "$dir/box/ca.crt")"
codes=""
for _ in 1 2 3 4 5; do codes+="$(ask "$sign" /token -d a=b) "; done
check "the limit of requests" "200 200 200 429 429 " "$codes"
check "is in the log" 2 "$(grep -c '^refused 429 POST' "$work/log")"
stop "$out"
stop "$far"
way_out
check "the real server is away" 503 "$(ask "$sign" /token -d a=b)"
check "what we ask before a start is refused" 403 "$(ask "$sign" /own-check)"
check "and the log calls it our own" 1 "$(grep -c '^refused 403 own-check ' "$work/log" || true)"
check "a request that only looks like it" 403 "$(ask "$model" /own-check)"
check "with another method" 403 "$(ask "$sign" /own-check -d a=b)"
check "with more behind it" 403 "$(ask "$sign" /own-check/more)"
check "is not called our own" 1 "$(grep -c 'own-check' "$work/log" || true)"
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
echo "out_test: ok"
