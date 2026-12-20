#!/usr/bin/env bash
# tools/appbuild/build.sh OUT [LIST]: build every Buck2 target in LIST (default tools/appbuild/apps.txt)
# for toolchains//:linux_release with the same flags as .github/ci/release.sh, in one Buck2 invocation,
# then stop the daemon. Copies each binary to OUT/<name> and writes OUT/<name>.sha256.
# Set APPBUILD_BUCK2 to override gate/tools/buck2 (used by tools/appbuild/test.sh).
# Exit codes: 0 on success, 2 for wrong usage, 1 for every other failure.
set -euo pipefail

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
  echo "usage: $0 OUT [LIST]" >&2
  exit 2
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$script_dir/../.." && pwd)"

out_arg="$1"
list_arg="${2:-$script_dir/apps.txt}"
if [ ! -f "$list_arg" ]; then
  echo "appbuild: list file not found: $list_arg" >&2
  exit 1
fi
list="$(cd "$(dirname "$list_arg")" && pwd)/$(basename "$list_arg")"

mkdir -p "$out_arg"
out="$(cd "$out_arg" && pwd)"

targets=()
names=()
declare -A seen_targets=()
declare -A seen_names=()

while IFS= read -r line || [ -n "$line" ]; do
  line="${line%$'\r'}"
  line="${line%%#*}"
  line="${line#"${line%%[![:space:]]*}"}"
  line="${line%"${line##*[![:space:]]}"}"
  [ -z "$line" ] && continue

  case "$line" in
    *:*)
      name="${line##*:}"
      ;;
    *)
      echo "appbuild: invalid target (missing ':'): $line" >&2
      exit 1
      ;;
  esac
  if [ -z "$name" ] || [[ "$name" == */* ]]; then
    echo "appbuild: invalid target name in: $line" >&2
    exit 1
  fi
  if [ -n "${seen_targets[$line]+x}" ]; then
    echo "appbuild: duplicate target: $line" >&2
    exit 1
  fi
  if [ -n "${seen_names[$name]+x}" ]; then
    echo "appbuild: duplicate name '$name' for target $line (already used by ${seen_names[$name]})" >&2
    exit 1
  fi
  seen_targets["$line"]=1
  seen_names["$name"]="$line"
  targets+=("$line")
  names+=("$name")
done < "$list"

if [ "${#targets[@]}" -eq 0 ]; then
  echo "appbuild: no targets in $list" >&2
  exit 1
fi

for name in "${names[@]}"; do
  rm -f "$out/$name" "$out/$name.sha256"
done

buck2="${APPBUILD_BUCK2:-$root/gate/tools/buck2}"
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple --keep-going)
listing="$out/.listing"

status=0
(cd "$root" && "$buck2" build "${flags[@]}" --show-full-output "${targets[@]}") > "$listing" || status=$?
(cd "$root" && "$buck2" kill) > /dev/null 2>&1 || true
if [ "$status" -ne 0 ]; then
  failed=0
  for target in "${targets[@]}"; do
    path="$(awk -v target="$target" '$1 == target { print $2; exit }' "$listing")"
    if [ -z "$path" ] || [ ! -f "$path" ]; then
      echo "appbuild: failed: $target" >&2
      failed=1
    fi
  done
  if [ "$failed" -eq 0 ]; then
    echo "appbuild: build failed (exit $status)" >&2
  fi
  rm -f "$listing"
  exit 1
fi

missing=()
for index in "${!targets[@]}"; do
  target="${targets[$index]}"
  name="${names[$index]}"
  path="$(awk -v target="$target" '$1 == target { print $2; exit }' "$listing")"
  if [ -z "$path" ] || [ ! -f "$path" ]; then
    echo "appbuild: no output for $target in the build's listing" >&2
    missing+=("$target")
    continue
  fi
  cp "$path" "$out/$name"
  (cd "$out" && sha256sum "$name" > "$name.sha256")
done
rm -f "$listing"

if [ "${#missing[@]}" -ne 0 ]; then
  echo "appbuild: missing outputs: ${missing[*]}" >&2
  exit 1
fi

for name in "${names[@]}"; do
  cat "$out/$name.sha256"
done
