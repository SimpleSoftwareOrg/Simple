# The declarations of the boundary for tools/evshape.sh: awk -v listing=FILE -v known=FILE -v start=TYPE -v header=FILE -v host=FILE -f text.awk -f shape.awk
# FILE of `listing` has lines `source PATH` (of the program's own sources), `shared PACKAGE` (its BUCK has a c_shared) and `file PATH` (a .c file of
# an application or a system), of `known` see its head.
# Output, KIND<TAB>TEXT: `type` and `values` a declaration of the boundary, `sized` a struct with its C name, `place` a header that declares a start,
# `way` the includes by which a file of an application reads the host's header. Exit 2: something is not understood.
BEGIN {
    tool = "shape"; OFS = "\t"
    split("void char bool int unsigned signed long short float double size_t ssize_t ptrdiff_t uintptr_t intptr_t int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t", held, " ")
    for (at in held) basic[held[at]] = 1
    split("const volatile restrict struct enum static _Alignas warn_unused_result __attribute__", held, " ")
    for (at in held) skipped[held[at]] = 1
    read_known()
    while ((state = (getline line < listing)) > 0) { split(line, part, " "); if (part[1] == "source") source_at[++source_count] = part[2]; else if (part[1] == "file") file_at[++file_count] = part[2]; else shared_at[++shared_count] = part[2] }
    if (state < 0) refuse(listing ": cannot read")
    split("", want); want[header] = 1; read_headers("start")
    split("", want); find_states(); read_headers("states")
    reach("start", start)
    for (at = 1; at <= state_count; at++) reach("states", state_type[at])
    for (name in handed) if (!(name in met)) refuse(name " is in the list of what is only handed back, and nothing of the boundary names it without a declaration")
    for (name in code_of) if (!(name in used)) refuse(name " has a line `code`, and the boundary has no such uint8_t")
    for (name in kind_named) {
        print "type", kind_named[name] " " name ": " shown(words_named[name])
        if (kind_named[name] ~ /^(struct|union)$/) print "sized", name, (kind_named[name] == "struct" && tag_named[name] != "" ? "struct " tag_named[name] : name)
    }
    for (one in taken) print "values", "values: " shown(values_of[one])
    print "place", header
    for (at = 1; at <= state_count; at++) { one = place_of["states", state_type[at]]; print "place", (one in instead ? instead[one] : one) }
    find_ways()
}
function read_known(    line, part, count, state) {
    while ((state = (getline line < known)) > 0) {
        if (line ~ /^#/ || line == "") continue
        count = split(line, part, "\t")
        if (count != 3 || part[3] == "" || part[1] !~ /^(code|handed|state|reader|instead)$/ || ((part[1], part[2]) in seen_known)) refuse(known ": this line is not understood: " line)
        seen_known[part[1], part[2]] = 1
        if (part[1] == "code") code_of[part[2]] = part[3]
        else if (part[1] == "handed") handed[part[2]] = 1
        else if (part[1] == "state") state_said[part[2]] = 1
        else if (part[1] == "reader") reader[part[2]] = 1
        else instead[part[2]] = part[3]
    }
    if (state < 0) refuse(known ": cannot read")
}
function shown(words) { gsub(/\001/, " ", words); return words }
function is_name(word) { return word ~ /^[A-Za-z_][A-Za-z0-9_]*$/ }

# --- reading: the text of a file without comments, its quoted includes, its words
function read_text(path,    number, line, on) { # body_text and included[1..includes]
    load(path); body_text = ""; includes = 0; on = 0
    for (number = 1; number <= lines; number++) {
        line = code[number]
        if (on || line ~ /^[ \t]*#/) {
            if (!on && match(line, /^[ \t]*#[ \t]*include[ \t]+"[^"]+"/)) { line = substr(line, 1, RLENGTH - 1); sub(/^[^"]*"/, "", line); included[++includes] = line; line = code[number] }
            on = line ~ /\\$/; line = ""
        }
        body_text = body_text line "\n"
    }
}
function read_headers(side,    path, waiting, count, at, found, order, one) { # all headers below want[], in the order of their names
    count = 0
    for (path in want) waiting[++count] = path
    while (count) {
        path = waiting[count--]
        if (path in found) continue
        read_text(path); found[path] = body_text
        for (at = 1; at <= includes; at++) waiting[++count] = included[at]
    }
    count = 0
    for (path in found) { for (at = count++; at > 0 && order[at] > path; at--) order[at + 1] = order[at]; order[at + 1] = path }
    for (at = 1; at <= count; at++) read_statements(side, order[at], found[order[at]])
}
function read_statements(side, path, text,    word, depth, row, first, equal) {
    depth = 0; row = ""; first = ""; equal = 0
    while (match(text, /[^ \t\r\n\f\v]/)) {
        text = substr(text, RSTART)
        if (!match(text, /^[A-Za-z0-9_]+/) && !match(text, /^"([^"\\]|\\.)*"/) && !match(text, /^'([^'\\]|\\.)*'/) && !match(text, /^(<<|>>)/)) RLENGTH = 1
        word = substr(text, 1, RLENGTH); text = substr(text, RLENGTH + 1)
        if (word ~ /[({[]/ && length(word) == 1) depth++
        else if (word ~ /[]})]/ && length(word) == 1) depth--
        if (word == ";" && !depth) { if (row != "") declaration(side, path, row); row = ""; first = ""; equal = 0; continue }
        gsub(/ /, "\001", word)
        if (row == "") first = word
        if (word == "=") equal = 1
        row = row (row == "" ? "" : " ") word
        if (word == "}" && !depth && (first == "static" || first == "extern") && !equal) { row = ""; first = ""; equal = 0 }
    }
}
function joined(word, from, to,    text) { text = ""; for (; from <= to; from++) text = text (text == "" ? "" : " ") word[from]; return text }
function declaration(side, path, row,    word, count, at, open, close_at, from, sort, tag, pointer, name, held) {
    count = split(row, word, " "); from = word[1] == "typedef" ? 2 : 1; open = 0; close_at = 0
    for (at = 1; at <= count; at++) { if (word[at] == "{" && !open) open = at; if (word[at] == "}") close_at = at }
    held = open ? joined(word, open + 1, close_at - 1) : ""
    if (word[from] == "enum" && open) enumeration(side, path, held, word[from + 1], word[count])
    if (from == 2) {
        sort = word[2]
        if (sort ~ /^(struct|union|enum)$/ && open) { declare(side, path, sort, word[count], word[3] == "{" ? "" : word[3], held); return }
        if (sort == "struct" && count == 4) { if (word[3] != word[4]) declare(side, path, "alias", word[4], word[3], joined(word, 2, count)); return }
        pointer = 0
        for (at = 2; at <= count - 2 && !pointer; at++) if (word[at] == "(" && word[at + 1] == "*") pointer = at
        name = pointer ? word[pointer + 2] : word[count]
        if (!is_name(name)) refuse(path ": this typedef has no name that can be read: " substr(row, 1, 120))
        held = ""
        for (at = 2; at <= count; at++) if (word[at] != name) held = held (held == "" ? "" : " ") word[at]
        declare(side, path, pointer ? "function" : "alias", name, "", held)
    } else if (word[1] ~ /^(struct|union)$/ && count > 3 && word[3] == "{" && word[count] == "}") declare(side, path, word[1], word[2], word[2], held)
}
function declare(side, path, sort, name, tag, words) {
    declare_as(side, path, sort, name, tag, words, name)
    if (sort != "alias" && tag != "" && tag != name) declare_as(side, path, sort, name, tag, words, tag)
}
function declare_as(side, path, sort, name, tag, words, by) {
    if (((side, by) in words_of) && words_of[side, by] != words) refuse(path ": " by " is declared in " place_of[side, by] ", too, and in other words")
    kind_of_type[side, by] = sort; name_of[side, by] = name; tag_of[side, by] = tag; words_of[side, by] = words; place_of[side, by] = path
}
function enumeration(side, path, words, tag, last_word,    word, count, at, depth, fresh, one) {
    count = split(words, word, " "); depth = 0; fresh = 1; one = ++enums; values_of[one] = words
    for (at = 1; at <= enums - 1; at++) if (values_of[at] == words) { one = at; enums--; break }
    in_header[side, path] = in_header[side, path] " " one
    for (at = 1; at <= count; at++) {
        if (fresh && !depth && is_name(word[at])) enum_of[side, word[at]] = one
        fresh = word[at] == "," && !depth; depth += (word[at] == "(") - (word[at] == ")")
    }
    if (is_name(tag)) enum_named[side, tag] = one
    if (is_name(last_word)) enum_named[side, last_word] = one
}

# --- what can be reached from a start: the types by name in *_named[], the enums in taken[]
function reach(side, first,    waiting, by, count, name, one, inner, inners, at, found) {
    count = 1; waiting[1] = first; by[1] = "the start"
    while (count) {
        name = waiting[count]; one = by[count--]
        if ((name in basic) || (name in found)) continue
        if (!((side, name) in words_of)) {
            if (!(name in handed)) refuse(one " names " name ", and no header of the boundary declares it")
            met[name] = 1; continue
        }
        one = name_of[side, name]
        if (one in found) continue
        found[one] = 1
        keep_type(side, name, one)
        inners = kind_of_type[side, name] == "enum" ? 0 : names_in(words_of[side, name], inner)
        for (at = 1; at <= inners; at++) { waiting[++count] = inner[at]; by[count] = one }
        if (kind_of_type[side, name] == "alias" && tag_of[side, name] != "") { waiting[++count] = tag_of[side, name]; by[count] = one }
    }
}
function keep_type(side, by, name,    word, count, at, held) {
    if ((name in words_named) && words_named[name] != words_of[side, by]) refuse(place_of[side, by] ": " name " is declared in " place_named[name] ", too, and in other words")
    kind_named[name] = kind_of_type[side, by]; words_named[name] = words_of[side, by]; tag_named[name] = tag_of[side, by]; place_named[name] = place_of[side, by]
    count = split(in_header[side, place_of[side, by]], held, " ")
    for (at = 1; at <= count; at++) take(side, held[at])
    bytes_in(side, name, words_of[side, by])
    count = split(words_of[side, by], word, " ")
    for (at = 1; at <= count; at++) if ((side, word[at]) in enum_of) take(side, enum_of[side, word[at]])
}
function take(side, one,    word, count, at) { # an enum, and those of the constants in its values
    if ((side, one) in took) return
    took[side, one] = 1; taken[one] = 1; count = split(values_of[one], word, " ")
    for (at = 1; at <= count; at++) if ((side, word[at]) in enum_of) take(side, enum_of[side, word[at]])
}
function names_in(words, inner,    word, count, at, depth, typed, found) { # in a struct the last word before , ; [ or : is the field; among parameters the last word
    count = split(words " ;", word, " "); found = 0; depth = 0; typed = 0
    for (at = 1; at <= count; at++) {
        if (word[at] == "[") depth++
        else if (word[at] == "]") depth--
        if (depth || !is_name(word[at]) || (word[at] in skipped)) { if (word[at] ~ /^[;,({}]$/) typed = 0; continue }
        if (typed || (at > 2 && word[at - 2] == "(" && word[at - 1] == "*")) continue
        inner[++found] = word[at]; typed = 1
    }
    return found
}
function bytes_in(side, name, words,    word, count, at, to, near, next_one, field, one) { # every single uint8_t has to say which enum it holds
    count = split(words " ;", word, " ")
    for (at = 1; at <= count; at++) {
        if (word[at] != "uint8_t") continue
        near = ""; next_one = ""
        for (to = at + 1; to <= at + 4 && to <= count; to++) if (word[to] !~ /^[(*]$/) { if (near == "") near = word[to]; else if (next_one == "") next_one = word[to] }
        field = is_name(near) ? near : ""
        if (word[at + 1] == "*" || next_one == "[" || field ~ /^reserved/) continue
        one = name (field == "" ? "" : "." field)
        if (!(one in code_of)) refuse(one " is a uint8_t: say with a line `code` in " known " which enum it holds, or - for a number")
        used[one] = 1; near = code_of[one]
        if (near == "-") continue
        if ((side, near) in enum_named) take(side, enum_named[side, near])
        else if ((side, near) in enum_of) take(side, enum_of[side, near])
        else refuse(one " holds " near ", and no header of the boundary has this enum")
    }
}

# --- the states that the program finds by the name of a selector
function find_states(    at, path, text, rest, size, to, seen, order) {
    for (at = 1; at <= source_count; at++) {
        path = source_at[at]; read_text(path); text = " " body_text
        if (text ~ /[^A-Za-z0-9_]evhost_state\(/ && !(path in reader)) refuse(path ": evhost_state reads a state by name; use root_state_named, or say with a line `reader` in " known " who reads it")
        while (match(text, /[^A-Za-z0-9_]root_state_named\(/)) {
            text = substr(text, RSTART + RLENGTH); size = last_argument(text)
            if (size == "") continue
            if (size !~ /^sizeof\([A-Za-z0-9_]+\)$/) {
                if (!(size in state_said)) refuse(path ": root_state_named with " size ": write sizeof the type, or say with a line `state` in " known " who reads this state")
                continue
            }
            size = substr(size, 8, length(size) - 8)
            if (size in seen) continue
            seen[size] = 1; state_type[++state_count] = size
            for (to = 1; to <= includes; to++) want[included[to]] = 1
        }
    }
}
function last_argument(text,    at, sign, depth, from) { # up to the bracket that closes the call
    depth = 0; from = 1
    for (at = 1; at <= length(text); at++) {
        sign = substr(text, at, 1)
        if (sign == "(") depth++
        else if (sign == ")" && !depth--) { text = substr(text, from, at - from); gsub(/[ \t\r\n]+/, " ", text); sub(/^ /, "", text); sub(/ $/, "", text); return text }
        else if (sign == "," && !depth) from = at + 1
    }
    return ""
}

# --- no source of an application that is built as a file may read the host's header
function target(rule, package, path, line,    held, key, at) {
    targets++; t_rule[targets] = rule; t_package[targets] = package; target_at[package, key_text("name", path, line)] = targets; held = ""
    split("deps exported_deps tests perf", key, " ")
    for (at = 1; at <= 4; at++) if (key[at] in key_from) held = held key_list(key[at], path, line)
    if ("module" in key_from) held = held key_text("module", path, line) "\n"
    t_deps[targets] = held; t_srcs[targets] = ("srcs" in key_from) ? sources_of(package, path, line) : ""
}
function sources_of(package, path, line,    from, to, one, count, at, file, held) { # a list, or glob([...]) with `*` for a part of a name
    from = key_from["srcs"]; to = key_to["srcs"]
    if (token[from] != "glob" || !is_sign(from + 1, "(") || !is_sign(to, ")")) return key_list("srcs", path, line)
    count = list_of(from + 2, is_sign(to - 1, ",") ? to - 2 : to - 1)
    if (!listed) refuse(path ":" line ": this glob() is not understood")
    count = split(count, one, "\n") - 1; held = ""
    for (at = 1; at <= count; at++) {
        if (one[at] !~ /^[A-Za-z0-9_\/.*]+$/ || one[at] ~ /[*][*]/) refuse(path ":" line ": this glob() is not understood")
        gsub(/[.]/, "[.]", one[at]); gsub(/[*]/, "[^/]*", one[at])
        for (file = 1; file <= file_count; file++) if (index(file_at[file], package "/") == 1 && substr(file_at[file], length(package) + 2) ~ ("^" one[at] "$")) held = held substr(file_at[file], length(package) + 2) "\n"
    }
    return held
}
function of_application(package) { return package ~ /^(apps|systems)\// }
function need(package) { if (!(package in parsed)) { parsed[package] = 1; if (is_there(package "/BUCK")) buck(package) } }
function is_there(path,    line, state) { if (!(path in there)) { state = (getline line < path); there[path] = state >= 0; close(path) } return there[path] }
function find_ways(    at, number, count, waiting, done, one, to, label, package, name) {
    for (at = 1; at <= shared_count; at++) { need(shared_at[at]) }
    count = 0
    for (number = 1; number <= targets; number++) if (t_rule[number] == "c_shared") { waiting[++count] = number; done[number] = 1 }
    while (count) {
        number = waiting[count--]; to = split(t_srcs[number], one, "\n") - 1
        for (at = 1; at <= to; at++) find_way(t_package[number] "/" one[at])
        to = split(t_deps[number], one, "\n") - 1
        for (at = 1; at <= to; at++) {
            label = one[at]; package = t_package[number]
            if (label ~ /^(gate|root)\/\//) continue
            if (label !~ /^:/) { package = label; sub(/^(simple)?\/\//, "", package); sub(/:.*$/, "", package) }
            name = label ~ /:/ ? substr(label, index(label, ":") + 1) : base(package)
            if (!of_application(package)) continue
            need(package)
            if (((package, name) in target_at) && !(target_at[package, name] in done)) { waiting[++count] = target_at[package, name]; done[waiting[count]] = 1 }
        }
    }
}
function find_way(path,    waiting, way, count, here, at, seen, by) {
    count = 1; waiting[1] = path; way[1] = path
    while (count) {
        here = waiting[count]; by = way[count--]
        if (!(here in include_list)) { read_text(here); include_list[here] = ""; for (at = 1; at <= includes; at++) include_list[here] = include_list[here] included[at] "\n" }
        read_list(include_list[here])
        for (at = 1; at <= includes; at++) {
            if (included[at] == host) { print "way", by " " host; return }
            if ((included[at] in seen) || !is_there(included[at])) continue
            seen[included[at]] = 1; waiting[++count] = included[at]; way[count] = by " " included[at]
        }
    }
}
function read_list(text) { includes = split(text, included, "\n") - 1 }
