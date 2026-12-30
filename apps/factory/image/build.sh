#!/usr/bin/env bash
set -euo pipefail
claude="${1:?usage: build.sh CLAUDE-FOLDER [TAG [BASE]]}"
tag="${2:-factory-run:1}"
base="${3:-factory-agent:3}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
docker build --quiet --network=none --pull=false --provenance=false --build-arg "BASE=$base" \
  --build-context "claude=$claude" --tag "$tag" "$here"
