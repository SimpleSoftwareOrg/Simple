# The glue files of a module, src/<module>_glue.c and its numbered family src/<module>_glue_<n>.c: only the items below, and what they say of kinds,
# sizes and entries agrees (docs/events.md of the gate, "raw contract"). <m> is the module, the other words in <> are names that the item chooses.
function item(kind_of_item, text) { items_known++; item_kind[items_known] = kind_of_item; item_text[items_known] = text }
function know_items(    thunk, fold, emit) {
    thunk = "( const ev_view * view , const ev_head * head , const unsigned char * payload , ev_out * out ) { <type> event ; memcpy ( & event , payload , sizeof event ) ;"
    fold = "( void * state , const ev_head * head , const unsigned char * payload ) { <type> event ; memcpy ( & event , payload , sizeof event ) ;"
    item("handler-thunk", "static void <m>_thunk_<event> " thunk " <m>_on_<event> ( view , head , & event , out ) ; }")
    item("fold-thunk", "static void <m>_<sel>_thunk_<event> " fold " <m>_<sel>_on_<event> ( state , head , & event ) ; }")
    item("fold-thunk", "static void <m>_<sel>_thunk_<event> " fold " uint32_t fixed = sizeof event ; ev_bytes tail = { . bytes = payload + fixed , . len = head -> len - fixed } ; <m>_<sel>_on_<event> ( state , head , & event , tail ) ; }")
    item("emits", "static const ev_emit <m>_<event>_emits [ ] = { <rows> }")
    item("handlers", "static const ev_handler <m>_handlers [ ] = { <rows> }")
    item("folds", "static const ev_fold <m>_<sel>_folds [ ] = { <rows> }")
    item("selectors", "static const ev_selector <m>_selectors [ ] = { <rows> }")
    item("reads", "static const ev_read <m>_reads [ ] = { <rows> }")
    item("slots", "static const ev_entry * const <m>_slots [ ] = { <rows> }")
    item("slot-enum", "enum { <rows> }")
    item("descriptor", "const ev_module <m><n>_module = { <rows> }")
    item("accessor", "const <type> * <m>_read_<sel> ( const ev_view * view ) { return ev_view_state ( view , <k> , sizeof ( <type> ) ) ; }")
    item("accessor", "const <type> * <m>_read_<sel> ( const ev_view * view ) { enum { row = <k> } ; return ev_view_state ( view , row , sizeof ( <type> ) ) ; }")
    emit = "<m>_emit_<entry> ( ev_out * out , const <type> * event ) { unsigned char * payload = ev_reserve ( out , <kind> , sizeof * event ) ; if ( payload == NULL )"
    gsub(/==/, "= =", emit)
    item("emit", "bool " emit " return false ; memcpy ( payload , event , sizeof * event ) ; ev_commit ( out ) ; return true ; }")
    item("emit", "void " emit " return ; memcpy ( payload , event , sizeof * event ) ; ev_commit ( out ) ; }")
    item("emit", "unsigned char * <m>_emit_<entry> ( ev_out * out , const <type> * event , uint32_t tail_bytes ) { unsigned char * payload = ev_reserve ( out , <kind> , <bytes> + tail_bytes ) ; if ( payload = = NULL ) return NULL ; memcpy ( payload , event , sizeof * event ) ; return payload + sizeof * event ; }")
    item("emit-slot", "unsigned char * <m>_emit_slot ( ev_out * out , const ev_view * view , uint16_t slot , uint32_t bytes ) { return ev_reserve ( out , ev_view_kind ( view , slot ) , bytes ) ; }")
    row_keys("emits", " kind most entry ", " kind most entry bytes ")
    row_keys("handlers", " kind least entry handle ", " kind least entry handle emits emit_count ")
    row_keys("folds", " kind least entry fold ", " kind least entry fold ")
    row_keys("reads", " selector bytes ", " selector bytes ")
}
function row_keys(kind_of_item, needs, allows) { row_needs[kind_of_item] = needs; row_allows[kind_of_item] = allows }

# matches ITEM FROM TO: whether the tokens are this item; its names are in bind[]
function matches(number, from, to, module, member_number,    want, wants, at, name, held, pattern, splits) {
    wants = split(item_text[number], want, " "); split("", bind); split("", later); splits = 0
    if (want[wants - 1] == "<rows>" ? to - from + 1 < wants : to - from + 1 != wants) return 0
    for (at = 1; at <= wants; at++) {
        if (want[at] == "<rows>") { bind["rows"] = from + at - 1; return token[to] == "}" && names_match(splits, module) }
        held = token[from + at - 1]
        if (index(want[at], "<") == 0) { if (held != want[at]) return 0; continue }
        if (held !~ /^[A-Za-z0-9_]+$/) return 0
        if (want[at] ~ /^<[a-z]+>$/) {
            name = substr(want[at], 2, length(want[at]) - 2)
            if (name in bind) { if (bind[name] != held) return 0 } else bind[name] = held
            continue
        }
        pattern = want[at]; sub(/<n>/, member_number == "" ? "" : "_" member_number, pattern)
        if (index(held, module) != 1) return 0
        later[++splits] = substr(pattern, 4) " " substr(held, length(module) + 1)
    }
    return names_match(splits, module)
}
function names_match(splits, module,    at, part, one, name, rest, cut_at, event) { # `_thunk_<event>` against `_thunk_added`, the same <event> and <sel> in all
    for (at = 1; at <= splits; at++) {
        split(later[at], part, " ")
        if (part[1] !~ /</) { if (part[1] != part[2]) return 0; continue }
        if (part[1] ~ /^_<sel>_thunk_<event>$/) {
            split(later[at + 1], one, " "); rest = part[2]; cut_at = 2
            while ((event = index(substr(rest, cut_at + 1), "_thunk_")) > 0) {
                cut_at += event
                if (length(rest) >= cut_at + 7 && one[2] == substr(rest, 1, cut_at - 1) "_on_" substr(rest, cut_at + 7)) return substr(rest, 1, 1) == "_"
            }
            return 0
        }
        name = part[1]; sub(/^[^<]*</, "", name); sub(/>.*$/, "", name)
        one[1] = substr(part[1], 1, index(part[1], "<") - 1); one[2] = substr(part[1], index(part[1], ">") + 1)
        if (length(part[2]) <= length(one[1]) + length(one[2]) || index(part[2], one[1]) != 1 || substr(part[2], length(part[2]) - length(one[2]) + 1) != one[2]) return 0
        rest = substr(part[2], length(one[1]) + 1, length(part[2]) - length(one[1]) - length(one[2]))
        if (name in bind) { if (bind[name] != rest) return 0 } else bind[name] = rest
    }
    return 1
}
function shape(path, number, why) { finding("glue-shape", path ":" number, why) }

# read_glue PATH MODULE NUMBER: the items of a file are checked for their form; what other checks ask for is kept
function read_glue(path, module, member_number,    number, at, to, one, seen, rest) {
    glue_files++; ascii(path); load(path)
    split("", thunk_type); split("", rows); split("", row); slot_row = 0; empty_row = 0
    for (number = 1; number <= lines; number++) {
        rest = code[number]; gsub(/"([^"\\]|\\.)*"/, "", rest)
        if (((path, number) in bad_sign) || raw[number] ~ /%:|\?\?|\\[ \t]*$/ || index(rest, "'")) shape(path, number, "a control character, '%:', '??', a '\\' at the end of the line or a character literal")
        if (code[number] ~ /^[ \t]*#/ && code[number] !~ /^[ \t]*#[ \t]*include[ \t]+(<[A-Za-z0-9_.\/]+>|"[A-Za-z0-9_.\/]+")[ \t]*$/) shape(path, number, "a preprocessor line other than #include")
    }
    statements(path)
    for (at = 1; at <= count; at++) {
        one = 0
        for (to = 1; to <= items_known && !one; to++) {
            if (member_number != "" && item_kind[to] ~ /^(slot-enum|accessor|emit|emit-slot)$/) continue
            if (matches(to, first[at], last[at], module, member_number)) one = to
        }
        if (!one) { shape(path, place[first[at]], "not a glue item: '" substr(norm(first[at], last[at]), 1, 80) "'"); continue }
        one = item_kind[one]
        if (one !~ /^(handler-thunk|fold-thunk|emits|folds|accessor|emit)$/ && seen[one]++) shape(path, place[first[at]], "a second " one " item")
        keep_item(one, path, module, member_number, first[at], last[at])
    }
}
function keep_item(one, path, module, member_number, from, to,    line) {
    line = place[from]
    if (one ~ /-thunk$/) thunk_type[token[from + 2]] = bind["type"]
    else if (one in row_needs) table_rows(one, path, bind["rows"], to - 1, line)
    else if (one == "slots") slot_list(path, bind["rows"], to - 1)
    else if (one == "descriptor") descriptor(path, module, bind["rows"], to - 1, line)
    else if (one == "slot-enum" && member_number == "") slot_names(path, toupper(module), bind["rows"], to - 1)
    else if (one == "accessor") { read_type[++accessors] = bind["type"]; read_row[accessors] = bind["k"]; read_line[accessors] = line }
    else if (one == "emit") { emit_kind[++emits] = bind["kind"]; emit_line[emits] = line }
    else if (one == "emit-slot") open_slot = line
}
function table_rows(one, path, from, to, line,    number, at, starts, stops, why, key) {
    number = parts(from, to)
    for (at = 1; at <= number; at++) { starts[at] = part_from[at]; stops[at] = part_to[at] }
    for (at = 1; at <= number; at++) {
        if (token[starts[at]] != "{" || token[stops[at]] != "}") { shape(path, line, "a row must be a braced initializer"); return }
        why = members(starts[at] + 1, stops[at] - 1)
        if (why != "") { shape(path, line, why); return }
        split(row_needs[one], why_key, " ")
        for (key in why_key) if (!(why_key[key] in member)) why = "needs" row_needs[one]
        for (key in member) if (!index(row_allows[one], " " key " ")) why = "allows only" row_allows[one]
        if (why != "") shape(path, place[starts[at]], "a " one " row " why)
        rows[one]++
        for (key in member) row[one, rows[one], key] = member[key]
    }
}
function slot_list(path, from, to,    number, at) {
    number = parts(from, to)
    for (at = 1; at <= number; at++) if (norm(part_from[at], part_to[at]) !~ /^(& [A-Za-z0-9_]+|NULL)$/) shape(path, place[part_from[at]], "a slot is '&<entry>' or NULL")
}
function slot_names(path, upper, from, to,    number, at, text) {
    number = parts(from, to)
    for (at = 1; at <= number; at++) {
        text = norm(part_from[at], part_to[at])
        if (index(text, upper "_") != 1 || substr(text, length(upper) + 2) !~ /^(SLOT_[A-Za-z0-9_]+ = EV_SCOPE_SLOT [*] EV_SCOPE_KINDS [+] [0-9]+|[A-Za-z0-9_]+ = [0-9]+)$/) shape(path, place[part_from[at]], "enum member '" text "' is neither a slot of " upper " nor a constant")
    }
}
function descriptor(path, module, from, to, line,    why, key) {
    why = members(from, to)
    if (why != "") refuse(path ":" line ": " why)
    for (key in member) if (key !~ /^(name|handlers|handler_count|reads|read_count|selectors|selector_count|slots|slot_count|state_bytes|scratch_bytes)$/) why = 1
    if (("state_bytes" in member) && member["state_bytes"] != "0" && member["state_bytes"] != "sizeof ( " module "_state )") why = 1
    if (why) shape(path, line, "descriptor members or '.state_bytes = sizeof(" module "_state)'")
}

function check_glue(package, generic,    module, first_path, member_count, at, path) {
    if (!items_known) know_items()
    module = base(package); first_path = package "/src/" module "_glue.c"; member_count = family(package, module)
    if (!(first_path in is_file)) {
        finding("glue-shape", package, "module has no src/" module "_glue.c" (((package) in why_not) ? ", and is no pure shared helper: " why_not[package] : ""))
        return
    }
    accessors = 0; emits = 0; open_slot = 0
    if (generic) slot_constants(package)
    for (at = 1; at <= member_count + 1; at++) {
        path = at == 1 ? first_path : family_file[at - 1]
        read_glue(path, module, at == 1 ? "" : family_member[at - 1])
        check_emits(path, module, at == 1); check_reads(path, at == 1); check_thunks(path)
        if (generic) check_kinds(path, at == 1)
    }
}
function family(package, module,    folder, number, path, name, rest, seen, most, held) { # the numbered files in order: family_file[1..n], family_member[]
    folder = package "/src/"; held = 0; most = 0
    if (!glue_listed) { glue_listed = 1; for (number = 1; number <= files; number++) if (file_at[number] ~ /\/src\/[A-Za-z0-9_]*_glue(_[A-Za-z0-9_]+)?\.c$/) glue_in[parent(file_at[number])] = glue_in[parent(file_at[number])] file_at[number] "\n" }
    number = split(glue_in[package "/src"], path, "\n") - 1
    for (; number > 0; number--) {
        name = substr(path[number], length(folder) + 1)
        if (name ~ /_glue\.c$/) { if (name != module "_glue.c") finding("glue-shape", folder name, "the glue file of this module is src/" module "_glue.c"); if (name !~ /[A-Za-z0-9_]_glue_[A-Za-z0-9_]+\.c$/) continue }
        if (name !~ /^[A-Za-z0-9_]+_glue_[A-Za-z0-9_]+\.c$/) continue
        rest = index(name, module "_glue_") == 1 ? substr(name, length(module) + 7) : ""; sub(/\.c$/, "", rest)
        if (rest ~ /^[1-9][0-9]*$/ && rest + 0 >= 2 && rest + 0 <= 16) { seen[rest + 0] = 1; held++; if (rest + 0 > most) most = rest + 0 }
        else finding("glue-shape", folder name, "a family member is src/" module "_glue_<n>.c with n written in decimal from 2 to 16")
    }
    if (held && most != held + 1) finding("glue-shape", package "/src", "the members of the glue family are numbered 2 upward without a gap")
    name = 0
    for (number = 2; number <= most; number++) if (number in seen) { family_file[++name] = folder module "_glue_" number ".c"; family_member[name] = number }
    return held
}
function check_emits(path, module, is_first,    at, to, seen, open_row) {
    open_row = 0
    for (at = 1; at <= rows["emits"]; at++) { seen[row["emits", at, "kind"]] = 1; if (row["emits", at, "entry"] == "NULL") open_row = 1 }
    for (at = 1; at <= emits; at++) if (!(emit_kind[at] in seen)) finding("glue-emit-undeclared", path ":" (is_first ? emit_line[at] : 1), "'" emit_kind[at] "' is in no ev_emit row of this file")
    if (open_slot && !open_row) finding("glue-emit-undeclared", path ":" (is_first ? open_slot : 1), module "_emit_slot reserves an open slot, and no ev_emit row of this file has '.entry = NULL'")
}
function check_reads(path, is_first,    at, wanted) {
    for (at = 1; at <= accessors; at++) {
        wanted = "sizeof ( " read_type[at] " )"
        if (read_row[at] !~ /^(0|[1-9][0-9]*)$/ || read_row[at] + 1 > rows["reads"] || row["reads", read_row[at] + 1, "bytes"] != wanted || read_type[at] == "row")
            finding("glue-read-mismatch", path ":" (is_first ? read_line[at] : 1), "read row " read_row[at] " does not say sizeof(" read_type[at] ")")
    }
}
function check_thunks(path,    at, round, one, key, entry, name, type, least) {
    for (round = 1; round <= 2; round++) {
        one = round == 1 ? "handlers" : "folds"; key = round == 1 ? "handle" : "fold"
        for (at = 1; at <= rows[one]; at++) {
            entry = row[one, at, "entry"]; name = row[one, at, key]; least = row[one, at, "least"]
            if (!entries_read) read_entries()
            if (entry !~ /^& [A-Za-z0-9_]+$/ || !(substr(entry, 3) in entry_type)) refuse(path ": '.entry = " entry "' names no entry of a catalog source")
            type = entry_type[substr(entry, 3)]
            if (!(name in thunk_type)) shape(path, 1, "'." key " = " name "' names no thunk of this file")
            else if (thunk_type[name] != type || (least != "sizeof ( " type " )" && least != "sizeof " type)) finding("thunk-entry-mismatch", path, name " uses " thunk_type[name] " and .least = " least "; the entry's struct is " type)
        }
    }
}
function slot_constants(package,    at, number, text) {
    split("", is_slot)
    for (at = 1; at <= sources[package]; at++) {
        ascii(source[package, at]); load(source[package, at]); text = " "
        for (number = 1; number <= lines; number++) text = text raw[number] " "
        while (match(text, /[A-Za-z0-9_]+[ \t]*=[ \t]*EV_SCOPE_SLOT[ \t]*[*][ \t]*EV_SCOPE_KINDS[ \t]*[+][ \t]*[0-9]/)) {
            number = RSTART + RLENGTH; text = substr(text, RSTART); match(text, /^[A-Za-z0-9_]+/); is_slot[substr(text, 1, RLENGTH)] = 1; text = substr(text, RLENGTH + 1)
        }
    }
}
function check_kinds(path, is_first,    at, round, one) {
    split("emits handlers folds", one, " ")
    for (round = 1; round <= 3; round++) for (at = 1; at <= rows[one[round]]; at++) absolute(path, row[one[round], at, "kind"], one[round])
    if (is_first) for (at = 1; at <= emits; at++) absolute(path, emit_kind[at], "ev_reserve")
}
function absolute(path, name, where) {
    if (!(name in is_slot) && name != "EV_KIND_STARTED" && name != "EV_KIND_STEP_REFUSED") finding("generic-absolute-kind", path, "kind '" name "' in " where " is neither a slot nor a runtime kind")
}

# entry_type[SYMBOL]: the struct of an entry, from the first offsetof() of its field list, whose rows the gate holds against that struct
function read_entries(    at, path, to, from, name) {
    entries_read = 1
    for (at = 1; at <= files; at++) {
        path = file_at[at]
        if (!(path in defines_entry) || path ~ /(^|\/)tests\//) continue
        ascii(path); statements(path); split("", struct_at)
        for (to = 1; to <= count; to++) {
            from = defined(to, "ev_field")
            if (from) struct_at[token[from + 1]] = first_struct(from, last[to])
        }
        for (to = 1; to <= count; to++) {
            from = defined(to, "ev_entry")
            if (!from) continue
            name = fields_of(path, opening(from, last[to]) + 1, last[to] - 1)
            entry_type[token[from + 1]] = (name in struct_at) ? struct_at[name] : ""
        }
    }
}
function defined(number, type,    from) { # the place of TYPE when the statement defines an object of it with a braced value
    for (from = first[number]; from <= last[number] && token[from] ~ /^(static|const)$/; from++) {}
    return token[from] == type && token[from + 1] ~ /^[A-Za-z_]/ && token[last[number]] == "}" ? from : 0
}
function first_struct(from, to) {
    for (; from < to - 1; from++) if (token[from] ~ /^(__builtin_)?offsetof$/ && token[from + 1] == "(") return token[from + 2] == "struct" ? "struct " token[from + 3] : token[from + 2]
    return ""
}
function fields_of(path, from, to,    why) { # the member `fields` of an entry, the fifth of one without member names
    if (token[from] != ".") return parts(from, to) >= 5 ? norm(part_from[5], part_to[5]) : ""
    why = members(from, to)
    if (why != "") refuse(path ":" place[from] ": " why)
    return ("fields" in member) ? member["fields"] : ""
}
