#!/bin/sh
# check.sh inside|outside IMAGE PROGRAMS FOLDER [GROUP]: known loads against the report of hwmeter, see README.md. It uses 2 threads and 1 GiB.
set -eu
if [ "${1:-}" = steps ]; then
  for step in "cpu 900" "memory 512" "tmpfs 256 /box" "cache 256 /out" "disk 20 /out"; do
    sleep 7
    # shellcheck disable=SC2086
    set -- $step
    /programs/hwcheck burn "$1" "$2" 20 ${3:+"$3"}
  done
  sleep 2
  exit 0
fi
case "${1:-}:$#" in inside:4 | outside:[45]) ;; *) sed -n 2p "$0" >&2; exit 2 ;; esac
where=$1 image=$2 programs=$(readlink -f "$3") group=${5:-} meter=
own=$(readlink -f "$0")
out=$(mktemp -d "$(readlink -f "$4")/hwcheck.XXXXXX")
box=hwcheck-$$
trap 'docker rm -f "$box" > /dev/null 2>&1 || true; [ -z "$meter" ] || kill "$meter" 2> /dev/null || true; rm -rf -- "$out"' EXIT
trap 'exit 130' INT TERM HUP
command='/programs/hwmeter print box 0 / /out > /out/lines & /bin/sh /check.sh steps > /out/truth'
[ "$where" = inside ] || command='/bin/sh /check.sh steps > /out/truth'
docker run -d --pull never --name "$box" --network none --read-only --cap-drop ALL --security-opt no-new-privileges --user "$(id -u):$(id -g)" \
  --cpus 2 --memory 1g --memory-swap 1g --pids-limit 32 --tmpfs /box:size=300m,mode=1777 -v "$own:/check.sh:ro" -v "$programs:/programs:ro" \
  -v "$out:/out" "$image" /bin/sh -c "$command" > /dev/null
if [ "$where" = outside ]; then
  [ -n "$group" ] || group=$(cut -d: -f3 "/proc/$(docker inspect -f '{{.State.Pid}}' "$box")/cgroup")
  "$programs/hwmeter" print outside 200 "$group" "$out" > "$out/lines" &
  meter=$!
fi
code=$(docker wait "$box")
[ "$code" = 0 ] || { echo "the steps ended with $code"; docker logs "$box"; exit 1; }
"$programs/hwcheck" judge "$out/lines" "$out/truth" || code=1
awk -F, 'NR == 1 { for (i = 1; i <= NF; i++) at[$i] = i; next }
  { sum += $at["self_cpu_us"]; if ($at["disk0_free_kib"] == "" || $at["disk0_busy"] == "") bad++ }
  END { print "self: mean " int(sum / (NR - 1)) " us a second; " (bad + 0) " lines without the folder"; exit sum / (NR - 1) > 10000 || bad > 0 }' "$out/lines" || code=1
[ "$where" = outside ] || awk -F, 'NR == 1 { for (i = 1; i <= NF; i++) at[$i] = i; next }
  $at["cpu_size"] != 2000 || $at["mem_size"] != 1048576 { bad++ }
  END { print "sizes: " (NR - 1) " lines, " (bad + 0) " of them not 2000 and 1048576"; exit NR < 2 || bad > 0 }' "$out/lines" || code=1
exit "$code"
