#!/usr/bin/env bash
# The gate-debt ratchet of plan/wave5/gate-debt.md: the packages of lib/, apps/ and systems/ that hold a file changed between
# <base-rev> and the work tree (committed and uncommitted, untracked files too) are judged by the gate's tools/debt.sh against
# the lists of old findings, every tools/debt/*.tsv together (tools/debt/README.md). The lists only shrink: a line more, a higher count
# or a higher value than at <base-rev> is exit 1, and the packages of a line that went or fell are judged as if they were touched. A new
# list is born only together with a new pin of the gate, and each finding in it that an old list held with less is printed. Exit 0: no finding beyond the
# baseline (or no package touched); 1: findings beyond it, printed;
# 2: usage error, or no valid result: the tool cannot run or was stopped, a source did not scan, the temporary directory is full, or
# the report is not whole: the tool ended with 1 and reported no finding, or with 0 and reported one, or the findings of a rule are
# not as many as its line `count` says (these lines come last, so a report that was cut off misses them). The report is kept in memory
# and not in a file; the scans stay in a directory of our own until the end, so a disk that they filled is still full when we look.
# Environment: RIGOR_GATE_DIR, RIGOR_CLANG, RIGOR_SYSROOT, RIGOR_MBEDTLS (defaults: the lead's paths), DEBTCHECK_BASELINE (one list in the
# place of tools/debt/*.tsv of the work tree), DEBTCHECK_CELL (default simple), DEBTCHECK_JOBS (scans at a time, default 3),
# DEBTCHECK_BASE (the revision the touched set is taken against, default <base-rev>).
# A finding the gate prints beyond the baseline is credited as old debt (ruling CE3) when the baseline holds its key without the
# target (rule, file, function, detail) for some target, its count in its own target (the baseline's count there plus the printed
# ones) is at most the largest count any baseline target has for that key, and its value is at most the largest value any has.
# A duplicate-definition finding is credited (ruling CE4) when the baseline holds a duplicate-definition of the same name whose
# location list holds every location of the finding: a scan of some packages sees a part of the full run's list. A location the
# baseline does not list for that name, or a name it does not hold, stays beyond it, unless (ruling CE5) none of its location
# files and none of the BUCK files of their packages changed against the base: the duplicate was there, whole, at the base,
# and the full baseline run missed it because its judge batches did not put those targets together. indirect-cycle-possible
# is credited only as said below.
# Credited findings are printed with the baseline target or locations that cover them. A list can hold a finding of a header once: every
# target that includes the header has it again, and it is credited there. The exit is 1 only when a finding remains beyond the baseline.
# The length and the names of a file that c_embed writes are left out: they follow the embedded file, and the judge before gate 9e1c3601
# did not see these files. So is a declaration without a definition (declaration-type-mismatch, why "undefined"): only the touched packages
# are judged, and the definition can be in another. A definition of another type is a finding.
# An indirect-cycle-possible can come from the same blind spot: a callback goes to a function whose body is in a package that is not
# judged, and the gate then takes every function whose address is taken for a possible one, of whatever type. While such a finding remains,
# the same packages are judged as they are at the base. A finding that the base has as well, as often, with the same path and only such
# callbacks in it, is not of this change and is credited. Every other possible cycle is a finding. A kept-stack-address follows the calls
# only through the targets of its judge run, so it too comes and goes with the packages of the view: it is credited in the same way when the
# base has it as well, as often, with the same path. Neither is credited when its line left the lists in this change. What remains is
# printed as `remaining<TAB>FINDING`.
# The view at the base is always whole. A judge run of only the packages that such a finding names would credit too much: the receiver of a
# callback, a shorter path or a conversion of the pointer's type can be in any other touched package of the base, and no finding says so.
# What costs is the scan, and most sources read the same in both trees: the facts of such a source are taken from the run before. A source
# reads the same when it and every file it includes at the base hold the same bytes now. A file that only one of the trees has can stand
# before another one or answer __has_include: when the name of such a file is in what the source reads, the preprocessor must make the
# same text in both trees as well. Whatever cannot be compared is scanned. The targets are combined and judged again, all of them.
set -uo pipefail
export LC_ALL=C

stop() { echo "debtcheck: $1" >&2; exit 2; }

if [ "$#" -ne 1 ] || [ -z "$1" ]; then
    echo "usage: tools/debtcheck.sh <base-rev>" >&2
    exit 2
fi
base="${DEBTCHECK_BASE:-$1}"
root="$(git rev-parse --show-toplevel 2>/dev/null)" || stop "not inside a git work tree"
git -C "$root" rev-parse --verify --quiet "$base^{commit}" >/dev/null || stop "no such revision: $base"

changed_files() {
    git -C "$root" diff --name-only --no-renames "$base" -- || return 1
    git -C "$root" ls-files --others --exclude-standard
}

package_of() {
    local directory
    directory="$(dirname "$1")"
    while [ "$directory" != "." ] && [ "$directory" != "/" ]; do
        if [ -f "$root/$directory/BUCK" ]; then
            echo "$directory"
            return 0
        fi
        directory="$(dirname "$directory")"
    done
    return 1
}

touched_packages() {
    local file package
    while IFS= read -r file; do
        case "$file" in lib/* | apps/* | systems/*) ;; *) continue ;; esac
        if package="$(package_of "$file")"; then echo "$package"; fi
    done | sort -u
}

outermost() {
    local package kept=() other inside
    while IFS= read -r package; do
        inside=0
        for other in "${kept[@]+"${kept[@]}"}"; do
            case "$package/" in "$other"/*) inside=1 ;; esac
        done
        [ "$inside" -eq 1 ] && continue
        kept+=("$package")
        echo "$package"
    done
}

credit() {
    awk -F'\t' -v baseline="$1" -v changed_list="$2" -v base="$3" -v seen_at_base="$4" -v gone_list="$5" '
        BEGIN {
            OFS = "\t"
            while ((getline entry < changed_list) > 0) if (entry != "") changed[entry] = 1
            close(changed_list)
            while ((getline entry < seen_at_base) > 0) at_base[entry]++
            close(seen_at_base)
            while ((getline entry < gone_list) > 0) gone[entry] = 1
            close(gone_list)
            while ((getline entry < baseline) > 0) {
                if (split(entry, part, "\t") < 7) continue
                if (part[3] == "duplicate-definition") { places[part[6]] = places[part[6]] SUBSEP part[7]; continue }
                whole = part[3] OFS part[5] OFS part[6] OFS part[7]
                held[whole OFS part[4]] = part[1]
                if (!(whole in most_count) || part[1] + 0 > most_count[whole]) {
                    most_count[whole] = part[1] + 0; owner[whole] = part[4]
                }
                if (!(whole in most_value) || part[2] + 0 > most_value[whole]) most_value[whole] = part[2] + 0
            }
        }
        function locations(detail, into,    text) {
            text = detail
            sub(/^\{"locations":\["/, "", text)
            sub(/"\]\}$/, "", text)
            return split(text, into, "\",\"")
        }
        function covering(name, detail,    lists, count, index_, held, wanted, wanted_count, place, inside, found) {
            count = split(places[name], lists, SUBSEP)
            wanted_count = locations(detail, wanted)
            for (index_ = 2; index_ <= count; index_++) {
                delete inside
                found = locations(lists[index_], held)
                for (place = 1; place <= found; place++) inside[held[place]] = 1
                for (place = 1; place <= wanted_count; place++) if (!(wanted[place] in inside)) break
                if (place > wanted_count) return lists[index_]
            }
            return ""
        }
        function package_buck(location,    directory, probe, entry) {
            directory = location
            while (sub(/\/[^\/]*$/, "", directory)) {
                probe = directory "/BUCK"
                if ((getline entry < probe) >= 0) { close(probe); return probe }
            }
            return ""
        }
        function unchanged(detail,    wanted, wanted_count, place, buck) {
            wanted_count = locations(detail, wanted)
            if (wanted_count == 0) return 0
            for (place = 1; place <= wanted_count; place++) {
                if (wanted[place] in changed) return 0
                buck = package_buck(wanted[place])
                if (buck == "" || buck in changed) return 0
            }
            return 1
        }
        function blind(detail,    sites) { # every site of the cycle hands a callback to a function that is not judged
            sites = detail
            if (!sub(/^.*"sites":\[/, "", sites)) return 0
            sub(/\]\}$/, "", sites)
            return sites ~ /^"[^" ]+ callback:[A-Za-z_][A-Za-z0-9_]*"(,"[^" ]+ callback:[A-Za-z_][A-Za-z0-9_]*")*$/
        }
        $1 == "count" || NF < 5 { next }
        $3 ~ /^buck-out\// && $1 ~ /^(file-length|reserved-identifier|identifier-collision)$/ { print "credited", $0, "a generated file"; generated++; next }
        $1 == "declaration-type-mismatch" && index($5, "\"why\":\"undefined\"") { print "credited", $0, "defined elsewhere, or nowhere"; elsewhere++; next }
        {
            rule[NR] = $1; target[NR] = $2; file = $3; sub(/:[0-9]*$/, "", file); detail = $5; value[NR] = ""
            if (match(detail, / value=[0-9]+$/)) { value[NR] = substr(detail, RSTART + 7) + 0; detail = substr(detail, 1, RSTART - 1) }
            key[NR] = $1 OFS file OFS $4 OFS detail; line[NR] = $0; name[NR] = $4; detail_of[NR] = detail
            whole_of[NR] = $1 OFS $2 OFS file OFS $4 OFS detail
            printed[key[NR] OFS $2]++; order[++lines] = NR
        }
        END {
            for (index_ = 1; index_ <= lines; index_++) {
                at = order[index_]; known = key[at]
                if (rule[at] == "duplicate-definition") {
                    cover = covering(name[at], detail_of[at])
                    if (cover != "") { print "credited", line[at], "covered by the baseline locations " cover; credited++ }
                    else if (unchanged(detail_of[at])) { print "credited", line[at], "unchanged since " base; credited++ }
                    else { print "remaining", line[at]; remaining++ }
                    continue
                }
                fixed = rule[at] == "indirect-cycle-possible"
                seen = fixed ? blind(detail_of[at]) : rule[at] == "kept-stack-address"
                if (seen && !(whole_of[at] in gone) && printed[known OFS target[at]] <= at_base[whole_of[at]]) {
                    print "credited", line[at], "the same in the same packages of " base; credited++
                    continue
                }
                count = held[known OFS target[at]] + printed[known OFS target[at]]
                old = !fixed && (known in most_count) && count <= most_count[known] && (value[at] == "" || value[at] <= most_value[known])
                if (old) { print "credited", line[at], "old debt of " owner[known]; credited++ }
                else { print "remaining", line[at]; remaining++ }
            }
            if (generated) printf "debtcheck: %d finding(s) of the length and the names of generated files left out\n", generated
            if (elsewhere) printf "debtcheck: %d declaration(s) without a definition in the judged packages left out\n", elsewhere
            printf "debtcheck: %d finding(s) beyond the baseline credited as old debt, %d remaining\n", credited, remaining
            exit remaining > 0 ? 1 : 0
        }'
}

whole() { # whole STATUS < REPORT: says why the report does not fit to the exit code STATUS or to its own `count` lines, and fails then
    awk -F'\t' -v status="$1" '
        $1 == "count" { counted[$2] = $3; sub(/^[0-9]+ findings, /, "", counted[$2]); counted[$2] += 0; next }
        NF >= 5 { found[$1]++; findings++ }
        END {
            if (status == 1 && !findings) why = "the tool ended with 1 and reported no finding"
            if (status == 0 && findings) why = "the tool ended with 0 and reported " findings " finding(s)"
            for (rule in found) if (!(rule in counted)) why = "the report is cut off: no count of " rule
            for (rule in counted) if (counted[rule] != found[rule] + 0)
                why = "the report is not whole: " found[rule] + 0 " of " counted[rule] " finding(s) of " rule
            if (why != "") print why
            exit why != ""
        }'
}

list_names() { # the lists of old findings, those of the base and those of the work tree
    git -C "$root" ls-tree --name-only "$base" -- tools/debt/ || return 1
    (cd "$root" && find tools/debt -maxdepth 1 -type f 2>/dev/null)
    return 0
}

pin() { git -C "$root" ls-tree "$1" gate | awk '{ print $3 }'; }

compare_lists() { # compare_lists OLD NOW: `grown<TAB>LINE` for what NOW has beyond OLD, `less<TAB>FILE` for a file of what it has no more, `gone<TAB>KEY`
    awk -F'\t' '
        FNR == 1 { side++ }
        NF < 7 { next }
        { key = $3 FS $4 FS $5 FS $6 FS $7; kept[side, key] = 1 }
        side == 1 { if ($1 + 0 > count[key]) count[key] = $1 + 0; if ($2 + 0 > value[key]) value[key] = $2 + 0; old[key] = 1; next }
        { if ($1 + 0 > count_now[key]) count_now[key] = $1 + 0; if ($2 + 0 > value_now[key]) value_now[key] = $2 + 0 }
        !(key in old) || $1 + 0 > count[key] || $2 + 0 > value[key] { print "grown\t" $0 }
        END {
            for (key in old) {
                if (count_now[key] == count[key] && value_now[key] == value[key]) continue
                print "gone\t" key
                split(key, part, FS)
                if (part[2] != "") { sub(/^\/\//, "", part[2]); sub(/:.*/, "", part[2]); print "less\t" part[2] "/BUCK"; continue }
                gsub(/^\{"locations":\["|"\]\}$/, "", part[5])
                gsub(/","/, "\nless\t", part[5])
                print "less\t" part[5]
            }
        }' <(echo; cat "$1") <(echo; cat "$2")
}

whole_numbers() { # whole_numbers LIST...: every line begins with a count and a value
    local bad
    bad="$(awk -F'\t' '$1 !~ /^(0|[1-9][0-9]*)$/ || $2 !~ /^(0|[1-9][0-9]*)$/ { print FNR ": " $0; exit }' "$@")" || stop "the lists cannot be read"
    [ -z "$bad" ] || stop "a count or a value in the lists is no whole number, line $bad"
}

look_at_lists() { # fills $work/less with the files whose findings left the lists, $work/gone with these findings; 1: a list grew
    local names name born=0 grown
    names="$(list_names)" || stop "the lists of $base cannot be read"
    : > "$work/old"; : > "$work/now"; : > "$work/born"
    while IFS= read -r name; do
        [[ "$name" =~ ^tools/debt/[^/]+\.tsv$ ]] || continue
        if git -C "$root" cat-file -e "$base:$name" 2>/dev/null; then
            git -C "$root" show "$base:$name" >> "$work/old" || stop "$name of $base cannot be read"
            [ ! -f "$root/$name" ] || cat "$root/$name" >> "$work/now" || stop "$name cannot be read"
        elif [ "$(pin "$base")" = "$(pin HEAD)" ]; then
            echo "debtcheck: $name: a new list of old findings comes only with a new pin of the gate" >&2
            return 1
        else
            cat "$root/$name" >> "$work/born" || stop "$name cannot be read"
            born=1
        fi
    done < <(sort -u <<< "$names")
    whole_numbers "$work/now" "$work/born"
    compare_lists "$work/old" "$work/now" > "$work/compared" || stop "the lists cannot be compared"
    grown="$(sed -n 's/^grown\t//p' "$work/compared")"
    if [ -n "$grown" ]; then
        printf '%s\n' "$grown"
        echo "debtcheck: these lines are more than the lists of $base hold: the lists only shrink" >&2
        return 1
    fi
    if [ "$born" = 1 ]; then
        echo "debtcheck: a new gate and a new list with it, $(wc -l < "$work/born") line(s). Of them the old lists held with less:"
        awk -F'\t' 'FNR == NR { old[$3 FS $4 FS $5 FS $6 FS $7] = $1 " " $2; next }
            ($3 FS $4 FS $5 FS $6 FS $7) in old { print "raised\t" $0 "\twas " old[$3 FS $4 FS $5 FS $6 FS $7] }' "$work/old" "$work/born"
    fi
    sed -n 's/^gone\t//p' "$work/compared" > "$work/gone" || stop "the lists cannot be compared"
    sed -n 's/^less\t//p' "$work/compared" | sort -u > "$work/less"
}

work="$(mktemp -d "${TMPDIR:-/tmp}/debtcheck.XXXXXX")" || stop "cannot make a temporary directory"
trap 'rm -rf -- "$work"' EXIT
look_at_lists || exit 1
list="$(changed_files)" || stop "git diff against $base failed"
touched="$(printf '%s\n' "$list" | cat - "$work/less" | touched_packages | outermost)" || stop "the touched packages cannot be listed"
mapfile -t packages < <(printf '%s' "$touched")
if [ "${#packages[@]}" -eq 0 ]; then
    echo "debtcheck: no package touched against $base, nothing to judge"
    exit 0
fi

echo "debtcheck: ${#packages[@]} package(s) touched against $base: ${packages[*]}"

gate="${RIGOR_GATE_DIR:-/data/simple-cache/gate-debt}"
clang="${RIGOR_CLANG:-/data/simple-cache/gate-tc/llvm/bin/clang-19}"
sysroot="${RIGOR_SYSROOT:-/data/simple-cache/gate-tc/sysroot}"
mbedtls="${RIGOR_MBEDTLS:-/data/simple-cache/gate-tc/mbedtls}"
[ -f "$gate/tools/debt.sh" ] || stop "no gate directory with tools/debt.sh at $gate (RIGOR_GATE_DIR)"
[ -x "$gate/out/release/rigor" ] || stop "the gate at $gate has no built programs in out/release"
[ -x "$clang" ] || stop "no clang at $clang (RIGOR_CLANG)"
[ -d "$sysroot" ] || stop "no sysroot at $sysroot (RIGOR_SYSROOT)"
lists=("$root"/tools/debt/*.tsv)
[ -z "${DEBTCHECK_BASELINE:-}" ] || lists=("$DEBTCHECK_BASELINE")
[ -f "${lists[0]}" ] || stop "no baseline at ${lists[0]}"
whole_numbers "${lists[@]}"
baseline="$work/baseline.tsv"
# One list for the tool, which wants a key once: the higher numbers count.
awk -F'\t' '{ key = $3 FS $4 FS $5 FS $6 FS $7 }
    !(key in count) || $1 + 0 > count[key] + 0 { count[key] = $1 }
    !(key in value) || $2 + 0 > value[key] + 0 { value[key] = $2 }
    END { for (key in count) print count[key] FS value[key] FS key }' "${lists[@]}" > "$baseline" || stop "the lists cannot be read"

cd "$root" || stop "cannot enter $root"
printf '%s\n' "$list" > "$work/changed" || stop "cannot write the changed files"
programs="${RIGOR_PROGRAMS:-$gate/out/release}"
judge() { # judge NAME PACKAGE...: judges the packages below the current directory with $programs; sets status and report
    local why name="$1"
    shift
    report="$(RIGOR_GATE_DIR="$gate" RIGOR_CLANG="$clang" RIGOR_SYSROOT="$sysroot" RIGOR_MBEDTLS="$mbedtls" \
        RIGOR_PROGRAMS="$programs" bash "$gate/tools/debt.sh" \
        --work "$work/scans.$name" --cell "${DEBTCHECK_CELL:-simple}" --jobs "${DEBTCHECK_JOBS:-3}" --baseline "$baseline" "$@")"
    status=$?
    [ "$status" -le 1 ] || { print_report; stop "the tool ended with $status: there is no result"; }
    if [[ $'\n'"$report" =~ $'\n'(count$'\t')?unit-not-scanned$'\t' ]]; then
        print_report
        stop "a source did not scan (unit-not-scanned): the result is not valid"
    fi
    why="$(printf '%s\n' "$report" | whole "$status")" || { print_report; stop "${why:-the report cannot be read}: the result is not valid"; }
    head -c 1048576 /dev/zero > "$work/room" || stop "${TMPDIR:-/tmp} is full: the result is not valid"
}

verdict() { # says in $work/verdict what of the report is old, and sets status to 0 when nothing else is left
    printf '%s\n' "$report" | credit "$baseline" "$work/changed" "$base" "$work/at_base" "$work/gone" > "$work/verdict"
    case $? in
        0) status=0 ;;
        1) status=1 ;;
        *) stop "the credit of old header debt failed" ;;
    esac
}

print_report() { [ -z "$report" ] || printf '%s\n' "$report" || stop "cannot print the report"; }

of_the_view() { # the findings of a report that depend on the packages judged with them, without their lines
    awk -F'\t' '$1 == "indirect-cycle-possible" || $1 == "kept-stack-address" { sub(/:[0-9]*$/, "", $3); print $1 FS $2 FS $3 FS $4 FS $5 }'
}

reads() { # reads TREE SOURCE TEXT COMPILER...: what the preprocessor makes of SOURCE in TREE, into TEXT
    local tree="$1" source="$2" text="$3"
    shift 3
    (cd "$tree" && "$@" -E -o "$text" "$source") 2>/dev/null
}

contents() { # contents TREE LIST TEXT: the files of LIST, each below its name, into TEXT
    local files
    mapfile -t files < "$2" && (cd "$1" && tail -v -n +1 -- "${files[@]}") > "$3" 2>/dev/null
}

same_reading() { # same_reading SOURCE SCRATCH COMPILER...: SOURCE reads the same in the tree of the first run and in that of the base
    local source="$1" scratch="$2" now="$DEBTCHECK_SCANS.now" base="$DEBTCHECK_SCANS.base"
    shift 2
    cmp -s -- "$now/tree/$source" "$base/tree/$source" || return 1
    reads "$base/tree" "$source" "$scratch.base" "$@" || return 1
    sed -n 's/^# [0-9][0-9]* "\([^"<][^"]*\)".*/\1/p' "$scratch.base" | sort -u > "$scratch.files" && [ -s "$scratch.files" ] || return 1
    contents "$base/tree" "$scratch.files" "$scratch.old" || return 1
    sed "s|^$base/|$now/|" "$scratch.files" > "$scratch.there" && contents "$now/tree" "$scratch.there" "$scratch.new" || return 1
    sed "s|^==> $now/|==> $base/|" "$scratch.new" | cmp -s - "$scratch.old" || return 1
    grep -qaF -f "$DEBTCHECK_SCANS.lone" "$scratch.old"
    case $? in 0) ;; 1) return 0 ;; *) return 1 ;; esac
    reads "$now/tree" "$source" "$scratch.now" "${@//"$base"/"$now"}" && sed "s|$now/|$base/|g" "$scratch.now" | cmp -s - "$scratch.base"
}

scan_or_take() { # scan_or_take ARGUMENT...: the gate's rigor-scan at the base; the facts of a source that reads the same are taken
    local at=1 source="" result="" facts now="$DEBTCHECK_SCANS.now" base="$DEBTCHECK_SCANS.base" same=1
    while [ "$at" -lt "$#" ] && [ "${!at}" != "--" ]; do
        case "${!at}" in
            --src) at=$((at + 1)); source="${!at}" ;;
            --out) at=$((at + 1)); result="${!at}" ;;
        esac
        at=$((at + 1))
    done
    facts="$now/tree/$result"
    if [ "$1 ${2:-}" = "structure_scan unit" ] && [ -n "$source" ] && [ "$(cat -- "$facts.rc" 2>/dev/null)" = 0 ]; then
        same_reading "$source" "$PWD/$result.read" "${@:at+1}" && sed "s|$now/|$base/|g" "$facts" > "$result"
        same=$?
        rm -f -- "$result.read".*
        [ "$same" -ne 0 ] || { echo "$source" > "$result.taken"; return 0; }
    fi
    "$DEBTCHECK_PROGRAMS/rigor-scan" "$@"
}

lone_names() { # the names of the files that only one of the trees has; an empty one, which is in every text, when a c_embed can be new or gone
    local name
    { git -C "$root" diff --name-only --no-renames --diff-filter=ADT "$base" -- && git -C "$root" ls-files --others; } |
        sed '/^buck-out\//d; s|.*/||; s|"$||' || return 1
    while IFS= read -r name; do
        case "$name" in */BUCK) ;; *) continue ;; esac
        if { git -C "$root" show "$base:$name"; cat -- "$root/$name"; } 2>/dev/null | grep -c c_embed > /dev/null; then echo; fi
    done < "$work/changed"
}

programs_of_the_base() { # the gate's programs, with scan_or_take in the place of rigor-scan
    local program
    mkdir "$work/programs" || return 1
    for program in rigor bin2c; do ln -s "$(realpath -m -- "$programs/$program")" "$work/programs/$program" || return 1; done
    printf '#!/usr/bin/env bash\nset -uo pipefail\nscan_or_take "$@"\n' > "$work/programs/rigor-scan" && chmod +x "$work/programs/rigor-scan" || return 1
    DEBTCHECK_PROGRAMS="$(realpath -- "$programs")" && DEBTCHECK_SCANS="$(realpath -- "$work")/scans" || return 1
    export DEBTCHECK_PROGRAMS DEBTCHECK_SCANS
    export -f scan_or_take same_reading reads contents
    lone_names | sort -u > "$work/scans.lone" || return 1
    programs="$work/programs"
}

judge_the_base() { # fills $work/at_base with such findings that the same packages have at the base
    local package here=()
    rm -rf -- "$work/scans.now/runs" "$work/scans.now/tree/buck-out/v2/gen/${DEBTCHECK_CELL:-simple}/modules"
    mkdir "$work/base" && git -C "$root" archive "$base" | tar -x -C "$work/base" || stop "the files of $base cannot be laid out"
    for package in "${packages[@]}"; do [ ! -f "$work/base/$package/BUCK" ] || here+=("$package"); done
    [ "${#here[@]}" -gt 0 ] || return 0
    echo "debtcheck: a finding that depends on the packages judged: the same packages are judged as they are at $base"
    programs_of_the_base || stop "the programs for $base cannot be laid out"
    cd "$work/base" || stop "cannot enter the files of $base"
    judge base "${here[@]}"
    echo "debtcheck: of $(find "$work/scans.base/tree/" -name '*.json.rc' 2>/dev/null | wc -l) source(s) at $base," \
        "$(find "$work/scans.base/tree/" -name '*.json.taken' 2>/dev/null | wc -l) read the same now and were not scanned again"
    cd "$root" || stop "cannot enter $root"
    printf '%s\n' "$report" | of_the_view > "$work/at_base" || stop "the findings of $base cannot be written"
}

: > "$work/at_base"
: > "$work/verdict"
judge now "${packages[@]}"
if [ "$status" -eq 1 ]; then
    verdict
    if [ "$status" -eq 1 ] && grep -qE $'^remaining\t(indirect-cycle-possible|kept-stack-address)\t' "$work/verdict"; then
        kept="$report"
        judge_the_base
        report="$kept"
        verdict
    fi
fi
print_report
cat "$work/verdict" || stop "cannot print the verdict"
if [ "$status" -eq 0 ]; then
    echo "debtcheck: no finding beyond the baseline" || stop "cannot print the result"
else
    echo "debtcheck: findings beyond the lists of tools/debt: fix them; the lists only shrink" >&2
fi
exit "$status"
