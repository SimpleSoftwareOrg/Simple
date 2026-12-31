#!/bin/bash
# usage: [ONLY=<regex of names>] mutate.sh <worktree>; each mutation must fail a directed test and the fuzz
root=${1:-$PWD}
src=$root/systems/money/invoices/invoices_ask/src
pkg=//systems/money/invoices/invoices_ask
mutate() {
    local file=$1 from=$2 to=$3
    local text rest
    text=$(cat "$src/$file" && echo x) && text=${text%x} && rest=${text#*"$from"}
    if [ "$rest" = "$text" ] || [[ $rest == *"$from"* ]]; then echo "does not stand once in $file: $from" >&2; return 1; fi
    printf '%s' "${text%%"$from"*}$to$rest" > "$src/$file"
}
run() {
    local tests fuzz binary
    cd "$root"
    export GIT_DIR=/nonexistent-for-buck2-identity
    gate/tools/buck2 test $pkg/... --target-platforms toolchains//:linux_release >/dev/null 2>&1 && tests=survived || tests=killed
    binary=$(gate/tools/buck2 build $pkg:invoices_ask_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}')
    unset GIT_DIR
    setarch -R "$binary" -seed=1 -runs=200000 -reload=0 >/dev/null 2>&1 && fuzz=survived || fuzz=killed
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    [[ -z ${ONLY:-} || $name =~ $ONLY ]] || continue
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/money/invoices/invoices_ask/src
done <<'LIST'
kind_loop_stops_early@invoices_ask_values.c@kind <= INVOICES_ASK_KIND_ROOM && money_invoices_kind_name(kind).len > 0@kind <= INVOICES_ASK_KIND_ROOM && kind < 4
kind_loop_starts_late@invoices_ask_values.c@for (uint8_t kind = 1; kind <=@for (uint8_t kind = 2; kind <=
LIST
git -C "$root" status --short systems/money/invoices/invoices_ask/src
