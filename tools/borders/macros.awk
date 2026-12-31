# glue-word-macro: no macro of ours has the name of a word of the glue items, of a glue file or of the contract header, so a glue file and the
# calls in it say to the compiler what they say here. A directive is read as the compiler reads it: joined lines, `%:` for `#`, comments inside.
function check_macros(    at, path) {
    if (!items_known) know_items()
    for (at = 1; at <= items_known; at++) { path = item_text[at]; gsub(/<[a-z]+>/, "", path); add_words(path, 0) }
    for (at = 1; at <= files; at++) {
        path = file_at[at]
        if (base(path) !~ /^[A-Za-z0-9_]*_glue(_[A-Za-z0-9_]+)?\.c$/ && path != "lib/rt/evcontract/evcontract.h") continue
        load(path)
        for (loaded_line = 1; loaded_line <= lines; loaded_line++) add_words(raw[loaded_line], path ~ /\.h$/)
    }
    for (at = 1; at <= hashes; at++) read_directives(hash_at[at])
}
function add_words(text, small) { # SMALL: only words that begin with a small letter, as the contract's functions and members do
    while (match(text, /[A-Za-z0-9_]+/)) {
        if (substr(text, RSTART, 1) ~ (small ? "[a-z]" : "[A-Za-z_]")) glue_word[substr(text, RSTART, RLENGTH)] = 1
        text = substr(text, RSTART + RLENGTH)
    }
}
function hides(path, shown) { gsub(/[^ -~]/, " ", shown); finding("glue-word-macro", path, "'" shown "' can change what a glue file says") }
function read_directives(path,    number, text, sign, before, word, name) {
    load(path); text = ""
    for (number = 1; number <= lines; number++) {
        sign = raw[number]
        if (sign ~ /\\[^!-~]*\r/ || (number < lines && sign ~ /\\[^!-~]+$/)) hides(path, "\\ and white space")
        gsub(/%:/, "#", sign)
        if (sign ~ /\\$/) text = text substr(sign, 1, length(sign) - 1); else text = text sign "\n"
    }
    gsub(/%:/, "#", text)
    if (index(text, "??=")) hides(path, "??=")
    if (index(text, "??/")) hides(path, "??/")
    if (index(text, "_Pragma")) hides(path, "_Pragma")
    before = ""
    while ((number = index(text, "#")) > 0) {
        before = substr(before substr(text, 1, number - 1), 1); sub(/^.*\n/, "", before); text = substr(text, number + 1)
        sign = after_gap(text)
        if (match(sign, /^(define|include|import|pragma)/)) {
            word = substr(sign, 1, RLENGTH); sign = after_gap(substr(sign, RLENGTH + 1)); match(sign, /^[!-~]*/); name = substr(sign, 1, RLENGTH)
            if ((before ~ /^[^!-~]*$/ || before ~ /(\r|\*\/)[^!-~]*$/) && !(word == "include" && plain_header(name))) {
                match(name, /^[A-Za-z0-9_]*/)
                if (word != "define" || (substr(name, 1, RLENGTH) in glue_word)) hides(path, word " " name)
            }
        }
        before = before "#"
    }
}
function after_gap(text,    end) {
    while (1) {
        if (match(text, /^[^!-~]+/)) text = substr(text, RLENGTH + 1)
        else if (substr(text, 1, 2) == "/*" && (end = index(substr(text, 3), "*/")) > 0) text = substr(text, end + 4)
        else return text
    }
}
function plain_header(name) { # a header that this check reads, or one of the system
    if (substr(name, 1, 1) == "\\") return 1
    return name ~ /^["<]([A-Za-z0-9_+-][A-Za-z0-9_.+-]*\/)*[A-Za-z0-9_+-][A-Za-z0-9_.+-]*\.h[">]/ && name !~ /^["<](\.git|buck-out|cache|gate|third_party|tools\/tests\/fixtures|tools\/borders\/tests\/demo)\//
}
