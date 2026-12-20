#!/usr/bin/env bash
# tools/e2e/same-bytes.sh <base-commit>: compare the same-bytes digest listing
# built at <base-commit> against the working tree.
# Note: on every run without a remote cache, the base build in its fresh
# worktree fetches the toolchain archives again (~1.69 GB compressed).
# Exit 0 if equal or if the base resolves to a commit without tools/e2e/same-bytes.sh;
# exit 1 if the two listings differ;
# exit 2 on bad usage, an unresolvable base commit, a git error, a missing or
# dirty gate work tree, a gate HEAD mismatch, a missing .buckroot, an invalid
# printer path or listing, or a failed build or printer run.
set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <base-commit>" >&2
    exit 2
fi

base="$1"
root="$(CDPATH= cd -- "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)"
marker_file="tools/e2e/same-bytes.sh"
target="simple//tools/e2e/app:same_bytes_print"
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple)

die() {
    echo "same-bytes: $*" >&2
    exit 2
}

if ! base_commit="$(git -C "$root" rev-parse --verify --quiet "${base}^{commit}")"; then
    die "base commit does not resolve: $base"
fi

listed="$(git -C "$root" ls-tree --name-only "$base_commit" -- "$marker_file")" || die "cannot read tree of $base"
if [ -z "$listed" ]; then
    echo "base has no same-bytes target: nothing to compare"
    exit 0
fi

buckroot="$(git -C "$root" ls-tree --name-only "$base_commit" -- .buckroot)" || die "cannot read tree of $base"
if [ -z "$buckroot" ]; then
    die "base tree has no .buckroot: $base"
fi

if [ ! -e "$root/gate/.git" ]; then
    die "gate submodule is not initialised"
fi
head_pin="$(git -C "$root" rev-parse :gate)" || die "cannot read gate pin from index"
base_pin="$(git -C "$root" rev-parse "${base_commit}:gate")" || die "cannot read gate pin at $base"
gate_dirty="$(git -C "$root/gate" status --porcelain)" || die "cannot check gate work tree status"
if [ -n "$gate_dirty" ]; then
    die "gate work tree is dirty"
fi
gate_head="$(git -C "$root/gate" rev-parse HEAD)" || die "cannot read gate checkout HEAD"
if [ "$gate_head" != "$head_pin" ]; then
    die "gate checkout HEAD does not match index pin"
fi

workdir="$root/buck-out/same-bytes"
mkdir -p "$workdir" || die "cannot create $workdir"
run_dir="$(mktemp -d "$workdir/run.XXXXXX")" || die "cannot create temp dir under $workdir"
wt="$run_dir/base"

cleanup() {
    if [ -d "$wt" ]; then
        if [ -x "$wt/gate/tools/buck2" ]; then
            (CDPATH= cd -- "$wt" && ./gate/tools/buck2 kill >/dev/null 2>&1 || true)
        fi
        git -C "$root" worktree remove --force "$wt" >/dev/null 2>&1 || true
    fi
    rm -rf "$run_dir"
}
trap cleanup EXIT

git -C "$root" worktree add --detach "$wt" "$base_commit" >/dev/null || die "cannot add worktree for $base"

mkdir -p "$wt/gate" || die "cannot create $wt/gate"
if [ "$base_pin" = "$head_pin" ]; then
    tar -C "$root/gate" --exclude=./.git -cf - . | tar -C "$wt/gate" -xf - || die "cannot copy gate into worktree"
else
    git -C "$root/gate" archive "$base_pin" | tar -C "$wt/gate" -xf - || die "cannot archive gate pin $base_pin"
fi

echo "same-bytes: base build fetches the toolchain (~1.69 GB compressed) unless a remote or local cache is configured" >&2

build_and_run() {
    local side="$1" dir="$2" out="$3" built prog
    if ! built="$(CDPATH= cd -- "$dir" && ./gate/tools/buck2 build "${flags[@]}" --show-full-output "$target")"; then
        die "$side build failed"
    fi
    prog="$(awk '$1 ~ /:same_bytes_print$/ { sub(/^[^ ]+ /, ""); print }' <<< "$built")"
    if [ -z "$prog" ] || [ ! -x "$prog" ]; then
        die "$side printer binary not found"
    fi
    case "$prog" in
        "$dir"/buck-out/*) ;;
        *) die "$side printer not built in $dir/buck-out" ;;
    esac
    if [ "$side" = head ]; then
        case "$prog" in
            "$root"/buck-out/same-bytes/*) die "head printer path is inside buck-out/same-bytes" ;;
        esac
    fi
    if ! (CDPATH= cd -- "$dir" && "$prog") > "$out"; then
        die "$side printer run failed"
    fi
    if [ ! -s "$out" ]; then
        die "$side listing is empty"
    fi
    if ! grep -Eq '^[0-9a-f]{64}  data/events\.raw$' "$out"; then
        die "$side listing has no data/events.raw line"
    fi
}

build_and_run base "$wt" "$run_dir/base.txt"
(CDPATH= cd -- "$wt" && ./gate/tools/buck2 kill >/dev/null 2>&1 || true)

build_and_run head "$root" "$run_dir/head.txt"

diff_rc=0
diff -u --label base --label head "$run_dir/base.txt" "$run_dir/head.txt" || diff_rc=$?
if [ "$diff_rc" -eq 1 ]; then
    exit 1
elif [ "$diff_rc" -ne 0 ]; then
    die "diff failed"
fi
