#!/usr/bin/env bash
set -euo pipefail
tag="${1:-factory-run:1}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
docker build --quiet --network=none --pull=false --provenance=false --tag "$tag" "$here"
