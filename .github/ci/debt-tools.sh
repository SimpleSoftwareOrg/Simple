#!/usr/bin/env bash
# .github/ci/debt-tools.sh: what tools/debtcheck.sh needs on a GitHub-hosted runner, under $RUNNER_TEMP/debt, named in $GITHUB_ENV:
#   RIGOR_GATE_DIR  the gate at $DEBT_GATE (the version tools/debt/baseline.tsv was written with), its programs built with cc;
#   RIGOR_CLANG     clang 19.1.7 from the LLVM release the gate pins (gate/toolchains/BUCK, target llvm), sha256-checked;
#   RIGOR_SYSROOT   the sysroot the gate pins (target sysroot), sha256-checked;
#   RIGOR_MBEDTLS   the mbedTLS sources the gate pins (gate/third_party/mbedtls/BUCK), sha256-checked.
# Run from the root of Simple after setup.sh (gate/ checked out). A directory that a cache restored is used as it is when its file .pins
# names the same pins (only pushes to main save it).
set -euo pipefail
DEBT_GATE=6fd600f7826e68ef1f94cfc68f7b70c3ddb548c7
dir="$RUNNER_TEMP/debt"

pinned() { # pinned FILE NAME FIELD: the string FIELD of the rule named NAME in the BUCK file FILE
  awk -v name="$2" -v field="$3" '$0 ~ "name = \"" name "\"" { inside = 1 } inside && $0 ~ "^ *" field " = \"" {
    sub("^ *" field " = \"", ""); sub("\".*", ""); print; exit }' "$1"
}
fetch() { # fetch URL SHA256 TAR-DECOMPRESS-FLAG DIRECTORY [TAR-ARGUMENT]...: download, check the sha256, unpack
  local url="$1" want="$2" flag="$3" into="$4" file="$dir/archive" have
  shift 4
  curl -fsSL --retry 3 --max-time 900 -o "$file" "$url"
  have="$(sha256sum < "$file" | cut -c1-64)"
  [ "$have" = "$want" ] || { echo "debt-tools: $url has sha256 $have, not the pin $want" >&2; exit 1; }
  tar "$flag" -x -f "$file" -C "$into" "$@"
  rm -f "$file"
}

names() {
  echo "RIGOR_GATE_DIR=$dir/gate"
  echo "RIGOR_CLANG=$dir/llvm/bin/clang-19"
  echo "RIGOR_SYSROOT=$dir/sysroot"
  echo "RIGOR_MBEDTLS=$dir/mbedtls"
}
pins="$DEBT_GATE $(pinned gate/toolchains/BUCK llvm sha256) $(pinned gate/toolchains/BUCK sysroot sha256) $(pinned gate/third_party/mbedtls/BUCK mbedtls sha256)"
if [ -f "$dir/.pins" ] && [ "$(cat "$dir/.pins")" = "$pins" ] && "$dir/llvm/bin/clang-19" --version > /dev/null 2>&1; then
  echo "debt-tools: from the cache ($pins)"
  names >> "$GITHUB_ENV"
  exit 0
fi
rm -rf "$dir"
mkdir -p "$dir/gate" "$dir/llvm" "$dir/sysroot" "$dir/mbedtls"
git -C "$dir/gate" init -q
git -C "$dir/gate" fetch -q --depth 1 https://github.com/SimpleSoftwareOrg/c-rigor-gate "$DEBT_GATE"
git -C "$dir/gate" checkout -q FETCH_HEAD
(cd "$dir/gate" && CC=cc JOBS="$(nproc)" native/tools/cc_build.sh release out/release > /dev/null) &
builder=$!

llvm_url="$(pinned gate/toolchains/BUCK llvm url)" llvm_sha="$(pinned gate/toolchains/BUCK llvm sha256)"
top="$(basename "$llvm_url" .tar.xz)"
fetch "$llvm_url" "$llvm_sha" -J "$dir/llvm" --strip-components=1 "$top/bin/clang-19" "$top/lib/clang/19/include"
fetch "$(pinned gate/toolchains/BUCK sysroot url)" "$(pinned gate/toolchains/BUCK sysroot sha256)" -J "$dir/sysroot"
fetch "$(pinned gate/third_party/mbedtls/BUCK mbedtls url)" "$(pinned gate/third_party/mbedtls/BUCK mbedtls sha256)" -j "$dir/mbedtls" --strip-components=1
wait "$builder"
"$dir/llvm/bin/clang-19" --version | head -n 1
echo "$pins" > "$dir/.pins"
names >> "$GITHUB_ENV"
