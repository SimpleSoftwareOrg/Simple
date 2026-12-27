#!/usr/bin/env bash
set -euo pipefail
tree="${1:?usage: build-base.sh TREE [TAG]}"
tag="${2:-factory-agent-simple:2}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
docker build --quiet --pull=false --provenance=false --build-context "tree=$tree" --tag "$tag" "$here"
