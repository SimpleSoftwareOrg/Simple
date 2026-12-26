#!/usr/bin/env bash
set -euo pipefail
claude="${1:?usage: build.sh CLAUDE-FOLDER [TAG]}"
tag="${2:-factory-run:1}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
docker build --quiet --network=none --pull=false --provenance=false --build-context "claude=$claude" --tag "$tag" "$here"
