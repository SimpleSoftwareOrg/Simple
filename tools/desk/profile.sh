#!/bin/bash
# profile.sh new KEY_FILE PROFILE: makes an empty encrypted profile disk. Makes the key file too when there is none.
set -euo pipefail
. "$(cd "$(dirname "$0")" && pwd)/lib.sh"
[ $# = 3 ] && [ "$1" = new ] || desk_fail "usage: profile.sh new KEY_FILE PROFILE"
key=$2 profile=$3
umask 077
desk_plain_path "$key" && desk_plain_path "$profile" || desk_fail "paths must be absolute, with letters, digits and / _ . - only"
[ ! -e "$profile" ] || desk_fail "$profile exists; a profile is never overwritten"
if [ ! -e "$key" ]; then
  head -c 32 /dev/urandom | base64 -w0 > "$key"
  echo "desk: new key written to $key. Without it the profile cannot be opened again."
fi
problem=$(desk_key_ok "$key") || desk_fail "$problem"
plain=$profile.plain
trap 'rm -f "$plain" "$profile.new"' EXIT
mke2fs -q -t ext4 -m 0 -L desk-profile "$plain" 2G
qemu-img convert --object "secret,id=key,file=$key" -f raw -O qcow2 -o encrypt.format=luks,encrypt.key-secret=key "$plain" "$profile.new"
mv "$profile.new" "$profile"
echo "desk: new empty profile $profile"
