#!/bin/bash
# Inside the container: makes Squid's lists from /list/hosts and starts Squid with a Unix socket in front. The file system is read only.
set -euo pipefail
cd /run/squid
umask 077
# Squid must have a certificate to look at a greeting. This one is made anew at each start, stays in memory, and no guest is told to trust it.
openssl req -x509 -newkey rsa:2048 -nodes -days 3650 -subj /CN=unused -keyout key.pem -out cert.pem 2> /dev/null
# "name" is that host. "*.name" is every host below it, and not the name itself: Squid's ".name" would take that too, so `bare` refuses it.
grep -v '^\*' /list/hosts > exact || echo none.invalid > exact
sed -n 's/^\*\(\..*\)/\1/p' /list/hosts > below
[ -s below ] || echo .none.invalid > below
# A name that another "*." line covers is allowed: "*.b.name" beside "*.name" does not close b.name.
sed 's/\./\\./g; s/$/$/' below > covered
sed 's/^\.//' below | grep -vxFf exact | grep -vf covered > bare || echo none.invalid > bare
socat "UNIX-LISTEN:/socket/filter.sock,fork,mode=${SOCKET_MODE:-600},unlink-early,backlog=128" TCP4:127.0.0.1:3128 &
squid -N -f /desk/squid.conf &
# When one of the two ends, the container ends, and Docker starts it again.
trap 'exit 0' TERM
wait -n || true
exit 1
