# The borders between the parts of the tree (tools/borders/README.md): awk -v listing=FILE -f text.awk -f glue.awk -f macros.awk -f borders.awk
# FILE says what lies in the tree, a line each: `d PATH`, `f PATH`, `ascii PATH` and `utf8 PATH` (a file that is not that), `sign PATH LINE` (a line
# of a glue file with a sign that is not plain text), `entry PATH` (it defines an event entry), `hash PATH` (its directives need a closer look).
BEGIN {
    SCOPES = "tools/evscopes.toml"; APART = "tools/measure/apart/tests/measure_apart_test.c"; LIMIT = 2000
    split("module_may_use test_may_use driver_may_use edge_may_use view_may_use runtime_may_use", held, " ")
    for (at in held) lists[held[at]] = ""
    split("driver lib/drv edge lib/edge view lib/view runtime lib/rt", held, " ")
    for (at = 1; at < 8; at += 2) tier_root[held[at]] = held[at + 1]
    read_listing(); scopes(); read_packages(); find_helpers()
    for (at = 1; at <= packages; at++) check_package(package_at[at])
    check_locks(); check_applications(); check_apart(); check_kits(); check_macros()
    if (legacy_named == "") legacy_named = "no legacy root"
    printf "borders: %d packages with %d targets (%d test kits), %d glue files, %d catalog directories checked, the largest package %s with %d code lines; %d legacy packages under %s not checked; %d findings\n", packages, targets, kits, glue_files, catalogs, largest == "" ? "none" : largest, largest_lines, legacy_count, legacy_named, findings
    exit findings ? 1 : 0
}
function read_listing(    line, sort, path, state) {
    while ((state = (getline line < listing)) > 0) {
        sort = substr(line, 1, index(line, " ") - 1); path = substr(line, index(line, " ") + 1)
        if (sort == "d") is_dir[path] = 1
        else if (sort == "f") { is_file[path] = 1; file_at[++files] = path; if (path ~ /(^|\/)BUCK$/) has_buck[parent(path)] = 1 }
        else if (sort == "ascii") not_ascii[path] = 1
        else if (sort == "utf8") not_utf8[path] = 1
        else if (sort == "entry") defines_entry[path] = 1
        else if (sort == "sign") { bad_sign[substr(path, 1, index(path, " ") - 1), substr(path, index(path, " ") + 1) + 0] = 1 }
        else if (sort == "hash") { hash_at[++hashes] = path }
        else refuse("the listing says " line)
    }
    if (state < 0) refuse(listing ": cannot read")
}

# --- the packages, their targets and what kind of place a package is
function is_legacy(path,    root) { for (root in legacy_root) if (under(path, root)) return 1; return 0 }
function read_packages(    at, path, package, top, tops, one, own) {
    split("systems apps lib/mod lib/drv lib/edge lib/view lib/rt", top, " ")
    for (tops = 1; tops <= 7; tops++) for (at = 1; at <= files; at++) {
        path = file_at[at]
        if (path !~ /\/BUCK$/) continue
        package = parent(path)
        if (!under(package, top[tops])) continue
        if (is_legacy(package)) { legacy_count++; continue }
        package_at[++packages] = package; known[package] = 1; first_target[package] = targets + 1
        buck(package); last_target[package] = targets
    }
    for (at = 1; at <= files; at++) {
        path = file_at[at]
        if (path !~ /\.[ch]$/) continue
        for (package = parent(path); package != ""; package = parent(package)) {
            if (package in has_buck) { if (package in known) source[package, ++sources[package]] = path; break }
            if (base(package) == "tests") break
        }
    }
}
function target(rule, package, path, line,    at, number, one, held, key, where, testing, kinds) {
    where = path ":" line
    if (rule !~ /^c_(library|test|fuzz|embed|binary|shared|perf|mutants)$/) refuse(where ": rule '" rule "' or its positional arguments not understood")
    targets++; t_package[targets] = package; t_rule[targets] = rule; t_line[targets] = line
    t_name[targets] = key_text("name", path, line)
    t_kit[targets] = is_kit(rule); t_test[targets] = t_kit[targets] || rule ~ /^c_(test|fuzz|perf|mutants)$/
    kits += t_kit[targets]; target_at[package, t_name[targets]] = targets
    held = ""
    split("deps exported_deps tests perf", key, " ")
    for (at = 1; at <= 4; at++) if (key[at] in key_from) held = held key_list(key[at], path, line)
    if ("module" in key_from) held = held key_text("module", path, line) "\n"
    number = split(held, one, "\n") - 1; kinds = kind_of(package)
    for (at = 1; at <= number; at++) {
        if (one[at] ~ /^(gate|root)\/\// && !t_test[targets] && !((kinds in tier_root) && one[at] ~ /^gate\/\/third_party\//))
            refuse(where ": '" one[at] "': only a test target may depend on the gate cell, and a library its gate//third_party code")
        dep_label[targets, at] = one[at]; dep_package[targets, at] = label_package(one[at], package, where)
    }
    deps[targets] = number
    t_src[targets] = ("src" in key_from) && key_from["src"] == key_to["src"] ? token[key_from["src"]] : ""
    t_srcs[targets] = ("srcs" in key_from) ? list_of(key_from["srcs"], key_to["srcs"]) : ""
}
function label_package(label, package, where) {
    if (label ~ /^:/) return package
    if (label ~ /^(gate|root)\/\//) return ""
    if (label !~ /^(simple)?\/\/[a-z0-9_]+(\/[a-z0-9_]+)*(:[A-Za-z0-9_.+-]+)?$/) refuse(where ": dependency label '" label "' not understood")
    sub(/^(simple)?\/\//, "", label); sub(/:.*$/, "", label)
    return label
}
function label_target(number, at,    label, package) { # the target that a dependency names, 0 for none of ours
    label = dep_label[number, at]; package = dep_package[number, at]
    if (package == "") return 0
    label = label ~ /:/ ? substr(label, index(label, ":") + 1) : base(package)
    return (package, label) in target_at ? target_at[package, label] : 0
}
function kind_of(package,    part, count) { # sets of_system and of_part too
    count = split(package, part, "/"); of_system = ""; of_part = ""
    if (part[1] == "systems") {
        of_system = part[2]
        if (count == 3) return part[3] == "foreign" || part[3] == "system" ? part[3] : "unknown"
        if (count != 4) return "unknown"
        if (package in helper) { of_part = part[3]; return "helper" }
        if (part[3] == "system") return "system-tests"
        if (part[3] == "foreign") return "unknown"
        of_part = part[3]
        if (part[3] == "shared") return (package in shared_helper) ? "shared-helper" : "shared"
        return part[4] == "catalog" ? "catalog" : "module"
    }
    if (part[1] == "apps") return count > 1 ? "composition" : "unknown"
    if (part[1] != "lib" || count < 3) return "unknown"
    if (part[2] == "mod") return count == 3 ? "generic" : count > 4 ? "unknown" : part[4] == "catalog" ? "library-catalog" : "generic"
    if (part[2] == "drv") return "driver"
    if (part[2] == "rt") return "runtime"
    return part[2] == "edge" || part[2] == "view" ? part[2] : "library"
}
function declared(package, kinds,    part) {
    if (kinds == "unknown") return 0
    split(package, part, "/")
    if (part[1] == "systems") return (part[1] "/" part[2]) in system_name
    return part[1] != "apps" || (part[1] "/" part[2]) in app_at
}

# --- helpers: packages of a system without glue and without a descriptor
function names_module(package,    at, number, found) {
    for (at = 1; at <= sources[package]; at++) {
        ascii(source[package, at]); load(source[package, at])
        for (number = 1; number <= lines; number++) if (plain[number] ~ /(^|[^A-Za-z0-9_])ev_module([^A-Za-z0-9_]|$)/) return 1
    }
    return 0
}
function find_helpers(    at, package, part, count, changed, number, to, label) {
    for (at = 1; at <= packages; at++) {
        package = package_at[at]; count = split(package, part, "/")
        if (count != 4 || part[1] != "systems" || part[3] == "foreign" || part[3] == "system") continue
        if (part[3] == "shared") {
            if (package !~ /^systems\/[a-z][a-z0-9_]*\/shared\/[a-z][a-z0-9_]*$/) continue
            why_not[package] = shared_shape(package)
            if (why_not[package] == "") candidate[package] = 1
        } else if (part[4] != "catalog" && (package "/" part[4] ".h") in is_file && !((package "/src/" part[4] "_glue.c") in is_file) && !names_module(package)) helper[package] = 1
    }
    do {
        changed = 0; split("", removed)
        for (package in candidate) for (number = first_target[package]; number <= last_target[package] && !(package in removed); number++) {
            if (t_test[number]) continue
            for (to = 1; to <= deps[number]; to++) if (dep_package[number, to] != package && !is_pure(dep_package[number, to], part_of(package, 2))) {
                removed[package] = dep_label[number, to]; break
            }
        }
        for (package in removed) { why_not[package] = "it depends on " removed[package]; delete candidate[package]; changed = 1 }
    } while (changed)
    for (package in candidate) shared_helper[package] = 1
}
function part_of(path, number,    part) { split(path, part, "/"); return part[number] }
function is_pure(package, mine) {
    if (package ~ /^lib\//) return allowed(package, lists["module_may_use"]) && package !~ /^lib\/(rt|drv|edge|mod|view)(\/|$)/
    return (package in candidate) && part_of(package, 2) == mine
}
function shared_shape(package,    at, path) {
    for (at = 1; at <= files; at++) {
        path = file_at[at]
        if (index(path, package "/src/") == 1 && substr(path, length(package) + 6) ~ /^[A-Za-z0-9_]*_glue(_[A-Za-z0-9_]+)?\.c$/) return "it has a glue file in src/"
    }
    for (path in is_dir) if (index(path, package "/") == 1 && base(path) == "catalog") return "it holds a catalog or a .lock file"
    for (at = 1; at <= files; at++) if (index(file_at[at], package "/") == 1 && file_at[at] ~ /\.lock$/) return "it holds a catalog or a .lock file"
    return names_module(package) ? "it names ev_module" : ""
}
function allowed(path, held,    part, parts_of, entry, entries, want, wants, at, to, same) { # a list allows a folder and all below it; `*` is one part
    entries = split(held, entry, "\n") - 1; parts_of = split(path, part, "/")
    for (at = 1; at <= entries; at++) {
        wants = split(entry[at], want, "/"); same = wants <= parts_of
        for (to = 1; same && to <= wants; to++) same = want[to] == "*" || want[to] == part[to]
        if (same) return 1
    }
    return 0
}

# --- who may depend on whom
function is_module(kinds) { return kinds == "module" || kinds == "shared" || kinds == "generic" }
function check_package(package,    kinds, mine, own, number, at) {
    kinds = kind_of(package); mine = of_system; own = of_part
    if (!declared(package, kinds)) {
        for (number = first_target[package]; number <= last_target[package]; number++)
            finding("target-without-scope", package "/BUCK:" t_line[number], t_name[number] " is in no declared system or application root, or in no path kind")
    } else {
        for (number = first_target[package]; number <= last_target[package]; number++) {
            for (at = 1; at <= deps[number]; at++) if (dep_package[number, at] != "" && dep_package[number, at] != package) check_edge(number, at, kinds, mine, own)
            if (kinds == "system-tests" && !t_test[number])
                finding("system-tests-only", package "/BUCK:" t_line[number], t_name[number] " is no test and no test kit; a package below system/ holds only those")
        }
        if (is_module(kinds)) { check_calls(package); check_glue(package, kinds == "generic") }
        if (kinds == "helper") check_catalog_use(package)
    }
    check_size(package)
}
function edge(number, at, rule, why) { finding(rule, t_package[number] "/BUCK:" t_line[number], t_name[number] " depends on " dep_label[number, at] ": " why) }
function check_edge(number, at, kinds, mine, own,    package, other, other_system, other_part, shown, testing, held) {
    package = dep_package[number, at]; testing = t_test[number]
    if (kinds in tier_root) {
        held = lists[kinds "_may_use"] (testing ? lists["test_may_use"] : "")
        if (!under(package, tier_root[kinds]) && !allowed(package, held)) edge(number, at, "library-reaches-outside", "'" package "' is outside " kinds "_may_use" (testing ? " and test_may_use" : "") " and " tier_root[kinds])
    } else if ((is_module(kinds) || kinds ~ /^(catalog|foreign|library-catalog|shared-helper)$/) && package ~ /^lib\//) {
        held = lists["module_may_use"] (testing ? lists["test_may_use"] : "")
        if (!allowed(package, held)) edge(number, at, "module-reaches-host", "'" package "' is outside module_may_use" (testing ? " and test_may_use" : ""))
    }
    if ((kinds == "generic" || kinds == "library-catalog") && package ~ /^(systems|apps)\//) edge(number, at, "generic-reaches-system", "'" package "' is under systems/ or apps/")
    if (package !~ /^systems\//) return
    other = kind_of(package); other_system = of_system; other_part = of_part
    shown = (("systems/" other_system) in system_name) ? system_name["systems/" other_system] : other_system
    if (other == "helper" && !testing && (mine != other_system || own != other_part)) {
        edge(number, at, "helper-used-outside", "'" package "' is a helper of " other_system "/" other_part ", used outside its subsystem"); return
    }
    if (other == "shared-helper" && !testing && mine != other_system) {
        edge(number, at, "shared-helper-used-outside", "'" package "' is a shared helper of system " other_system ", used outside it"); return
    }
    if (mine == "") return
    if (kinds == "helper" && !testing && other ~ /^(module|catalog|foreign|system)$/ && !(other == "catalog" && other_system == mine && other_part == own)) {
        edge(number, at, "helper-depends-on-module", "'" package "' is a " other ", not a lib/ library, a shared module or the catalog of its own subsystem"); return
    }
    if (testing && kinds ~ /^(module|shared|helper|shared-helper)$/) {
        if (other == "catalog" || other == "foreign") return
        if (other == "system" || other_system != mine) edge(number, at, "test-reaches-component", "a " other " of system '" shown "'")
        else if (other == "module" && other_part != own) edge(number, at, "test-reaches-component", "a module of subsystem '" other_part "'")
        return
    }
    if (other_system != mine) {
        if (kinds ~ /^(module|shared|catalog|foreign|system|system-tests|helper|shared-helper)$/ && other != "catalog" && other != "foreign") edge(number, at, "crosses-system", "'" package "' is a " other " of system '" shown "'")
        return
    }
    if (kinds == "module" && other == "module" && other_part != own) edge(number, at, "crosses-subsystem", "'" package "' is a module of subsystem '" other_part "'")
}
function check_kits(    number, at, to) {
    for (number = 1; number <= targets; number++) for (at = 1; !t_test[number] && at <= deps[number]; at++) {
        to = label_target(number, at)
        if (to && t_kit[to]) finding("testkit-in-product", t_package[number] "/BUCK:" t_line[number], t_name[number] " is a " t_rule[number] ", not a test, and depends on the test kit " dep_label[number, at])
    }
}

# --- what stands in the sources of a package
function check_size(package,    at, number, total) {
    total = 0
    for (at = 1; at <= sources[package]; at++) {
        if (source[package, at] in not_utf8) refuse(source[package, at] ": not UTF-8 text")
        load(source[package, at])
        for (number = 1; number <= lines; number++) if (code[number] ~ /[^ \t\r\f\v]/) total++
    }
    if (total > largest_lines || (total == largest_lines && package > largest)) { largest_lines = total; largest = package }
    if (total > LIMIT) finding("module-too-large", package, total " code lines, limit " LIMIT " (comments, blank lines, tests/ and subdirectories with their own BUCK not counted)")
}
function check_calls(package,    at, path, number, name, seen, inside) {
    name = base(package)
    for (at = 1; at <= sources[package]; at++) {
        path = source[package, at]; inside = substr(path, length(package) + 2); ascii(path); load(path); seen = 0
        for (number = 1; number <= lines; number++) {
            if (inside !~ /^src\/[A-Za-z0-9_]+_glue\.c$/ && raw[number] ~ /(^|[^A-Za-z0-9_])((ev_reserve|ev_view_state)[ \t]*\(|(out|view)[ \t]*->)/) finding("raw-contract-call", path ":" number, raw[number])
            if (!seen && !is_glue(inside, name) && code[number] ~ /^[ \t]*(static[ \t]+)?(const[ \t]+)?((ev_module|ev_handler|ev_fold|ev_selector|ev_read|ev_emit)[ \t]+[A-Za-z0-9_]+|ev_entry[ \t]*\*[ \t]*const[ \t]+[A-Za-z0-9_]+)[ \t]*(\[[^]]*\])?[ \t]*=/) {
                seen = 1; finding("declaration-outside-glue", path ":" number, "a module object or slot table outside the glue files src/" name "_glue.c and src/" name "_glue_<n>.c")
            }
        }
    }
}
function is_glue(inside, name) { return inside == "src/" name "_glue.c" || (index(inside, "src/" name "_glue_") == 1 && substr(inside, length(name) + 11) ~ /^[1-9][0-9]*\.c$/) }

# A helper takes types and constants from a catalog, never a function or a table.
function check_catalog_use(package,    at, path, number, rest, name, seen) {
    if (!catalog_read) read_catalog_names()
    for (at = 1; at <= sources[package]; at++) {
        path = source[package, at]; ascii(path); load(path)
        for (number = 1; number <= lines; number++) {
            rest = plain[number]; split("", seen)
            while (match(rest, /[A-Za-z0-9_]+/)) {
                name = substr(rest, RSTART, RLENGTH); rest = substr(rest, RSTART + RLENGTH)
                if ((name in catalog_name) && !(name in seen)) { seen[name] = 1; finding("helper-uses-catalog-table", path ":" number, "'" name "' is a function or table of " catalog_name[name] "; a helper may use its types and constants only") }
            }
        }
    }
}
function find_catalogs(    path, part, number) {
    if (catalogs_found) return
    catalogs_found = 1
    for (path in is_dir) {
        number = split(path, part, "/")
        if (part[1] == "systems" && !(("systems/" part[2]) in system_name)) continue
        if ((part[1] == "systems" && number == 3 && part[3] == "foreign") || (part[1] == "systems" && number == 4 && part[4] == "catalog" && part[3] !~ /^(foreign|system|shared)$/) ||
            (part[1] == "lib" && part[2] == "mod" && number == 4 && part[4] == "catalog" && part[3] !~ /^(foreign|system|shared)$/)) { is_catalog[path] = 1; catalogs++ }
    }
}
function read_catalog_names(    at, path, folder) {
    catalog_read = 1; find_catalogs()
    for (at = 1; at <= files; at++) {
        path = file_at[at]
        if (path !~ /^systems\/.*\.[ch]$/) continue
        for (folder = parent(path); folder != ""; folder = parent(folder)) {
            if (folder in is_catalog) { catalog_file(path, folder); break }
            if ((folder in has_buck) || base(folder) == "tests") break
        }
    }
}
function catalog_file(path, folder,    at, from, to, number) {
    ascii(path); statements(path)
    for (at = 1; at <= count; at++) {
        number = without_attributes(first[at], last[at])
        if (number && !is_silent(number, path ~ /\.h$/)) declared_names(number, folder)
    }
}
function without_attributes(from, to,    number, depth, inside) { # the statement in word[1..n]
    number = 0; depth = 0; inside = 0
    for (; from <= to; from++) {
        if (token[from] == "__attribute__" && !inside) { inside = 1; continue }
        if (!inside) { word[++number] = token[from]; continue }
        depth += (token[from] == "(") - (token[from] == ")"); inside = depth != 0
    }
    return number
}
function is_silent(number, header,    at, still, fixed, sign, call_first) { # no name that is known outside, or a constant
    if (word[1] == "typedef" || word[1] == "_Static_assert") return 1
    still = word[1] == "static" || (number > 1 && word[2] == "static"); fixed = word[1] == "const" || (number > 1 && word[2] == "const")
    if ((still || (number > 2 && word[3] == "static")) && !header) return 1
    if (!still || !fixed) return 0
    for (at = 1; at <= number; at++) {
        if (word[at] == "{" || word[at] == "[") return 0
        if (word[at] == "=" && !sign) sign = 1
        if (word[at] == "(" && !sign) call_first = 1
    }
    return sign && !call_first
}
function declared_names(number, folder,    at, depth, kept, round, start) { # one name for each declarator, braces left out
    kept = 0; depth = 0
    for (at = 1; at <= number; at++) {
        if (word[at] == "{") depth++
        if (!depth) word[++kept] = word[at]
        if (word[at] == "}") depth--
    }
    start = 1; round = 0
    for (at = 1; at <= kept; at++) {
        round += (index("({[", word[at]) > 0) - (index(")}]", word[at]) > 0)
        if (word[at] == "," && !round) { declarator(start, at - 1, folder); start = at + 1 }
    }
    if (start <= kept) declarator(start, kept, folder)
}
function declarator(from, to, folder,    at, stop, name) {
    for (stop = from; stop <= to && word[stop] !~ /^[[(=]$/; stop++) {}
    name = ""
    if (stop < to && word[stop] == "(" && word[stop + 1] == "*") {
        for (at = stop + 2; at <= to && name == ""; at++) if (word[at] ~ /^[A-Za-z_][A-Za-z0-9_]*$/) name = word[at]
    } else for (at = from; at < stop; at++) {
        if (word[at] !~ /^[A-Za-z_][A-Za-z0-9_]*$/ || word[at] ~ /^(struct|union|enum|extern|static|inline|const|volatile|_Noreturn|_Thread_local|_Atomic)$/) continue
        if (at == from || word[at - 1] !~ /^(struct|union|enum)$/) name = word[at]
    }
    if (name != "") catalog_name[name] = folder
}

# --- catalogs and their locks, applications and their tests
function check_locks(    folder, at, path, locks, embedded, tested, number, why) {
    find_catalogs()
    for (at = 1; at <= files; at++) if (file_at[at] ~ /\.lock$/ && (parent(file_at[at]) in is_catalog)) { lock_of[parent(file_at[at])]++; is_lock[file_at[at]] = 1 }
    for (folder in is_catalog) {
        embedded = 0; tested = 0; why = ""
        if (folder in known) for (number = first_target[folder]; number <= last_target[folder]; number++) {
            if (t_rule[number] == "c_embed" && ((folder "/" t_src[number]) in is_lock)) embedded = 1
            if (t_rule[number] == "c_test" && t_name[number] ~ /_lock_test$/) tested = 1
        }
        if (("/" folder "/") ~ /\/tests\//) why = "it lies under a tests directory, where no catalog and no lock is read"
        else if (!lock_of[folder]) why = "no *.lock file"
        else if (!embedded) why = "no c_embed of its lock file"
        if (!tested) why = why (why == "" ? "" : ", ") "no *_lock_test c_test"
        if (why != "") finding("catalog-without-lock", folder, why)
    }
}
function check_applications(    at) {
    for (at = 1; at <= applications; at++) {
        same_names(at)
        if (app_root[at] in is_dir) check_wiring(at)
        else print "application '" app_name[at] "': " app_root[at] " not present, not checked"
    }
}
function same_names(at,    number, package, kinds, name, group, size, one) { # two packages of one application with one last name have one C prefix
    for (number = 1; number <= packages; number++) {
        package = package_at[number]; kinds = kind_of(package)
        if (!is_module(kinds) && kinds != "shared-helper") continue
        if (package !~ /^lib\/mod\// && !((at, "systems/" of_system) in app_systems)) continue
        name = base(package); size[name]++
        if (!(name in one) || package < one[name]) one[name] = package
        group[name] = group[name] (group[name] == "" ? "" : " and ") package
    }
    for (name in size) if (size[name] > 1) finding("module-basename-twice", one[name] "/BUCK", group[name] " have the last directory name '" name "' in application '" app_name[at] "': one C prefix for several modules")
}
function check_wiring(at,    package, number, one, count_of, to, wired, called, path) {
    package = app_root[at] "/app"; wired = 0; called = 0
    if (package in known) for (number = first_target[package]; number <= last_target[package]; number++) {
        if (t_rule[number] != "c_test") continue
        count_of = split(t_srcs[number], one, "\n") - 1
        for (to = 1; to <= count_of; to++) {
            path = package "/" one[to]
            if (one[to] ~ /^tests\/[a-z0-9_]+_wiring_test\.c$/ && (path in is_file)) { wired = 1; if (calls_acts(path, app_name[at])) called = 1 }
        }
    }
    if (!wired) finding("application-without-wiring-test", app_root[at], "no c_test in " package "/BUCK lists an existing tests/*_wiring_test.c")
    else if (!called && links_acts(package)) finding("application-without-acts-wiring", app_root[at], "it links lib/mod/acts, and no wiring test of " package " calls acts_wiring_good(&" app_name[at] "_application)")
}
function calls_acts(path, name,    number, text) {
    ascii(path); load(path); text = " "
    for (number = 1; number <= lines; number++) text = text plain[number] " "
    return text ~ ("[^A-Za-z0-9_]acts_wiring_good[ \t]*[(][ \t]*&[ \t]*" name "_application[ \t]*[)]")
}
function links_acts(package,    number, queue, head, tail, seen, at, to) {
    head = 1; tail = 0
    if (package in known) for (number = first_target[package]; number <= last_target[package]; number++) if (!t_test[number]) { queue[++tail] = number; seen[number] = 1 }
    for (; head <= tail; head++) for (at = 1; at <= deps[queue[head]]; at++) {
        if (dep_package[queue[head], at] == "lib/mod/acts") return 1
        to = label_target(queue[head], at)
        if (to && !(to in seen)) { seen[to] = 1; queue[++tail] = to }
    }
    return 0
}
function check_apart(    number, text, at, listed) {
    if (!(APART in is_file)) { print APART " not present, not checked"; return }
    load(APART); text = ""
    for (number = 1; number <= lines; number++) text = text raw[number] " "
    at = index(text, "declared[] = {"); text = at ? substr(text, at) : ""; at = index(text, "};"); text = at ? substr(text, 1, at) " " : ""
    while (match(text, /&[A-Za-z0-9_]+_application[^A-Za-z0-9_]/)) { listed[substr(text, RSTART + 1, RLENGTH - 14)] = 1; text = substr(text, RSTART + RLENGTH - 1) }
    for (at = 1; at <= applications; at++) if (!(app_name[at] in listed) && (app_root[at] in is_dir)) finding("application-not-apart", app_root[at], APART " does not list &" app_name[at] "_application")
}
