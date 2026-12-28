# The public function signatures of one C header: declarations, static inline definitions (without the body),
# function-pointer typedefs and the function-pointer members of its structs. Exit 1: the header cannot be followed.
{
    line = $0
    if (in_define) { in_define = (line ~ /\\$/); next }
    out = ""
    while (line != "") {
        if (in_comment) {
            at = index(line, "*/")
            if (!at) { line = ""; break }
            line = substr(line, at + 2); in_comment = 0; out = out " "
            continue
        }
        if (!match(line, /\/\*|\/\/|"([^"\\]|\\.)*"|'([^'\\]|\\.)*'/)) { out = out line; break }
        token = substr(line, RSTART, RLENGTH)
        out = out substr(line, 1, RSTART - 1)
        line = substr(line, RSTART + RLENGTH)
        if (token == "/*") in_comment = 1
        else if (token == "//") line = ""
        else out = out "\"\""
    }
    if (out ~ /^[ \t]*#/) { in_define = (out ~ /\\$/); next }
    text = text " " out
}

function tidy(s) {
    gsub(/[ \t\r\f]+/, " ", s); sub(/^ /, "", s); sub(/ $/, "", s)
    gsub(/\( /, "(", s); gsub(/ \)/, ")", s)
    return s
}

function top(s) {
    s = tidy(s)
    if (s ~ /^_Static_assert/ || s !~ /\(/) return
    if (s ~ /^typedef (struct|union|enum)[^(]*$/) return
    print s ";"
}

# The members of an aggregate that are function pointers.
function members(body, name,    count, parts, i, one) {
    count = split(body, parts, ";")
    for (i = 1; i <= count; i++) {
        one = parts[i]
        sub(/^.*[{}]/, "", one)
        one = tidy(one)
        if (one ~ /\( ?\*/) print name "." one ";"
    }
}

END {
    if (in_comment) exit 1
    gsub(/extern "" *\{/, " ", text)
    linkage = 0
    rest = text
    statement = ""
    depth = 0
    while (match(rest, /[{};]/)) {
        piece = substr(rest, 1, RSTART - 1)
        mark = substr(rest, RSTART, 1)
        rest = substr(rest, RSTART + 1)
        if (depth == 0) {
            statement = statement piece
            if (mark == ";") { top(statement); statement = "" }
            else if (mark == "{") { depth = 1; head = tidy(statement); body = "" }
            else linkage++
        } else {
            body = body piece
            if (mark == "{") depth++
            else if (mark == "}") depth--
            if (depth > 0) { body = body mark; continue }
            if (head ~ /\)$/ && head !~ /=/ && head !~ /^typedef/) { print head ";"; statement = "" }
            else {
                name = head
                if (match(rest, /^[^;]*;/)) {
                    tail = tidy(substr(rest, 1, RLENGTH - 1))
                    if (head ~ /^typedef/ && tail != "") name = tail
                    rest = substr(rest, RLENGTH + 1)
                }
                sub(/^(typedef )?(struct|union) /, "", name)
                if (head ~ /^(typedef )?(struct|union)/) members(body, name)
                statement = ""
            }
        }
    }
    if (depth != 0 || linkage > 1 || tidy(statement rest) != "") exit 1
}
