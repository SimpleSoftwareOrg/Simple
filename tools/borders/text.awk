# Reads C text, BUCK files and tools/evscopes.toml for tools/evborders.sh and tools/evshape.sh. What it cannot read ends the run with exit 2.
function refuse(why) { print (tool == "" ? "borders" : tool) ": error: " why > "/dev/stderr"; refused = 1; exit 2 }
function finding(rule, where, detail) {
    if ((rule, where, detail) in told) return
    told[rule, where, detail] = 1; findings++
    print rule " " where ": " detail
}
function base(path) { sub(/^.*\//, "", path); return path }
function parent(path) { return sub(/\/[^\/]*$/, "", path) ? path : "" }
function under(path, root) { return path == root || index(path, root "/") == 1 }
function spaces(count) { while (length(blanks) < count) blanks = blanks blanks "        "; return substr(blanks, 1, count) }
function ascii(path) { if (path in not_ascii) refuse(path ": not ASCII text") }

# blank LINE: its comments made blank, and with LITERALS its strings and characters too; `commented` holds over lines
function blank(line, literals,    out, one, end) {
    if (!commented && line !~ /["'\/]/) return line
    out = ""
    while (line != "") {
        if (commented) {
            end = index(line, "*/")
            if (!end) return out spaces(length(line))
            out = out spaces(end + 1); line = substr(line, end + 2); commented = 0
            continue
        }
        if (!match(line, /["'\/]/)) return out line
        out = out substr(line, 1, RSTART - 1); line = substr(line, RSTART); one = substr(line, 1, 1)
        if (one == "/") {
            if (substr(line, 2, 1) == "/") return out spaces(length(line))
            if (substr(line, 2, 1) == "*") { commented = 1; out = out "  "; line = substr(line, 3) }
            else { out = out "/"; line = substr(line, 2) }
        } else if ((one == "\"" && match(line, /^"([^"\\]|\\.)*"/)) || (one == "'" && match(line, /^'([^'\\]|\\.)*'/))) {
            out = out (literals ? spaces(RLENGTH) : substr(line, 1, RLENGTH)); line = substr(line, RLENGTH + 1)
        } else { out = out one; line = substr(line, 2) }
    }
    return out
}

# load PATH: raw[1..lines], code[] without comments and plain[] without literals too
function load(path,    line, state) {
    if (path == loaded) return
    loaded = path; lines = 0; commented = 0
    while ((state = (getline line < path)) > 0) raw[++lines] = line
    if (state < 0) refuse(path ": cannot read")
    close(path)
    for (state = 1; state <= lines; state++) code[state] = blank(raw[state], 0)
    commented = 0
    for (state = 1; state <= lines; state++) plain[state] = blank(raw[state], 1)
}

function cut(line, number) { # the tokens of a line without comments
    while (match(line, /[^ \t\r\f\v]/)) {
        line = substr(line, RSTART)
        if (!match(line, /^"([^"\\]|\\.)*"/) && !match(line, /^[A-Za-z_][A-Za-z0-9_]*/) && !match(line, /^0[xX][0-9A-Fa-f]+[uUlL]*/) &&
            !match(line, /^[0-9]+[uUlL]*/) && !match(line, /^(->|<<|>>)/)) RLENGTH = 1
        token[++tokens] = substr(line, 1, RLENGTH); place[tokens] = number
        line = substr(line, RLENGTH + 1)
    }
}

# statements PATH: the statements of a C file without its directives, first[1..count] to last[], as places in token[]
function statements(path,    number, at, one, depth, start, open, body) {
    load(path); tokens = 0; count = 0; depth = 0; start = 1
    for (number = 1; number <= lines; number++) {
        if (code[number] !~ /^[ \t\r\f\v]*#/) cut(code[number], number)
        else if (code[number] ~ /\\[ \t\r\f\v]*$/) refuse(path ": a preprocessor line continues on the next line")
    }
    for (at = 1; at <= tokens; at++) {
        one = token[at]
        if (one == ";" && !depth) { if (at > start) { first[++count] = start; last[count] = at - 1 } start = at + 1; continue }
        if (index("({[", one)) { body = one == "{" && !depth && at > start && token[at - 1] == ")"; open[++depth] = one; ends[depth] = body }
        else if (index(")}]", one)) {
            if (!depth || index("({[", open[depth]) != index(")}]", one)) refuse(path ":" place[at] ": unbalanced '" one "'")
            if (ends[depth--] && !depth) { first[++count] = start; last[count] = at; start = at + 1 }
        }
    }
    if (depth || start <= tokens) refuse(path ": unterminated declaration at the end of the file")
}
function norm(from, to,    text) { text = ""; for (; from <= to; from++) text = text (text == "" ? "" : " ") token[from]; return text }

# parts FROM TO: cut at the commas outside of brackets, part_from[1..n] to part_to[]; the number of parts
function parts(from, to,    at, depth, number, start) {
    number = 0; depth = 0; start = from
    for (at = from; at <= to; at++) {
        if (index("({[", token[at])) depth++
        else if (index(")}]", token[at])) depth--
        if (token[at] == "," && !depth) { part_from[++number] = start; part_to[number] = at - 1; start = at + 1 }
    }
    if (start <= to) { part_from[++number] = start; part_to[number] = to }
    return number
}
# members FROM TO: `.member = value` items in member[NAME], or why they are none
function members(from, to,    number, at, start) {
    split("", member); split("", member_from); split("", member_to)
    number = parts(from, to)
    for (at = 1; at <= number; at++) {
        start = part_from[at]
        if (part_to[at] < start + 3 || token[start] != "." || token[start + 2] != "=" || (token[start + 1] in member)) return "expected one '.member = value' per member"
        member[token[start + 1]] = norm(start + 3, part_to[at])
        member_from[token[start + 1]] = start + 3; member_to[token[start + 1]] = part_to[at]
    }
    return ""
}
function opening(from, to) { while (from <= to && token[from] != "{") from++; return from }

# --- BUCK: a list of strings is kept with a newline behind each item; `listed` says whether a value was one
function buck_cut(path,    line, number, state, rest) {
    tokens = 0; number = 0
    while ((state = (getline line < path)) > 0) {
        number++
        while (match(line, /[^ \t\r]/)) {
            line = substr(line, RSTART)
            if (substr(line, 1, 1) == "#") break
            if (line ~ /^("""|''')/) refuse(path ":" number ": does not parse as Starlark")
            if (match(line, /^"([^"\\]|\\.)*"/) || match(line, /^'([^'\\]|\\.)*'/)) { kind[++tokens] = "s"; token[tokens] = substr(line, 2, RLENGTH - 2) }
            else if (match(line, /^[A-Za-z_][A-Za-z0-9_]*/)) { kind[++tokens] = "n"; token[tokens] = substr(line, 1, RLENGTH) }
            else if (line ~ /^["']/) refuse(path ":" number ": does not parse as Starlark")
            else { RLENGTH = 1; kind[++tokens] = "."; token[tokens] = substr(line, 1, 1) }
            place[tokens] = number; line = substr(line, RLENGTH + 1)
        }
    }
    if (state < 0) refuse(path ": cannot read")
    close(path); kind[tokens + 1] = "end"; token[tokens + 1] = ""
}
function is_sign(at, sign) { return kind[at] == "." && token[at] == sign }
function value_end(at, path,    depth) { # the last token of the value that starts at AT
    for (depth = 0; at <= tokens; at++) {
        if (kind[at] != ".") continue
        if (index("([{", token[at])) depth++
        else if (index(")]}", token[at])) { if (!depth) return at - 1; depth-- }
        else if (token[at] == "," && !depth) return at - 1
    }
    refuse(path ": does not parse as Starlark")
}
function list_of(from, to,    held, sum) { # the strings of a list, of a name bound before, or of a sum of those
    held = ""; listed = 0
    while (from <= to) {
        if (kind[from] == "n" && (token[from] in bound)) held = held bound[token[from++]]
        else if (is_sign(from, "[")) {
            from++
            while (from <= to && kind[from] == "s") { held = held token[from++] "\n"; if (is_sign(from, ",")) from++; else break }
            if (from > to || !is_sign(from, "]")) return ""
            from++
        } else return ""
        if (from > to) { listed = 1; return held }
        if (!is_sign(from, "+")) return ""
        from++
    }
    return ""
}
function buck(package,    path, at, name, from) {
    path = package "/BUCK"; ascii(path); buck_cut(path); split("", bound); at = 1
    while (at <= tokens) {
        from = at
        if (kind[at] != "n") refuse(path ":" place[at] ": only load(), rule calls and list assignments are understood")
        name = token[at++]
        if (is_sign(at, "=")) {
            if (name in bound) refuse(path ":" place[from] ": only one assignment of a new name per statement is understood")
            for (from = ++at; at <= tokens && !(at > from && place[at] > place[at - 1] && !open_at(from, at - 1)); at++) {}
            bound[name] = list_of(from, at - 1)
            if (!listed) refuse(path ":" place[from] ": '" name "' must be a literal list of strings, a list assigned earlier in the file, or a sum of those")
        } else if (is_sign(at, "(")) at = call(name, at + 1, package, path)
        else refuse(path ":" place[from] ": only load(), rule calls and list assignments are understood")
        if (at <= tokens && place[at] == place[at - 1]) refuse(path ":" place[at] ": does not parse as Starlark")
    }
}
function open_at(from, to,    depth) {
    for (depth = 0; from <= to; from++) if (kind[from] == ".") depth += (index("([{", token[from]) > 0) - (index(")]}", token[from]) > 0)
    return depth > 0 || is_sign(to, "+")
}
function call(rule, at, package, path,    from, key, to, line) {
    line = place[at - 1]; split("", key_from); split("", key_to)
    while (at <= tokens && !is_sign(at, ")")) {
        key = ""
        if (kind[at] == "n" && is_sign(at + 1, "=")) { key = token[at]; at += 2 }
        else if (rule != "load") refuse(path ":" line ": rule '" rule "' or its positional arguments not understood")
        if (key in key_from) refuse(path ":" place[at] ": does not parse as Starlark")
        to = value_end(at, path)
        if (to < at) refuse(path ":" line ": does not parse as Starlark")
        if (key != "") { key_from[key] = at; key_to[key] = to }
        at = to + 1
        if (is_sign(at, ",")) at++
    }
    if (at > tokens) refuse(path ":" line ": does not parse as Starlark")
    if (rule != "load") target(rule, package, path, line)
    return at + 1
}
function key_list(key, path, line,    held) {
    held = list_of(key_from[key], key_to[key])
    if (!listed) refuse(path ":" line ": '" key "' must be a literal list of strings, a list assigned earlier in the file, or a sum of those")
    return held
}
function key_text(key, path, line) {
    if (!(key in key_from) || key_from[key] != key_to[key] || kind[key_from[key]] != "s") refuse(path ":" line ": '" key "' must be a literal string")
    return token[key_from[key]]
}
function is_kit(rule,    files, held, one, number, at) { # a c_library whose files, at least one, all lie under tests/
    if (rule != "c_library") return 0
    files = ""
    if ("srcs" in key_from) { files = list_of(key_from["srcs"], key_to["srcs"]); if (!listed) return 0 }
    if ("headers" in key_from) { held = list_of(key_from["headers"], key_to["headers"]); if (!listed) return 0; files = files held }
    number = split(files, one, "\n") - 1
    for (at = 1; at <= number; at++) if (one[at] !~ /^tests\// || ("/" one[at] "/") ~ /\/\.\.\//) return 0
    return number > 0
}

# --- tools/evscopes.toml
function scope_refuse(why) { refuse(SCOPES ": " why) }
function scopes(    at, table, key, seen, name, held, legacy_of) {
    if (!(SCOPES in is_file)) scope_refuse("cannot read")
    ascii(SCOPES); toml_cut(); at = 1; table = ""
    while (at <= tokens) {
        if (is_sign(at, "[") && is_sign(at + 1, "[")) {
            if (token[at + 2] != "application" || !is_sign(at + 3, "]") || !is_sign(at + 4, "]")) scope_refuse("only [[application]] is a list of tables")
            applications++; table = "application"; at += 5; continue
        }
        if (is_sign(at, "[")) {
            table = token[at + 1]
            if (!is_sign(at + 2, "]") || table !~ /^(libraries|legacy|limits)$/ || (table in seen)) scope_refuse("the table [" table "] is not understood")
            seen[table] = 1; at += 3; continue
        }
        key = token[at]
        if (kind[at] != "n" || !is_sign(at + 1, "=") || table == "") scope_refuse("line " place[at] " is not understood")
        name = table == "application" ? table applications : table
        if ((name, key) in seen) scope_refuse(key " stands twice in [" table "]")
        seen[name, key] = 1; at += 2
        if (table == "application") at = application_key(key, at)
        else if (table == "limits") { while (at <= tokens && !is_sign(at, "]")) at++; at++ }
        else {
            held = ""
            if (table == "legacy" ? key != "roots" : !((key) in lists)) scope_refuse("[" table "]: unknown key " key)
            if (!is_sign(at++, "[")) scope_refuse(key " must be a list")
            while (kind[at] == "s") {
                if (table == "legacy" ? token[at] !~ /^(systems|apps|lib\/rt)\/[a-z][a-z0-9_]*$/ : token[at] !~ /^lib(\/([a-z0-9_]+|\*))*$/) scope_refuse(key ": no path of the form that it takes: " token[at])
                if (table == "legacy") { legacy_root[token[at]] = 1; legacy_named = legacy_named (legacy_named == "" ? "" : ", ") token[at] }
                held = held token[at++] "\n"
                if (is_sign(at, ",")) at++; else break
            }
            if (!is_sign(at++, "]")) scope_refuse(key " must be a list of strings")
            if (table == "libraries") lists[key] = held
        }
    }
    if (!applications || !("libraries" in seen)) scope_refuse("it needs [[application]] and [libraries]")
    for (key in lists) if (!(("libraries", key) in seen)) scope_refuse("[libraries]: missing key " key)
    if (("legacy" in seen) && !(("legacy", "roots") in seen)) scope_refuse("[legacy]: missing key roots")
    for (at = 1; at <= applications; at++) {
        if (!(("application" at, "name") in seen) || !(("application" at, "root") in seen) || !(("application" at, "systems") in seen) ||
            app_name[at] !~ /^[a-z][a-z0-9_]*$/ || app_root[at] != "apps/" app_name[at]) scope_refuse("an application needs a name, the root apps/<name> and systems")
        app_at[app_root[at]] = at
        if (app_root[at] in legacy_root) scope_refuse("a legacy root is also a declared application")
    }
    for (key in system_name) if (key in legacy_root) scope_refuse("a legacy root is also a declared system")
}
function application_key(key, at,    name, root) {
    if (key == "name" || key == "root") {
        if (kind[at] != "s") scope_refuse("an application's " key " must be a string")
        if (key == "name") app_name[applications] = token[at]; else app_root[applications] = token[at]
        return at + 1
    }
    if (key != "systems" || !is_sign(at++, "[")) scope_refuse("an application's '" key "' is not understood")
    while (at <= tokens && !is_sign(at, "]")) {
        if (kind[at] == "s") { root = token[at++]; name = base(root) }
        else if (is_sign(at, "{") && token[at + 1] == "name" && is_sign(at + 2, "=") && kind[at + 3] == "s" && is_sign(at + 4, ",") &&
            token[at + 5] == "root" && is_sign(at + 6, "=") && kind[at + 7] == "s" && is_sign(at + 8, "}")) { name = token[at + 3]; root = token[at + 7]; at += 9 }
        else scope_refuse("a system is \"systems/<dir>\" or { name = \"<name>\", root = \"systems/<dir>\" }")
        if (root !~ /^systems\/[a-z][a-z0-9_]*$/ || name !~ /^[a-z][a-z0-9_]*$/) scope_refuse("system '" name "' at '" root "': a root is systems/<word>, a name one word")
        if (((root) in system_name) && system_name[root] != name || (name in system_at) && system_at[name] != root) scope_refuse("system '" name "' at '" root "' clashes with an earlier root or name")
        system_name[root] = name; system_at[name] = root; app_systems[applications, root] = 1
        if (is_sign(at, ",")) at++; else break
    }
    if (!is_sign(at, "]")) scope_refuse("the systems of an application must be a list")
    return at + 1
}
function toml_cut(    line, number) {
    tokens = 0; number = 0
    while ((getline line < SCOPES) > 0) {
        number++
        while (match(line, /[^ \t]/)) {
            line = substr(line, RSTART)
            if (substr(line, 1, 1) == "#") break
            if (match(line, /^"[^"\\]*"/)) { kind[++tokens] = "s"; token[tokens] = substr(line, 2, RLENGTH - 2) }
            else if (match(line, /^[A-Za-z0-9_-]+/)) { kind[++tokens] = "n"; token[tokens] = substr(line, 1, RLENGTH) }
            else { RLENGTH = 1; kind[++tokens] = "."; token[tokens] = substr(line, 1, 1) }
            place[tokens] = number; line = substr(line, RLENGTH + 1)
        }
    }
    close(SCOPES); kind[tokens + 1] = "end"; token[tokens + 1] = ""
}
