# The way out of the desk: Squid, and socat for its Unix socket. filter.sh build gives the two values from versions.txt.
ARG BASE
FROM $BASE AS packages
ARG SNAPSHOT
# apt checks Ubuntu's signature on every list and the SHA-256 of every package in it. The first step only gives apt the means for https.
RUN set -eu; export DEBIAN_FRONTEND=noninteractive; \
  apt-get -q update; apt-get -q -y install --no-install-recommends ca-certificates > /dev/null; \
  apt-get -q update --snapshot "$SNAPSHOT" -o APT::Update::Error-Mode=any; \
  apt-get -q -y install --snapshot "$SNAPSHOT" --no-install-recommends squid-openssl socat openssl > /dev/null; \
  apt-get -q -y dist-upgrade --snapshot "$SNAPSHOT" > /dev/null
# Into the image go only seven programs (Squid does not start without its `unlinkd`), the libraries they load, and the few files they read. No Perl, no systemd, no apt.
RUN set -eu; mkdir -p /image/etc /image/usr/bin /image/usr/sbin /image/usr/lib /image/usr/lib64; cd /image; \
  ln -s usr/bin bin; ln -s usr/sbin sbin; ln -s usr/lib lib; ln -s usr/lib64 lib64; ln -s bash usr/bin/sh; \
  programs="/usr/sbin/squid /usr/bin/socat /usr/bin/openssl /usr/bin/bash /usr/bin/sed /usr/bin/grep /usr/lib/squid/unlinkd"; \
  for file in $programs $(ldd $programs | grep -o '/[^ ]*' | grep -v ':$' | sort -u); do \
    real=$(readlink -f "$(dirname "$file")")/$(basename "$file"); mkdir -p "/image$(dirname "$real")"; cp -Lu "$real" "/image$real"; done; \
  cp -a --parents /etc/passwd /etc/group /etc/services /etc/nsswitch.conf /etc/ssl/openssl.cnf /usr/lib/ssl /usr/share/squid /usr/share/squid-langpack/templates /image/; \
  find /image -xdev -type f -perm /6000 -exec chmod ug-s {} +; dpkg-query -W > /image/versions

FROM scratch
COPY --from=packages /image/ /
COPY squid.conf run.sh /desk/
ENTRYPOINT ["/bin/bash", "/desk/run.sh"]
