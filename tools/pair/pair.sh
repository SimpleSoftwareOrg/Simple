#!/usr/bin/env bash
# pair.sh CLUBD CLUB_HOST CLUB_SO EVENTS FILE_TEST: compare clubd and club_host+club.so under systemd.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
# The PAIR_ words are for its test. Root, who removes folders here, takes none from outside.
(( EUID != 0 )) || for word in "${!PAIR_@}"; do unset "$word"; done
PLACE="${PAIR_PLACE:-/srv/club-pair}" STATE_ROOT="${PAIR_STATE_ROOT:-/var/lib}"
PROC_ROOT="${PAIR_PROC_ROOT:-/proc}" CASES_FILE="${PAIR_CASES:-$HERE/cases.tsv}"
PORT_CLUBD="${PAIR_PORT_CLUBD:-18437}" PORT_HOST="${PAIR_PORT_HOST:-18438}"
SECRET="madeup-9Pz13BvCuy-7Qe91LmZ" CALLER="caller16@example.org"
CREDENTIALS=$'ACCESS_ISSUER=https://127.0.0.1\nACCESS_AUDIENCE=made-up\nACCESS_MODE=log\nCLUB_OWNERS=caller16@example.org\nVIVA_API_KEY=madeup-9Pz13BvCuy-7Qe91LmZ\nVIVA_API_KEY_HOSTS=www.vivapayments.com\nVIVA_MERCHANT_ID=00000000-0000-4000-8000-000000000000\nVIVA_MERCHANT_ID_HOSTS=www.vivapayments.com\n'
SETTINGS=(User=nobody UMask=0077 NoNewPrivileges=yes CapabilityBoundingSet= AmbientCapabilities= RestrictSUIDSGID=yes ProtectSystem=strict ProtectHome=yes PrivateTmp=yes PrivateDevices=yes ProtectProc=invisible ProcSubset=pid ProtectKernelTunables=yes ProtectKernelModules=yes ProtectKernelLogs=yes ProtectControlGroups=yes ProtectClock=yes ProtectHostname=yes RestrictNamespaces=yes RestrictRealtime=yes LockPersonality=yes MemoryDenyWriteExecute=yes RemoveIPC=yes SystemCallArchitectures=native SystemCallErrorNumber=EPERM RestrictAddressFamilies=AF_INET IPAddressDeny=any IPAddressAllow=localhost LimitCORE=0 LimitNOFILE=128 TasksMax=8 MemoryMax=320M "SystemCallFilter=@system-service" "SystemCallFilter=~@privileged @resources")
NAMES=(clubd club_host)
LOOKS=(Umask NoNewPrivs Seccomp Threads SigBlk SigIgn SigCgt CapInh CapPrm CapEff CapBnd CapAmb)
ALL_LOOKS=("${LOOKS[@]}" "its memory can be read" "writable and executable" "limits" "listens on" "state folder")
LISTENS="0A" FILE_MAX=$((16 << 20)) FILE_LARGE=$((14 << 20)) MOST_REFUSED=12 LABEL_DIGITS=12
STAMPS_APART=2 HOUR=3600 HOUR_REST=60
READY_TRIES="${PAIR_READY_TRIES:-600}" READY_PAUSE="${PAIR_READY_PAUSE:-0.1}"
SETTLE_PAUSE="${PAIR_SETTLE_PAUSE:-0.25}" PAUSES_LEFT="${PAIR_PAUSES:-80}"
CURL_BIN="${PAIR_CURL:-curl}" SYSTEMCTL_BIN="${PAIR_SYSTEMCTL:-systemctl}"
SYSTEMD_RUN_BIN="${PAIR_SYSTEMD_RUN:-systemd-run}" JOURNALCTL_BIN="${PAIR_JOURNALCTL:-journalctl}"
AWK_BIN="${PAIR_AWK:-awk}" SETPRIV_BIN="${PAIR_SETPRIV:-setpriv}" CHOWN_ENABLED="${PAIR_CHOWN:-1}"
FAULTS=0 WORK="" PAGE_TMP="" TOKEN="" CLEANED=0 STARTED=()

fault() { FAULTS=$((FAULTS + 1)); printf 'DIFFERENT: %s\n' "$1"; }
port_of() { if [[ "$1" == "clubd" ]]; then printf '%s' "$PORT_CLUBD"; else printf '%s' "$PORT_HOST"; fi; }
pair_now() { if [[ -n "${PAIR_NOW:-}" ]]; then printf '%s' "$PAIR_NOW"; else date +%s; fi; }
pair_sleep() { "${PAIR_SLEEP_CMD:-sleep}" "$1"; }
write_atomic() { local tmp="${1}.tmp.$$"; cat >"$tmp" && chmod "$2" "$tmp" && mv -f -- "$tmp" "$1"; }

make_token() {
  local h p s
  h="$(printf '{"alg":"RS256","kid":"none"}' | base64 -w0 | tr '+/' '-_' | tr -d '=')"
  p="$(printf '{"email": %s}' "$(jq -Rn --arg m "$1" '$m')" | base64 -w0 | tr '+/' '-_' | tr -d '=')"
  s="$(printf 'xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx' | base64 -w0 | tr '+/' '-_' | tr -d '=')"
  printf '%s.%s.%s' "$h" "$p" "$s"
}

single_so_name() {
  local found=() entry
  shopt -s nullglob
  for entry in "$PLACE/app"/*.so; do found+=("${entry##*/}"); done
  shopt -u nullglob
  (( ${#found[@]} == 1 )) && printf '%s' "${found[0]}"
}

validate_cases() {
  [[ -f "$1" && -r "$1" ]] || { printf 'cases table missing or unreadable: %s\n' "$1" >&2; return 2; }
  jq -Rs '
    if length == 0 or (endswith("\n") | not) then error("empty or missing trailing newline")
    else split("\n")[:-1] | if length == 0 then error("no rows") else . end | to_entries[]
      | (.key + 1) as $r | .value as $l
      | if ($l | contains("\r")) then error("row \($r): carriage return")
        else ($l | split("\t")) as $c
        | if ($c | length) != 4 or ($c[0] != "write" and $c[0] != "read") or ($c[1] | length) == 0 or ($c[2] | length) == 0 then error("row \($r): bad columns")
          elif (($c[3] | fromjson) | type) != "object" then error("row \($r): params must be object") else empty end end end
  ' -- "$1" || { printf 'invalid cases table: %s\n' "$1" >&2; return 2; }
}

pair_cleanup() {
  (( CLEANED == 0 )) || return 0
  CLEANED=1
  local name path rc=0
  for name in "${STARTED[@]}"; do "$SYSTEMCTL_BIN" stop "club-pair-$name" || rc=$?; done
  for path in "$PLACE" "$STATE_ROOT/club-pair-clubd" "$STATE_ROOT/club-pair-club_host" "$PAGE_TMP" "$WORK"; do
    [[ -n "$path" && ( -e "$path" || -L "$path" ) ]] && { rm -rf -- "$path" || rc=$?; }
  done
  return "$rc"
}

on_signal() { local code="$1" rc=0; pair_cleanup || rc=$?; trap - EXIT; exit "$(( code != 0 ? code : rc ))"; }

lay_out() {
  local digest name folder
  rm -rf -- "$PLACE"; mkdir -m 0755 -- "$PLACE" "$PLACE/app"
  cp -- "$1" "$PLACE/clubd"; cp -- "$2" "$PLACE/club_host"; cp -- "$5" "$PLACE/file_test"
  chmod 0755 -- "$PLACE/clubd" "$PLACE/club_host" "$PLACE/file_test"
  digest="$(sha256sum <"$3" | cut -d' ' -f1)"
  cp -- "$3" "$PLACE/app/${digest}.so"
  printf 'order 1\nnumber 1\ndigest %s\n' "$digest" | write_atomic "$PLACE/app/order" 0644
  for name in "${NAMES[@]}"; do
    folder="$STATE_ROOT/club-pair-$name"
    rm -rf -- "$folder"; mkdir -m 0700 -- "$folder"
    cp -- "$4" "$folder/events.raw"; chmod 0600 -- "$folder/events.raw"
    if [[ "$CHOWN_ENABLED" == "1" ]]; then chown nobody -- "$folder" "$folder/events.raw"; fi
  done
  printf '%s' "$CREDENTIALS" | write_atomic "$PLACE/credentials" 0600
}

say_size() {
  local size; size="$(stat -c '%s' -- "$1")"
  printf 'club.so has %s bytes; a host takes at most %s\n' "$size" "$FILE_MAX"
  (( size >= FILE_LARGE )) && printf '::warning::club.so has %s bytes, and a host refuses more than %s: make it smaller before it gets there\n' "$size" "$FILE_MAX"
  return 0
}

has_page_marker() {
  local has_nl=0
  [[ -s "$1" && "$(tail -c 1 -- "$1" | wc -l)" -eq 1 ]] && has_nl=1
  LC_ALL=C "$AWK_BIN" -v want="$2" -v has_nl="$has_nl" '{a[NR]=$0} END{last=has_nl?NR:NR-1; for(i=1;i<=last;i++) if(index(a[i],want)>0) exit 0; exit 1}' "$1"
}

compare_pages() {
  local so_name wanted rc=0 tail_err
  so_name="$(single_so_name)" || { fault "the pages: expected exactly one .so in $PLACE/app"; return 0; }
  wanted="${so_name:0:$LABEL_DIGITS}"; PAGE_TMP="$(mktemp -d)"
  if [[ "$CHOWN_ENABLED" == "1" ]]; then chown nobody -- "$PAGE_TMP"; fi
  (cd "$PAGE_TMP" && if [[ "$CHOWN_ENABLED" == "1" ]]; then
    exec "$SETPRIV_BIN" --reuid=nobody --regid=nogroup --clear-groups env -i "TMPDIR=$PAGE_TMP" "CLUB_APP_FOLDER=$PLACE/app" "$PLACE/file_test"
  else exec env -i "TMPDIR=$PAGE_TMP" "CLUB_APP_FOLDER=$PLACE/app" "$PLACE/file_test"; fi) >"$WORK/pages.out" 2>"$WORK/pages.err" || rc=$?
  rm -rf -- "$PAGE_TMP"; PAGE_TMP=""
  if (( rc == 0 )) && has_page_marker "$WORK/pages.err" "the application is app-${wanted}"; then
    printf 'the pages, the answers to an owner, the events and the states: the same\n'
  else
    tail_err="$(LC_ALL=C "$AWK_BIN" '{out=out (NR>1?"\n":"") $0} END{gsub(/^[[:space:]]+|[[:space:]]+$/,"",out); print substr(out,length(out)>=400?length(out)-399:1)}' "$WORK/pages.err")"
    fault "the pages, exit ${rc}: ${tail_err}"
  fi
}

ask() {
  local port payload rc=0 code
  port="$(port_of "$1")"
  payload="$(jq -cn --arg m "$2" --argjson p "$3" '{"jsonrpc":"2.0","id":1,"method":$m,"params":$p}')" || { : >"$4"; printf '0' >"$5"; return 1; }
  "$CURL_BIN" -sS --max-time 60 -o "$4" -w '%{http_code}' -X POST -H 'Content-Type: application/json' \
    -H 'Accept: application/json, text/event-stream' -H "Cf-Access-Jwt-Assertion: $TOKEN" \
    --data-binary "$payload" "http://127.0.0.1:${port}/mcp" >"$5" 2>"$WORK/curl.err" || rc=$?
  code="$(cat -- "$5")"
  if (( rc != 0 )) || [[ ! "$code" =~ ^[0-9]+$ ]]; then : >"$4"; printf '0' >"$5"; return 1; fi
  printf '%d' "$((10#$code))" >"$5"
}

start() {
  local name="$1" unit="club-pair-$1" setting sargs=() more=() port rc=0
  port="$(port_of "$name")"; for setting in "${SETTINGS[@]}"; do sargs+=(-p "$setting"); done
  [[ "$name" == "club_host" ]] && more=(--app-dir "$PLACE/app")
  "$SYSTEMCTL_BIN" reset-failed "$unit" 2>"$WORK/reset.err" || : # it is an error that nothing had failed before
  "$SYSTEMD_RUN_BIN" -q "--unit=$unit" "${sargs[@]}" -p "StateDirectory=$unit" -p "LoadCredential=made-up:${PLACE}/credentials" \
    "$PLACE/$name" serve "${more[@]}" --dir "$STATE_ROOT/$unit" --port "$port" --credentials "/run/credentials/${unit}.service/made-up" || rc=$?
  STARTED+=("$name"); (( rc == 0 )) || fault "$name failed to start (exit $rc)"
}

ready() {
  local name="$1" unit="club-pair-$1" try=0 state=""
  while (( try < READY_TRIES )); do
    try=$((try + 1))
    if ask "$name" "tools/list" "{}" "$WORK/ready.out" "$WORK/ready.code" && [[ "$(cat -- "$WORK/ready.code")" == "200" ]]; then return 0; fi
    state="$("$SYSTEMCTL_BIN" show -p ActiveState --value "$unit")"
    [[ "$state" == "failed" || "$state" == "inactive" ]] && break
    (( try < READY_TRIES )) && pair_sleep "$READY_PAUSE"
  done
  fault "${name} does not answer: $("$JOURNALCTL_BIN" -u "$unit" --no-pager -o cat -n 5)"; return 1
}

agree() {
  local re='[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}'
  local sre='s/[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9] [0-9][0-9]:[0-9][0-9]//g' rc1=0 rc2=0
  [[ "$1" != "0" && "$3" != "0" && "$1" == "$3" ]] || return 1
  cmp -s -- "$2" "$4" && return 0
  LC_ALL=C sed -E "$sre" -- "$2" >"$WORK/strip1" && LC_ALL=C sed -E "$sre" -- "$4" >"$WORK/strip2" || return 1
  cmp -s -- "$WORK/strip1" "$WORK/strip2" || return 1
  LC_ALL=C grep -aoE "$re" -- "$2" >"$WORK/ts1" || rc1=$?
  LC_ALL=C grep -aoE "$re" -- "$4" >"$WORK/ts2" || rc2=$?
  (( rc1 <= 1 && rc2 <= 1 )) || return 1
  LC_ALL=C "$AWK_BIN" -v max_diff="$STAMPS_APART" '
    function mins(s,  y,mo,d,h,mi,leap,a,y2,m2,jdn) {
      y=substr(s,1,4)+0; mo=substr(s,6,2)+0; d=substr(s,9,2)+0; h=substr(s,12,2)+0; mi=substr(s,15,2)+0
      if (y<1||mo<1||mo>12||d<1||d>31||h>23||mi>59||((mo==4||mo==6||mo==9||mo==11)&&d>30)) return -1
      if (mo==2) { leap=(y%4==0&&y%100!=0)||(y%400==0); if (d>28+leap) return -1 }
      a=int((14-mo)/12); y2=y+4800-a; m2=mo+12*a-3
      return (d+int((153*m2+2)/5)+365*y2+int(y2/4)-int(y2/100)+int(y2/400)-32045)*1440+h*60+mi
    }
    NR==FNR { v=mins($0); if (v<0) exit 1; t[FNR]=v; n1=FNR; next }
    { v=mins($0); if (v<0) exit 1; n2=FNR; if (n2>n1||v-t[n2]<-max_diff||v-t[n2]>max_diff) exit 1 }
    END { if (n1!=n2) exit 1 }' "$WORK/ts1" "$WORK/ts2"
}

diff_at() {
  local rc=0 pos l1 l2
  cmp -l -- "$1" "$2" >"$WORK/cmp.out" 2>"$WORK/cmp.err" || rc=$?
  (( rc <= 1 )) || { printf 'cmp failed: %s\n' "$(cat -- "$WORK/cmp.err")" >&2; return 1; }
  if [[ -s "$WORK/cmp.out" ]]; then
    pos="$("$AWK_BIN" 'NR==1{print $1}' "$WORK/cmp.out")"; printf '%d' "$((pos - 1))"
  else
    l1="$(stat -c '%s' -- "$1")"; l2="$(stat -c '%s' -- "$2")"; printf '%d' "$(( l1 < l2 ? l1 : l2 ))"
  fi
}

bytes_repr() {
  local start=$(( $2 > 40 ? $2 - 40 : 0 )) len=$(( $2 > 40 ? 80 : $2 + 40 ))
  od -An -v -tu1 -j "$start" -N "$len" -- "$1" | "$AWK_BIN" '
    BEGIN { printf "b\047" }
    { for (i=1; i<=NF; i++) { b=$i+0
        if (b==9) printf "\\t"; else if (b==10) printf "\\n"; else if (b==13) printf "\\r"
        else if (b==39) printf "\\\047"; else if (b==92) printf "\\\\"
        else if (b>=32 && b<=126) printf "%c", b; else printf "\\x%02x", b } }
    END { printf "\047" }'
}

ask_pair() {
  local r1=0 r2=0
  ask clubd "$1" "$2" "$WORK/l.body" "$WORK/l.code" || r1=$?
  ask club_host "$1" "$2" "$WORK/p.body" "$WORK/p.code" || r2=$?
  (( r1 <= 1 && r2 <= 1 ))
}

compare_answers() {
  local refused=0 total=0 count=0 line kind name method params rest s1 s2 at
  while IFS= read -r line; do
    kind="${line%%$'\t'*}"; rest="${line#*$'\t'}"; name="${rest%%$'\t'*}"
    rest="${rest#*$'\t'}"; method="${rest%%$'\t'*}"; params="${rest#*$'\t'}"
    count=$((count + 1)); ask_pair "$method" "$params"
    if [[ "$kind" == "read" ]]; then
      while ! agree "$(cat -- "$WORK/l.code")" "$WORK/l.body" "$(cat -- "$WORK/p.code")" "$WORK/p.body" && (( PAUSES_LEFT > 0 )); do
        PAUSES_LEFT=$((PAUSES_LEFT - 1)); pair_sleep "$SETTLE_PAUSE"; ask_pair "$method" "$params"
      done
    fi
    s1="$(cat -- "$WORK/l.code")"; s2="$(cat -- "$WORK/p.code")"; total=$((total + $(stat -c '%s' -- "$WORK/l.body")))
    LC_ALL=C grep -qF '"isError":true' -- "$WORK/l.body" && refused=$((refused + 1))
    if ! agree "$s1" "$WORK/l.body" "$s2" "$WORK/p.body"; then
      at="$(diff_at "$WORK/l.body" "$WORK/p.body")"
      fault "the answer to ${name}, status ${s1} and ${s2}, at byte ${at}: $(bytes_repr "$WORK/l.body" "$at") and $(bytes_repr "$WORK/p.body" "$at")"
    fi
  done <"$CASES_FILE"
  printf '%d requests, %d bytes of answers, %d refused by both; %d pauses left\n' "$count" "$total" "$refused" "$PAUSES_LEFT"
  (( refused <= MOST_REFUSED )) || fault "both refuse ${refused} requests, at most ${MOST_REFUSED} may be: what is refused compares nothing, so cure the requests in cases.tsv"
}

listeners() {
  local pid="$1" fd target inodes="" family
  shopt -s nullglob
  for fd in "$PROC_ROOT/$pid/fd"/*; do
    [[ -L "$fd" ]] || continue
    target="$(readlink -- "$fd")" || { [[ ! -L "$fd" ]] && continue; return 1; }
    [[ "$target" =~ ^socket:\[([0-9]+)\]$ ]] && inodes+="${BASH_REMATCH[1]}"$'\n'
  done
  shopt -u nullglob
  printf '%s' "$inodes" >"$WORK/inodes"; : >"$WORK/listeners"
  for family in tcp tcp6; do
    LC_ALL=C "$AWK_BIN" -v want="$LISTENS" '
      function hex(h,  i,v,o) { o=0; h=tolower(h); for(i=1;i<=length(h);i++){v=index("0123456789abcdef",substr(h,i,1))-1; o=o*16+v} return o }
      NR==FNR { if ($1!="") own[$1]=1; next }
      FNR>1 && $4==want && ($10 in own) { split($2,p,":"); a=""; for(i=length(p[1])-1;i>=1;i-=2) a=a (a==""?"":".") hex(substr(p[1],i,2)); printf "%s:%d\n",a,hex(p[2]) }
    ' "$WORK/inodes" "$PROC_ROOT/$pid/net/$family" >>"$WORK/listeners" || return 1
  done
  LC_ALL=C sort -- "$WORK/listeners"
}

process_looks() {
  local name="$1" out="$2" pid port uid hex_mode entry word
  pid="$("$SYSTEMCTL_BIN" show -p MainPID --value "club-pair-$name")"
  [[ "$pid" =~ ^[1-9][0-9]*$ ]] || { fault "$name has no valid pid: $pid"; return 1; }
  port="$(port_of "$name")"; mkdir -p -- "$out"
  for word in "${LOOKS[@]}"; do
    LC_ALL=C "$AWK_BIN" -v k="$word" 'match($0,/^[A-Za-z0-9_]+:[ \t]+/)&&substr($0,1,index($0,":")-1)==k{f=1;v=substr($0,RLENGTH+1)} END{printf "%s",f?v:"None"}' "$PROC_ROOT/$pid/status" >"$out/$word" || { fault "the status of $name cannot be read"; return 1; }
  done
  uid="$(stat -c '%u' -- "$PROC_ROOT/$pid/mem")" || { fault "the owner of the memory of $name cannot be read"; return 1; }
  if [[ "$uid" != "0" ]]; then printf 'True'; else printf 'False'; fi >"$out/its memory can be read"
  LC_ALL=C "$AWK_BIN" '$2~/w/&&$2~/x/{n++} END{printf "%d",n+0}' "$PROC_ROOT/$pid/maps" >"$out/writable and executable" \
    && cp -- "$PROC_ROOT/$pid/limits" "$out/limits" \
    && listeners "$pid" >"$out/listens" && LC_ALL=C sed "s/${port}/PORT/g" -- "$out/listens" >"$out/listens on" \
    || { fault "the memory, the limits or the sockets of $name cannot be read"; return 1; }
  : >"$out/state folder"; shopt -s nullglob dotglob
  for entry in "$STATE_ROOT/club-pair-$name"/*; do
    hex_mode="$(stat -c '%f' -- "$entry")"
    printf "('%s', '0o%o')\0" "${entry##*/}" "$((16#$hex_mode))" >>"$out/state folder"
  done
  shopt -u nullglob dotglob
  LC_ALL=C sort -z -o "$out/state folder" -- "$out/state folder"
}

looks_equal() {
  local key
  for key in "${ALL_LOOKS[@]}"; do cmp -s -- "$1/$key" "$2/$key" || return 1; done
}

compare_answer_file() {
  local pdir="$1" entry="('application', '0o100600')" so_name loaded app_file="$STATE_ROOT/club-pair-club_host/application" grc=0 app_txt="missing"
  if ! LC_ALL=C grep -zqFx "$entry" -- "$pdir/state folder"; then
    fault "club_host keeps no ${entry}: $(tr '\0' ' ' <"$pdir/state folder")"; return 0
  fi
  LC_ALL=C grep -zvFx "$entry" -- "$pdir/state folder" >"$pdir/state folder.new" || grc=$?
  (( grc <= 1 )) && mv -f -- "$pdir/state folder.new" "$pdir/state folder" || return 1
  so_name="$(single_so_name)" || { fault "club_host answer file: expected exactly one .so in $PLACE/app"; return 0; }
  loaded="${so_name%.so}"
  if [[ -f "$app_file" ]]; then app_txt="$(tr '\n' ' ' <"$app_file")"; fi
  if [[ ! -f "$app_file" ]] || ! LC_ALL=C "$AWK_BIN" -v want="$loaded" '
    { i=index($0," "); if (i>0) v[substr($0,1,i-1)]=substr($0,i+1) }
    END { exit ((v["application"]=="1"&&(v["state"]=="serving"||v["state"]=="kept")&&(v["running"]==want||v["served"]==want))?0:1) }
  ' "$app_file"; then
    fault "the file application of club_host does not say that it serves ${loaded}: ${app_txt}"
  fi
}

compare_processes() {
  local ldir="$WORK/proc_clubd" pdir="$WORK/proc_host" key pv want count=0
  process_looks clubd "$ldir" && process_looks club_host "$pdir" || return 0
  while ! looks_equal "$ldir" "$pdir" && (( PAUSES_LEFT > 0 )); do
    PAUSES_LEFT=$((PAUSES_LEFT - 1)); pair_sleep "$SETTLE_PAUSE"
    process_looks clubd "$ldir" && process_looks club_host "$pdir" || return 0
  done
  compare_answer_file "$pdir"
  for key in "${ALL_LOOKS[@]}"; do
    count=$((count + 1))
    cmp -s -- "$ldir/$key" "$pdir/$key" || fault "${key}: clubd $(tr '\0' ' ' <"$ldir/$key"), club_host $(tr '\0' ' ' <"$pdir/$key")"
  done
  for key in "NoNewPrivs=1" "Seccomp=2" "its memory can be read=False" "writable and executable=0" "listens on=127.0.0.1:PORT" \
             "CapInh=0000000000000000" "CapPrm=0000000000000000" "CapEff=0000000000000000" "CapBnd=0000000000000000" "CapAmb=0000000000000000"; do
    want="${key#*=}"; key="${key%%=*}"; pv="$(tr '\n' ' ' <"$pdir/$key")"; pv="${pv% }"
    [[ "$pv" == "$want" ]] || fault "${key} of club_host is ${pv} and must be ${want}"
  done
  printf '%d looks at the processes\n' "$count"
}

stop_service() {
  local name="$1" unit="club-pair-$1" pid result
  pid="$("$SYSTEMCTL_BIN" show -p MainPID --value "$unit")" || fault "${name} has no number of a process"
  if [[ "$pid" =~ ^[1-9][0-9]*$ ]]; then
    "$JOURNALCTL_BIN" "_PID=$pid" --no-pager -o cat >"$WORK/journal.out" || fault "the log of ${name} cannot be read"
    LC_ALL=C grep -qF -- "$SECRET" "$WORK/journal.out" && fault "${name} writes a secret into its log"
  fi
  "$SYSTEMCTL_BIN" stop "$unit" || fault "${name} cannot be stopped"
  result="$("$SYSTEMCTL_BIN" show -p Result --value "$unit")" || result="no answer of systemctl"
  [[ "$result" == "success" ]] || fault "${name} ends with ${result}"
}

main() {
  (( $# == 5 )) || { printf 'usage: pair.sh CLUBD CLUB_HOST CLUB_SO EVENTS FILE_TEST\n' >&2; return 2; }
  validate_cases "$CASES_FILE" || return $?
  local began rest name ready_ok=1
  began="$(pair_now)"; WORK="$(mktemp -d)"; TOKEN="$(make_token "$CALLER")"
  trap 'pair_cleanup' EXIT; trap 'on_signal 130' INT; trap 'on_signal 143' TERM; trap 'on_signal 129' HUP
  lay_out "$1" "$2" "$3" "$4" "$5"; say_size "$3"; compare_pages
  rest=$((HOUR - $(pair_now) % HOUR))
  (( rest < HOUR_REST )) && pair_sleep "$rest"
  for name in "${NAMES[@]}"; do start "$name"; done
  for name in "${NAMES[@]}"; do ready "$name" || ready_ok=0; done
  (( ready_ok == 1 )) && { compare_answers; compare_processes; }
  for name in "${NAMES[@]}"; do stop_service "$name"; done
  STARTED=()
  (( FAULTS == 0 )) && { printf 'the same, %d s\n' "$(( $(pair_now) - began ))"; return 0; }
  printf '%d differences, %d s\n' "$FAULTS" "$(( $(pair_now) - began ))"; return 1
}

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then set -euo pipefail; export LC_ALL=C; main "$@"; fi
