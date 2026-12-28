# One line of purpose from a README, a header's first comment or a BUCK file's comment (-v kind=readme|header|buck).
function finish(s) {
    gsub(/`|\*\*/, "", s); gsub(/\[|\]\([^)]*\)/, "", s); gsub(/[ \t\r]+/, " ", s); sub(/^ /, "", s)
    sub(/^(lib\/)?[A-Za-z0-9_\/.-]+\.(h|pem):[ ]*/, "", s)
    if (match(s, /[.?!]( |$)/)) s = substr(s, 1, RSTART - 1)
    sub(/[ :;,]+$/, "", s)
    if (s != "") { print s; done = 1; exit }
    text = ""
}
kind == "readme" && /^#/ {
    if (text != "") finish(text)
    if ($0 ~ /^# [^:]*(:| — )/) { line = $0; sub(/^# [^:]*(:| — )[ ]*/, "", line); if (line ~ / /) title = line }
    next
}
kind == "readme" && /^(```|\||[-*] |<!--)/ { if (text != "") finish(text); next }
kind == "readme" && /^[ \t]*$/ { if (text != "") finish(text); next }
kind == "readme" { if (title != "") finish(title); text = text " " $0; next }
kind == "header" && !open && /^[ \t]*(\/\*|\/\/)/ { open = 1 }
kind == "header" && open {
    line = $0; last = (line ~ /\*\//); slashes = (line ~ /^[ \t]*\/\//)
    sub(/^[ \t]*(\/\*+|\/\/|\*)?/, "", line); sub(/\*\/.*/, "", line)
    text = text " " line
    if (last || (!slashes && line ~ /^[ \t]*$/)) finish(text)
    next
}
kind == "buck" && /^#/ { line = $0; sub(/^#+/, "", line); text = text " " line; next }
kind == "buck" && text != "" { finish(text) }
END { if (!done) { if (title != "") print title; else finish(text) } }
