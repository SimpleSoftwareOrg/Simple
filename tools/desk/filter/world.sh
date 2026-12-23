#!/bin/bash
# For the tests: a container without any network that stands in for the world. It holds public and private addresses itself, and at each of
# them a TLS server for every name. The filter shares its network. It is the filter's image with the host's /usr in it, read only: that has the
# programs `ip` and `cat`, so the tests need no second image. world.sh start NAME IMAGE FOLDER [SITE_SOCKET] | stop NAME
set -euo pipefail
public=9.9.9.1 other=9.9.9.2  # never sent to anybody: this network has no way out
case ${1:-} in
  start)
    name=$2 image=$3 folder=$4 site=${5:-}
    mkdir -p "$folder"
    openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj /CN=stand-in -keyout "$folder/key.pem" -out "$folder/cert.pem" 2> /dev/null
    names=()
    add() { local address=$1; shift; for host in "$@"; do names+=(--add-host "$host:$address"); done; }
    add $public form.test.example shop.example a.example.net a.b.example.net b.example.net example.net badexample.net other.example deep.shop.example both.example v4v6.example another.example
    add $other form.test.example
    add 10.0.0.5 ten.example both.example
    add 192.168.7.7 lan.example
    add 172.16.0.9 seventeen.example
    add 127.0.0.1 loop.example
    add 169.254.1.1 link.example
    add 100.64.0.1 shared.example
    add 2001:db8::1 v6.example v4v6.example
    add ::ffff:10.0.0.5 mapped.example
    mount=()
    [ -z "$site" ] || mount=(-v "$(dirname "$site"):/site")
    docker run -d --name "$name" --label desk.world=1 --network none --user 0:0 --cap-drop ALL --cap-add NET_ADMIN --cap-add NET_BIND_SERVICE --cap-add DAC_OVERRIDE \
      --sysctl net.ipv6.conf.all.disable_ipv6=1 --memory 512m --pids-limit 1024 "${names[@]}" "${mount[@]}" -v "$folder:/world:ro" -v /usr:/usr:ro --entrypoint /usr/bin/bash "$image" -c '
        set -e
        for address in '"$public $other"' 10.0.0.5 192.168.7.7 172.16.0.9 169.254.1.1 100.64.0.1; do ip addr add $address/32 dev lo; done
        end="SYSTEM:cat"; [ -z "$1" ] || end="UNIX-CONNECT:/site/$1"
        for port in 443 8443; do socat OPENSSL-LISTEN:$port,fork,reuseaddr,backlog=128,cert=/world/cert.pem,key=/world/key.pem,verify=0 "$end" & done
        socat TCP-LISTEN:80,fork,reuseaddr SYSTEM:cat &
        echo "stand-in: ready"; wait' world "${site:+$(basename "$site")}" > /dev/null
    for _ in {1..100}; do [[ $(docker logs "$name" 2>&1) != *'stand-in: ready'* ]] || exit 0; sleep 0.1; done
    docker logs "$name" >&2; exit 1
    ;;
  stop) [ "$(docker container inspect -f '{{index .Config.Labels "desk.world"}}' "$2" 2> /dev/null)" != 1 ] || docker rm -f "$2" > /dev/null ;;
  *) echo "usage: world.sh start NAME IMAGE FOLDER [SITE_SOCKET] | stop NAME" >&2; exit 1 ;;
esac
