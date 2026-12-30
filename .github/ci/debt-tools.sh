#!/usr/bin/env bash
# .github/ci/debt-tools.sh: what tools/debtcheck.sh needs on a GitHub-hosted runner, under $RUNNER_TEMP/debt, named in $GITHUB_ENV:
#   RIGOR_GATE_DIR  the gate at the commit that the submodule gate/ pins, its programs built with cc: the judge of old findings is the gate that
#                   builds. DEBT_GATE names the commit only where there is no git (the worker image, apps/factory/image/simple);
#   RIGOR_CLANG     clang 19.1.7 from the LLVM release the gate pins (gate/toolchains/BUCK, target llvm), sha256-checked;
#   RIGOR_SYSROOT   the sysroot the gate pins (target sysroot), sha256-checked;
#   RIGOR_MBEDTLS   the mbedTLS sources the gate pins (gate/third_party/mbedtls/BUCK), sha256-checked.
# The gate is built and the three archives are fetched side by side, and xz unpacks with all processors, as in in-image.sh.
# The scripts tools/debt*.sh of the gate hold no rule: they list the sources, start the scans and the judge, and compare. A pinned gate that has no
# tools/debt_reuse.sh yet gets those of DEBT_SCRIPTS, a commit of the gate's main; its programs, rules and headers stay those of the pin. This
# goes away by itself with the first pin that has the file.
# Run from the root of Simple after setup.sh (gate/ checked out).
set -euo pipefail
DEBT_GATE="${DEBT_GATE:-$(git ls-tree HEAD gate | awk '{ print $3 }')}"
[[ "$DEBT_GATE" =~ ^[0-9a-f]{40}$ ]] || { echo "debt-tools: no commit of the gate: '$DEBT_GATE'" >&2; exit 1; }
DEBT_SCRIPTS=e2398714038aae2f50257e7cfb081e1c5c40c122
dir="$RUNNER_TEMP/debt"
export XZ_DEFAULTS=-T0

pinned() { # pinned FILE NAME FIELD: the string FIELD of the rule named NAME in the BUCK file FILE
  awk -v name="$2" -v field="$3" '$0 ~ "name = \"" name "\"" { inside = 1 } inside && $0 ~ "^ *" field " = \"" {
    sub("^ *" field " = \"", ""); sub("\".*", ""); print; exit }' "$1"
}
fetch() { # fetch URL SHA256 TAR-DECOMPRESS-FLAG DIRECTORY [TAR-ARGUMENT]...: download, check the sha256, unpack
  local url="$1" want="$2" flag="$3" into="$4" file="$4.archive" start=$SECONDS have
  shift 4
  curl -fsSL --retry 3 --max-time 900 -o "$file" "$url"
  have="$(sha256sum < "$file" | cut -c1-64)"
  [ "$have" = "$want" ] || { echo "debt-tools: $url has sha256 $have, not the pin $want" >&2; exit 1; }
  tar "$flag" -x -f "$file" -C "$into" "$@"
  rm -f "$file"
  echo "debt-tools: ${into##*/} is there after $((SECONDS - start)) s"
}

names() {
  echo "RIGOR_GATE_DIR=$dir/gate"
  echo "RIGOR_CLANG=$dir/llvm/bin/clang-19"
  echo "RIGOR_SYSROOT=$dir/sysroot"
  echo "RIGOR_MBEDTLS=$dir/mbedtls"
}
rm -rf "$dir"
mkdir -p "$dir/gate" "$dir/llvm" "$dir/sysroot" "$dir/mbedtls"
git -C "$dir/gate" init -q
git -C "$dir/gate" fetch -q --depth 1 https://github.com/SimpleSoftwareOrg/c-rigor-gate "$DEBT_GATE"
git -C "$dir/gate" checkout -q FETCH_HEAD
if [ ! -f "$dir/gate/tools/debt_reuse.sh" ]; then
  git -C "$dir/gate" fetch -q --depth 1 https://github.com/SimpleSoftwareOrg/c-rigor-gate "$DEBT_SCRIPTS"
  git -C "$dir/gate" checkout -q FETCH_HEAD -- 'tools/debt*.sh' 'tools/debt*.awk'
  echo "debt-tools: the scripts tools/debt*.sh are those of $DEBT_SCRIPTS"
fi
(cd "$dir/gate" && CC=cc JOBS="$(nproc)" native/tools/cc_build.sh release out/release > /dev/null) &
builder=$!

llvm_url="$(pinned gate/toolchains/BUCK llvm url)" llvm_sha="$(pinned gate/toolchains/BUCK llvm sha256)"
top="$(basename "$llvm_url" .tar.xz)"
fetch "$(pinned gate/toolchains/BUCK sysroot url)" "$(pinned gate/toolchains/BUCK sysroot sha256)" -J "$dir/sysroot" &
sysroot=$!
fetch "$(pinned gate/third_party/mbedtls/BUCK mbedtls url)" "$(pinned gate/third_party/mbedtls/BUCK mbedtls sha256)" -j "$dir/mbedtls" --strip-components=1 &
mbedtls=$!
fetch "$llvm_url" "$llvm_sha" -J "$dir/llvm" --strip-components=1 "$top/bin/clang-19" "$top/lib/clang/19/include"
wait "$sysroot"
wait "$mbedtls"
wait "$builder"
echo "debt-tools: all is there after $SECONDS s"
"$dir/llvm/bin/clang-19" --version | head -n 1
names >> "$GITHUB_ENV"
