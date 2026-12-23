#!/bin/bash
# Finds the newest packages in the signed sources and writes versions.txt. build.sh then uses exactly these. No root.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. "$here/lib.sh"
home=$DESK_HOME
google_key=EB4C1BFD4F042F6DDDCCEC917721F63BD38B4796
debian_release=trixie
umask 022
work=$home/pins.tmp
mkdir -p "$home/debs"
exec 7> "$DESK_BUILD_LOCK"
flock -n 7 || desk_fail "a build or another pins.sh is running"
trap 'rm -rf "$work"' EXIT
rm -rf "$work"
mkdir -p "$work"/{keys,apt/etc/apt/{sources.list.d,trusted.gpg.d,preferences.d,apt.conf.d},apt/state/lists/partial,apt/cache/archives/partial,ubuntu}

echo "== keys and noVNC from the host's own Ubuntu sources"
(cd "$work/ubuntu" && apt-get -q download debian-archive-keyring novnc)
dpkg-deb -x "$work"/ubuntu/debian-archive-keyring_*.deb "$work/keys/debian"
curl -fsS --proto '=https' -o "$work/keys/google.asc" https://dl.google.com/linux/linux_signing_key.pub
export GNUPGHOME=$work/keys/gnupg
mkdir -m 700 "$GNUPGHOME"
found=$(gpg --batch --quiet --show-keys --with-colons "$work/keys/google.asc" 2>/dev/null | awk -F: '$1=="pub"{want=1} $1=="fpr"&&want{print $10; want=0}')
[ "$found" = "$google_key" ] || { echo "pins: Google's key is not the expected one: $found" >&2; exit 1; }
gpg --batch --quiet --dearmor -o "$work/keys/google.gpg" "$work/keys/google.asc"

debian_ring=$work/keys/debian/usr/share/keyrings/debian-archive-keyring.gpg
cat > "$work/apt/etc/apt/sources.list" <<S
deb [signed-by=$debian_ring] https://deb.debian.org/debian $debian_release main
deb [signed-by=$debian_ring] https://deb.debian.org/debian $debian_release-updates main
deb [signed-by=$debian_ring] https://deb.debian.org/debian-security $debian_release-security main
deb [arch=amd64 signed-by=$work/keys/google.gpg] https://dl.google.com/linux/chrome-stable/deb stable main
S
cat > "$work/apt.conf" <<S
Dir "$work/apt";
Dir::Etc "etc/apt";
Dir::State "state";
Dir::Cache "cache";
Dir::State::status "$work/apt/state/status";
APT::Architecture "amd64";
APT::Architectures { "amd64"; };
APT::Install-Recommends "false";
APT::Sandbox::User "";
Acquire::Languages "none";
Acquire::AllowInsecureRepositories "false";
APT::Get::AllowUnauthenticated "false";
S
: > "$work/apt/state/status"
export APT_CONFIG=$work/apt.conf
echo "== package lists, signatures checked"
apt-get -q update -o APT::Update::Error-Mode=any
mapfile -t wanted < <(grep -v '^#' "$here/packages.txt")
apt-get -q -y install --print-uris '?essential' "${wanted[@]}" > "$work/uris"
grep "^'" "$work/uris" | awk '{gsub("\x27","",$1); print $1, $2, $3}' > "$work/list"
apt-get -q -y install --print-uris '?essential' | grep "^'" | awk '{print $2}' > "$work/base"
echo "== $(wc -l < "$work/list") packages, $(awk '{s+=$3} END{printf "%.0f", s/1e6}' "$work/list") MB"
if [ -f "$here/versions.txt" ]; then
  while read -r _ name version arch _ sum _; do
    desk_sum_ok "$home/debs/$sum.deb" "$sum" && ln "$home/debs/$sum.deb" "$work/apt/cache/archives/${name}_${version//:/%3a}_$arch.deb" 2>/dev/null || true
  done < <(grep -v '^#' "$here/versions.txt")
fi
apt-get -q -y install --download-only '?essential' "${wanted[@]}" | tail -3

# apt compares a file from the cache only by its size, so every file is compared here with the hash in the signed list.
apt-cache dumpavail | awk '$1=="Filename:" {file=$2} $1=="SHA256:" {sum=$2} $0=="" {print file, sum; file=sum=""} END {print file, sum}' > "$work/signed"
mkdir "$work/debs"
row() { # source, file, address: prints one line and keeps the file under its hash
  local sum fields
  sum=$(sha256sum "$2" | cut -d' ' -f1)
  mapfile -t fields < <(dpkg-deb --show --showformat '${Package}\n${Version}\n${Architecture}\n' "$2")
  echo "$1 ${fields[*]} $(stat -c %s "$2") $sum $3"
  mv "$2" "$work/debs/$sum.deb"
}
{
  echo "# Written by pins.sh on $(date -u +%F). Every package: source, name, version, architecture, bytes, SHA-256, address."
  echo "# base = Debian, unpacked first; kernel = Debian, only the kernel and a few modules are used."
  echo "# Debian $debian_release from deb.debian.org, Chrome from dl.google.com, noVNC (for the viewer, not in the guest) from Ubuntu."
  echo "# Signing keys: debian-archive-keyring $(dpkg-deb -f "$work"/ubuntu/debian-archive-keyring_*.deb Version) from Ubuntu; Google $google_key."
  while read -r address name size; do
    file=$work/apt/cache/archives/$name
    [ "$(stat -c %s "$file")" = "$size" ] || { echo "pins: $name has the wrong size" >&2; exit 1; }
    source=debian
    case $address in *dl.google.com*) source=google ;; */linux-image-*) source=kernel ;; esac
    grep -qxF "$name" "$work/base" && source=base
    desk_sum_ok "$file" "$(desk_signed_sum "$work/signed" "$address")" || { echo "pins: $name is not the file in the signed list" >&2; exit 1; }
    row "$source" "$file" "$address"
  done < "$work/list" | sort
  novnc=$(ls "$work"/ubuntu/novnc_*.deb)
  row ubuntu "$novnc" "http://archive.ubuntu.com/ubuntu/$(env -u APT_CONFIG apt-cache show "novnc=$(dpkg-deb -f "$novnc" Version)" | awk '$1=="Filename:"&&!seen++{print $2}')"
} > "$work/versions.txt"
rm -rf "$home/debs"
mv "$work/debs" "$home/debs"
mv "$work/versions.txt" "$here/versions.txt"
echo "== versions.txt: $(grep -vc '^#' "$here/versions.txt") packages. Look at the change, then run build.sh."
grep -E ' (google-chrome-stable|weston|linux-image-amd64|novnc) ' "$here/versions.txt" | cut -d' ' -f1-5
