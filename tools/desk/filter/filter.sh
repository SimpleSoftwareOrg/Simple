#!/bin/bash
# The way out of a desk: one container with Squid for one site, reached only through a Unix socket. See README.md.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. "$here/../lib.sh"
usage="usage: filter.sh pin | build | start SITE HOSTS_FILE | stop SITE | log SITE"
image=desk-filter:current
site=${2:-}
folder=$DESK_HOME/filter/$site
box=desk-filter-$site

site_ok() { [[ $site =~ ^[a-z0-9][a-z0-9-]{0,31}$ ]] || desk_fail "$usage; SITE has letters a to z, digits and -"; }
ours() { [ "$(docker container inspect -f '{{index .Config.Labels "desk.filter"}}' "$box" 2> /dev/null)" = "$site" ]; }
pinned() { awk -v name="$1" '$1 == name {print $2}' "$here/versions.txt"; }

case ${1:-} in
  pin) # the newest base image, and Ubuntu's archive as it is now
    [ $# = 1 ] || desk_fail "$usage"
    release=$(pinned base); release=${release%@*}
    docker pull -q "$release" > /dev/null
    digest=$(docker image inspect -f '{{index .RepoDigests 0}}' "$release")
    [[ $digest =~ @sha256:[0-9a-f]{64}$ ]] || desk_fail "docker names no digest for $release"
    { grep '^#' "$here/versions.txt"; echo "base $release@${digest#*@}"; echo "snapshot $(date -u +%Y%m%dT%H%M%SZ)"; } > "$here/versions.new"
    mv "$here/versions.new" "$here/versions.txt"
    ;;
  build) # test.sh judges the image; only then it becomes the current one
    [ $# = 1 ] || desk_fail "$usage"
    docker build -q -t desk-filter:new --build-arg "BASE=$(pinned base)" --build-arg "SNAPSHOT=$(pinned snapshot)" "$here" > /dev/null
    "$here/test.sh" desk-filter:new
    docker tag desk-filter:new "$image"
    docker image rm desk-filter:new > /dev/null
    ;;
  start)
    [ $# = 3 ] || desk_fail "$usage"
    site_ok
    problem=$(desk_hosts_problem "$3") || desk_fail "$problem"
    desk_plain_path "$folder" && [ ${#folder} -le 80 ] || desk_fail "the folder's path has other signs than letters, digits and / _ . -, or over 80: $folder"
    ! docker container inspect "$box" > /dev/null 2>&1 || ours || desk_fail "a container $box is there that is not the desk's"
    group=${DESK_FILTER_GROUP:-}
    [ -z "$group" ] || [[ " $(id -Gn) " == *" $group "* ]] || desk_fail "you are not in the group $group of DESK_FILTER_GROUP"
    mkdir -p "$folder/list" "$folder/socket"
    chmod 700 "$folder" "$folder/list" "$folder/socket"
    ! ours || docker rm -f "$box" > /dev/null
    install -m 600 "$3" "$folder/list/hosts"
    socket_mode=600
    if [ -n "$group" ]; then # QEMU runs as another user: that one may read the list and use the socket, which takes its group from its folder
      chgrp "$group" "$folder" "$folder/list" "$folder/socket" "$folder/list/hosts"
      chmod 750 "$folder" "$folder/list"
      chmod 2750 "$folder/socket"
      chmod 640 "$folder/list/hosts"
      socket_mode=660
    fi
    # The test puts a stand-in for the world in the network's place. IPv6 is off in every network that this container has.
    network=(--sysctl net.ipv6.conf.all.disable_ipv6=1 --sysctl net.ipv6.conf.default.disable_ipv6=1)
    [ -z "${DESK_FILTER_NETWORK:-}" ] || network=(--network "$DESK_FILTER_NETWORK")
    changed=()  # for the counter-checks of test.sh
    [ -z "${DESK_FILTER_CONF:-}" ] || changed=(-v "$DESK_FILTER_CONF:/desk/squid.conf:ro")
    docker run -d --name "$box" --label "desk.filter=$site" --restart unless-stopped --user "$(id -u):$(id -g)" "${network[@]}" \
      --read-only --cap-drop ALL --security-opt no-new-privileges --tmpfs "/run/squid:mode=700,uid=$(id -u),gid=$(id -g),size=16m" --tmpfs /tmp:size=16m \
      --memory 512m --memory-swap 512m --cpus 1 --pids-limit 256 --log-driver json-file --log-opt max-size=5m --log-opt max-file=3 \
      -v "$folder/list:/list:ro" -v "$folder/socket:/socket" -e "SOCKET_MODE=$socket_mode" "${changed[@]}" "${DESK_FILTER_IMAGE:-$image}" > /dev/null
    for _ in {1..300}; do
      [[ $(docker logs "$box" 2>&1) != *'Accepting SSL bumped'* ]] || { echo "desk: the filter for $site is ready: $folder"; exit 0; }
      [ "$(docker container inspect -f '{{.State.Running}}' "$box")" = true ] || break
      sleep 0.1
    done
    docker logs "$box" 2>&1 | tail -5 >&2
    docker rm -f "$box" > /dev/null
    desk_fail "the filter for $site did not start"
    ;;
  stop)
    [ $# = 2 ] || desk_fail "$usage"
    site_ok
    ours || desk_fail "no filter for $site runs"
    docker rm -f "$box" > /dev/null
    rm -rf "$folder/list" "$folder/socket"
    ;;
  log) # one line for each step of a connection, so two when it passes: time, host, port, the name in the greeting, what Squid did, code, reason of a refusal
    [ $# = 2 ] || desk_fail "$usage"
    site_ok
    ours || desk_fail "no filter for $site runs"
    docker logs "$box" 2> /dev/null
    ;;
  *) desk_fail "$usage" ;;
esac
