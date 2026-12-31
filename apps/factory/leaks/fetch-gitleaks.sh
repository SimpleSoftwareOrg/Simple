#!/usr/bin/env bash
# fetch-gitleaks.sh FILE: fetches the pinned gitleaks into FILE. Archive and program are both compared with their digest before FILE exists.
set -euo pipefail
version=8.30.1
archive=551f6fc83ea457d62a0d98237cbad105af8d557003051f41f3e7ca7b3f2470eb
url="https://github.com/gitleaks/gitleaks/releases/download/v$version/gitleaks_${version}_linux_x64.tar.gz"
[ "$#" = 1 ] || { echo "usage: fetch-gitleaks.sh FILE" >&2; exit 2; }
program="$(tr -d '[:space:]' < "${BASH_SOURCE[0]%/*}/gitleaks.version")"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
curl -q -fsSL --proto '=https' --retry 2 --max-time 30 -o "$work/archive" "$url"
sha256sum -c --quiet - <<< "$archive  $work/archive"
tar -xzf "$work/archive" -C "$work" gitleaks
sha256sum -c --quiet - <<< "$program  $work/gitleaks"
install -m 755 "$work/gitleaks" "$1"
