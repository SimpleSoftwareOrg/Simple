#!/usr/bin/env bash
# Throwaway measurement, never to be merged: the LLVM release unpacked with one and with all processors on the same runner.
set -uo pipefail
order="1 0 1 0"; [ "$1" = release ] || order="0 1 0 1"
flags=(--config-file .github/ci/local.buckconfig --target-platforms "toolchains//:linux_$1" --console simple)
xz --version | head -n 1
for threads in $order; do
  gate/tools/buck2 clean > /dev/null 2>&1; gate/tools/buck2 kill > /dev/null 2>&1
  export XZ_DEFAULTS="-T$threads"
  start=$SECONDS
  gate/tools/buck2 build "${flags[@]}" toolchains//:llvm > /dev/null 2>&1; code=$?
  total=$((SECONDS - start))
  unpack="$(gate/tools/buck2 log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' | grep fetched_tree | grep -o '"wall_time_us":[0-9]*' | head -n 1 | cut -d: -f2)"
  tree="$(echo buck-out/v2/art/toolchains/*/__llvm__/tree)"
  sum="$(cd "$tree" && { find . -type f -print0 | sort -z | xargs -0 sha256sum; find . -printf '%p %y %m %l\n' | sort; } | sha256sum | cut -c1-64)"
  echo "PROBE mode=$1 threads=$threads exit=$code total=${total}s unpack_us=$unpack files=$(find "$tree" -type f | wc -l) sha256=$sum"
done
gate/tools/buck2 clean > /dev/null 2>&1; gate/tools/buck2 kill > /dev/null 2>&1
