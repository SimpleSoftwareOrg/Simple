#!/usr/bin/env bash
set -euo pipefail
tree="${1:?usage: build-base.sh TREE [TAG]}"
tag="${2:-factory-agent-simple:2}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
gate="$(git -C "$tree" ls-tree HEAD gate | awk '{ print $3 }')"
[[ "$gate" =~ ^[0-9a-f]{40}$ ]] || { echo "build-base: $tree pins no gate" >&2; exit 1; }
docker build --quiet --pull=false --provenance=false --build-arg "GATE=$gate" --build-context "tree=$tree" --tag "$tag" "$here"
