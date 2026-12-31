#!/usr/bin/env bash
# tools/quietpush/tests/standin.sh: one script that plays openssl and curl.
set -u
name="${0##*/}"
log() { printf 'standin %s %s\n' "$name" "$1" >> "${0%/*}/standin.log"; }
fail() { printf 'standin %s: %s\n' "$name" "$1" >&2; exit 1; }

emit_pubkey() {
  printf '\x30\x59\x30\x13\x06\x07\x2a\x86\x48\xce\x3d\x02\x01\x06\x08\x2a\x86\x48\xce\x3d\x03\x01\x07\x03\x42\x00\x04'
  printf '\x20\x21\x22\x23\x24\x25\x26\x27\x28\x29\x2a\x2b\x2c\x2d\x2e\x2f\x30\x31\x32\x33\x34\x35\x36\x37\x38\x39\x3a\x3b\x3c\x3d\x3e\x3f'
  printf '\x40\x41\x42\x43\x44\x45\x46\x47\x48\x49\x4a\x4b\x4c\x4d\x4e\x4f\x50\x51\x52\x53\x54\x55\x56\x57\x58\x59\x5a\x5b\x5c\x5d\x5e\x5f'
}

emit_signature() { printf '\x30\x07\x02\x01\x2a\x02\x02\x00\x9b'; }

opt_value() {
  local key="$1" value="" index
  shift
  for ((index = 1; index < $#; index += 1)); do
    case "${!index}" in
      "$key") index=$((index + 1)); value="${!index}" ;;
    esac
  done
  printf '%s' "$value"
}

curl_ok() {
  case "$*" in
    "-q --noproxy * --proto =http -g -s -o /dev/null -w %{http_code} -X POST --connect-timeout 15 -m 30 --config -"|"-q --noproxy * --proto =https -g -s -o /dev/null -w %{http_code} -X POST --connect-timeout 15 -m 30 --config -") return 0 ;;
  esac
  return 1
}

curl_post() {
  local rest="" host_port="" host="" port="" path="" item line status_line code
  local headers=()
  while IFS= read -r line; do
    case "$line" in
      "url = "*) rest=${line#url = }; rest=${rest#\"}; rest=${rest%\"} ;;
      "header = "*) item=${line#header = }; item=${item#\"}; item=${item%\"}; headers+=("$item") ;;
    esac
  done
  rest=${rest#*://}
  case "$rest" in
    */*) path="/${rest#*/}"; host_port=${rest%%/*} ;;
    *) path="/"; host_port=$rest ;;
  esac
  case "$host_port" in
    *:*) host=${host_port%%:*}; port=${host_port##*:} ;;
    *) host=$host_port; port=80 ;;
  esac
  [ "$host" = "127.0.0.1" ] || fail "curl: no host 127.0.0.1"
  exec 2>/dev/null 3<>"/dev/tcp/127.0.0.1/$port" || exit 7
  printf 'POST %s HTTP/1.1\r\n' "$path" >&3
  printf 'Host: %s\r\n' "$host_port" >&3
  for item in "${headers[@]}"; do printf '%s\r\n' "$item" >&3; done
  printf '\r\n' >&3
  IFS= read -r status_line <&3
  exec 3>&- 3<&-
  set -- $status_line
  code=$2
  printf '%s' "$code"
}

if [ "$name" = openssl ]; then
  log "$1"
  case "$1" in
    genpkey)
      out=$(opt_value -out "$@")
      [ -n "$out" ] || fail "genpkey needs -out"
      printf 'standin key\n' > "$out"
      ;;
    pkey)
      key=$(opt_value -in "$@")
      [ -s "$key" ] || fail "pkey: key"
      emit_pubkey
      ;;
    dgst)
      key=$(opt_value -sign "$@")
      [ -s "$key" ] || fail "dgst: key"
      while IFS= read -r line; do :; done
      emit_signature
      ;;
    *) fail "openssl $1" ;;
  esac
  exit 0
fi
log "$1"
curl_ok "$@" || fail "curl: options"
curl_post
