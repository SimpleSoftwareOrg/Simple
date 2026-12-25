"""Writes shfind_golden_tree.c, an invented tree, and shfind_golden.c, command lines and what GNU grep and ripgrep say about them on
that tree (LC_ALL=C.UTF-8, rg with --sort path), into the folder of this script. The tree is made in the folder that is named, and
removed again. `grep -r` takes the files as the disk lists them, so the folder must lie on a file system that lists new files first
or last in the order in which they were made (tmpfs does); the script checks it.

    python3 -I -B shfind_golden.py FOLDER RIPGREP"""
import os
import shlex
import shutil
import subprocess
import sys

LINES = "".join(f"line {number}\n" for number in range(1, 26))
CODE = "#include <stdio.h>\n\nint main(void) {\n    int count = 0;\n    count++;\n    print(count);\n    return count;\n}\n"
TREE = [
    ("+plus", "PLAIN", "plus count\n"),
    ("-x", "PLAIN", "dash count\n"),
    (".config/set", "PLAIN", "hidden count\n"),
    (".gitignore", "PLAIN", "lines\nlib\n"),
    (".profile", "PLAIN", "count=1\n"),
    ("Read.md", "PLAIN", "# Read\n\nCount the words, count them all.\nThe counter counts.\n"),
    ("again", "LINK", "main.c"),
    ("bin/run.sh", "EXECUTABLE", "#!/bin/sh\necho count\n"),
    ("bytes", "PLAIN", "one count\n\0two count\0three count\nfour\n"),
    ("empty", "PLAIN", ""),
    ("lib-a/one.c", "PLAIN", "int one;\nint count;\n"),
    ("lib.c", "PLAIN", "int lib;\n"),
    ("lib/.hidden/file", "PLAIN", "deep count\n"),
    ("lib/.two.c", "PLAIN", "int count_two;\n"),
    ("lib/deep/er/last.h", "PLAIN", "#define COUNT 1\n"),
    ("lib/deep/two.py", "PLAIN", "count = 2\nprint(count)\n"),
    ("lib/one.c", "PLAIN", "int one;\nint other;\nint count(int one);\n"),
    ("lib/way", "LINK", "deep/er"),
    ("lines", "PLAIN", LINES),
    ("lost", "LINK", "nowhere"),
    ("main.c", "PLAIN", CODE),
    ("name with space", "PLAIN", "a count\n"),
    ("no_end", "PLAIN", "first\ncount without end"),
    ("odd/latin", "PLAIN", "caf\xe9 latin\nplain latin\nlatin again\n"),
    ("odd/signs", "PLAIN", "gr\xc3\xbc\xc3\x9fe\n\xe2\x82\xac 5\nplain\n"),
    ("way", "LINK", "lib/deep"),
]
COMMANDS = r"""
grep count main.c
grep -n count main.c
grep -i count Read.md
grep -in COUNT Read.md lib/deep/er/last.h
grep -l count main.c lib.c lib-a/one.c
grep -L count main.c lib.c lib-a/one.c
grep -L count main.c
grep -L nothing main.c
grep -lL count main.c lib.c
grep -Ll count main.c lib.c
grep -c count main.c
grep -c count main.c lib.c empty
grep -c nothing main.c
grep -lc count main.c
grep -cv count main.c
grep -vc count main.c lib.c
grep -vn count main.c
grep -v '' main.c
grep '' main.c
grep '' empty
grep -v x empty
grep -cx '' main.c
grep -r count
grep -r count .
grep -rn count lib
grep -rn count lib/
grep -rn count ./lib/deep
grep -r count main.c
grep -rh count lib bin
grep -rH count main.c
grep -hH count main.c
grep -Hh count main.c lib-a/one.c
grep -rl count
grep -rL count
grep -rc count lib
grep -R count lib
grep -R COUNT way
grep -r COUNT way
grep -r count again way/
grep -R plain odd
grep -rn --include='*.c' int
grep -rn --include='*.c' --include='*.h' -i count .
grep -rn --exclude='*.c' count .
grep -rn --exclude '*.c' --exclude-dir lib count .
grep -rl --exclude-dir=lib --exclude-dir='.*' count
grep -rl --exclude-dir=lib/ count
grep -rl --include='*.c' --exclude='l*' int
grep -rl --exclude='l*' --include='*.c' int
grep -rl --exclude-dir=deep count lib lib/deep
grep -l --include='*.h' count main.c lib/deep/er/last.h
grep --exclude='*.c' count main.c lib/one.c Read.md
grep -rl --include='[l-o]*.?' int
grep -rl --include='[!l]*' int
grep -E 'count(\+\+|;)' main.c
grep -E 'one|other' lib/one.c
grep 'one\|other' lib/one.c
grep -nE '^(int|#include)' main.c lib/one.c
grep 'co*unt' main.c
grep -E 'cou?n{1,2}t+' main.c
grep 'cou\?n\{1,2\}t\+' main.c
grep '[[:digit:]]$' lines
grep -F 'count(int' lib/one.c
grep -F 'print(' main.c lib/deep/two.py
grep -F '.' lib.c main.c
grep -Fx 'int one;' lib/one.c lib-a/one.c
grep -x 'int o.*' lib/one.c
grep -w count main.c Read.md lib/.two.c
grep -w coun main.c
grep -wo 'c[a-z]*' Read.md
grep -o count Read.md
grep -on 'count[a-z]*' Read.md
grep -oi 'c[a-z]*t' Read.md main.c
grep -o 'x*' main.c
grep -ov count main.c
grep -oc count Read.md
grep -on . odd/signs
grep -q count main.c
grep -q nothing main.c
grep -q count nope main.c
grep -q count main.c nope
grep -q nothing nope main.c
grep count nope
grep count nope main.c
grep -s count nope main.c
grep -s count nope
grep count lib
grep count lib main.c
grep -s count lib main.c
grep count main.c/x
grep count main.c/
grep count lost
grep -r count lost lib-a
grep -m 1 count main.c
grep -m1 -n count main.c lib-a/one.c
grep -m 2 -c count main.c
grep -m 0 count main.c
grep -m 0 -L count main.c
grep -v '' missing
grep -vc '' main.c
grep -vL '' main.c missing
grep -m 1 -A 2 count main.c
grep -m 1 -v int main.c
grep -A 1 'line 2$' lines
grep -B 1 'line 2$' lines
grep -C 1 'line 2$' lines
grep -n -C 1 'line [15]$' lines
grep -n -C 2 'line [147]$' lines
grep -A1 -B2 'line [19]0*$' lines
grep -C 2 -A 0 'line 9' lines
grep -A 0 'line [135]$' lines
grep -B 100 -n 'line 3$' lines
grep -A 100 'line 23' lines
grep -n -A 1 one lib/one.c lib-a/one.c
grep -rn -A 1 'int one' lib lib-a
grep -o -A 1 'line [13]$' lines
grep -onv -A 1 'line 1' lines
grep -e one -e other lib/one.c
grep -eone -eother lib/one.c
grep -e one lib/one.c -e other
grep -F -e 'one;' -e '(int' lib/one.c
grep -i -e COUNT -e lib lib.c lib-a/one.c
grep -ne -x -- -x
grep dash -- -x
grep count -n main.c
grep count main.c -n
grep count 'name with space' no_end +plus
grep -n count no_end
grep count bytes
grep -c count bytes
grep -A1 count bytes lib-a/one.c
grep -c count lib main.c
grep -L count lib
grep -c '^t' bytes
grep -l count bytes
grep -o count bytes main.c
grep -n nothing bytes
grep -v count bytes
grep plain odd/latin
grep latin odd/latin
grep -n latin odd/latin
grep -c latin odd/latin
grep -o latin odd/latin
grep -h latin odd/latin odd/signs
grep 'latin$' odd/latin
grep 'gr..e' odd/signs
grep -w 5 odd/signs
grep -E '\w+ [0-9]+$' lines
grep -c '^. 5$' odd/signs
grep count < one\ncount two\n
grep -n count - main.c < a count\n
grep -c count < one\ntwo\n
grep nothing < one\ntwo\n
grep -H count - < a count
grep -l count < a count\n
grep -q count < a count\n
grep count <
grep -r count - < a count\n
grep /tree /tree/main.c
grep -l count /tree/main.c /tree/lib/../main.c
grep -rl count /tree/lib
grep 'one\ntwo' < one\ntwo\nthree\n
rg count
rg count .
rg count ./lib
rg count lib
rg count lib/
rg -n count
rg -n count main.c
rg count main.c lib-a
rg count main.c lib-a bin
rg -i COUNT lib
rg -l count
rg -l count main.c
rg -c count
rg -c count main.c
rg -c nothing main.c
rg -lc count main.c
rg -cl count main.c
rg -w count
rg -wn one lib/one.c
rg -F 'count(int' lib
rg 'count\(' lib
rg -e one -e other lib/one.c
rg -e one lib/one.c lib-a
rg 'one|other' lib/one.c
rg '^int \w+;$' lib lib-a
rg '\bcount\b.*\d' lib
rg 'coun{1,2}t[;+]' main.c
rg '(int|void) [a-z]+' main.c lib.c
rg -i '^count' .
rg nothing
rg count nope
rg count nope main.c
rg nothing nope main.c
rg count main.c/x
rg count lost
rg count again
rg count way
rg count .config
rg count .profile
rg count lib/.hidden
rg count bytes
rg count bytes main.c
rg -l count bytes
rg nothing bytes
rg latin odd
rg -g '*.c' count
rg -g '*.{c,py}' count
rg -g '!*.c' count
rg -g '*.c' -g '!lib*' int
rg -g '!lib' count
rg -g '!lib/' count
rg -g 'lib/*.c' int
rg -g 'lib/**' count
rg -g '**/er/*' -i count
rg -g '/*.c' int
rg -g '*.py' -g '*.md' count
rg -g '*.md' count main.c
rg -g '.*' count
rg -g '*.c' int lib
rg -g 'one.?' int ./lib
rg -t c count
rg -tc int
rg -t py -t md count
rg -tsh count
rg -t c -g '*.md' count
rg -t c count Read.md
rg -t c -g '!*.c' count
rg -t md -g '!*' count
rg -A 1 count lib-a lib
rg -n -B 1 count main.c
rg -C1 -n 'line [15]$' lines
rg -C 1 -n 'line [147]$' lines main.c
rg -C 2 -A 0 'line 9' lines
rg -A 0 'line [135]$' lines
rg --files
rg --files lib
rg --files ./lib main.c
rg --files -g '*.c'
rg --files -t py
rg --files -g '*.none'
rg --files -g 'main.c{,x}'
rg --files -g 'main.{x,,c}'
rg --files -g 'main{.c,}'
rg --files -g '!*.c{,h}'
rg --files -g '{,main}.c'
rg --files nope lib
rg --files .config
rg --files way again
rg count < one\ncount two\n
rg -n count - < a\nb count
rg count - main.c < a count\n
rg nothing < one\n
rg -c count < count\ncount\n
rg -l count - < count\n
rg --files < one\n
rg count /tree/lib
""".strip("\n").split("\n")
MODES = {"PLAIN": 0o644, "EXECUTABLE": 0o755}
ROOM = 150


def make(root, ripgrep_order):
    """Files are made in the order that lets the disk list them in byte order."""
    for path, mode, text in sorted(TREE, key=lambda row: row[0].split("/"), reverse=ripgrep_order):
        full = os.path.join(root, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        if mode == "LINK":
            os.symlink(text, full)
            continue
        with open(full, "w", encoding="latin-1", newline="") as out:
            out.write(text)
        os.chmod(full, MODES[mode])


def is_listed_in_order(root):
    return all(os.listdir(folder) == sorted(os.listdir(folder)) for folder, _, _ in os.walk(root))


def make_in_order(above):
    root = os.path.join(above, "tree")
    for backwards in (True, False):
        make(root, backwards)
        if is_listed_in_order(root):
            return root
        shutil.rmtree(root)
    raise SystemExit("this file system lists new files in an order of its own; name a folder on a tmpfs")


def split(command):
    """`<` gives input through a pipe."""
    head, sign, text = command.partition(" <")
    return [word.replace("\\n", "\n") for word in shlex.split(head)], bool(sign), text[1:].replace("\\n", "\n")


def ask(words, has_input, text, root, ripgrep):
    real = [word.replace("/tree", root, 1) if word.startswith("/tree/") else word for word in words]
    if words[0] == "rg":
        real[1:1] = ["--no-config", "--sort", "path"]
    given = {"input": text.encode("latin-1")} if has_input else {"stdin": subprocess.DEVNULL}
    program = ripgrep if words[0] == "rg" else "/usr/bin/grep"
    done = subprocess.run([part.encode("latin-1") for part in real], executable=program, cwd=root, env={"LC_ALL": "C.UTF-8"}, capture_output=True, check=False, **given)
    output, errors = (part.decode("latin-1").replace(root, "/tree") for part in (done.stdout, done.stderr))
    return done.returncode, output, errors


def quoted(text, indent="     "):
    signs = {"\n": "\\n", "\t": "\\t", '"': '\\"', "\\": "\\\\"}
    parts = [""]
    for sign in text:
        add = signs.get(sign, sign if " " <= sign <= "~" else f"\\{ord(sign):03o}")
        if len(parts[-1]) + len(add) > ROOM:
            parts.append("")
        parts[-1] += add
    return ("\n" + indent).join(f'"{part}"' for part in parts)


def tree_text():
    lines = ['#include "lib/ds/shfind/tests/shfind_golden.h"\n', "const shfind_golden_file shfind_golden_files[] = {"]
    lines += [f"    {{{quoted(path)}, TREEROWS_{mode}, {len(text)},\n     {quoted(text)}}}," for path, mode, text in sorted(TREE)]
    return "\n".join([*lines, "};\n", "const size_t shfind_golden_file_count = sizeof shfind_golden_files / sizeof shfind_golden_files[0];\n"])


def rows_text(root, ripgrep):
    lines = ['#include "lib/ds/shfind/tests/shfind_golden.h"\n', "const shfind_golden_row shfind_golden_rows[] = {"]
    for command in COMMANDS:
        words, has_input, text = split(command)
        code, output, errors = ask(words, has_input, text, root, ripgrep)
        parts = [quoted("~".join(words)), quoted(text), str(has_input).lower(), str(code), quoted(output), quoted(errors)]
        line = f"    {{{', '.join(parts)}}},"
        lines.append(line if len(line) <= ROOM and "\n" not in line else f"    {{{', '.join(parts[:4])},\n     {parts[4]},\n     {parts[5]}}},")
    return "\n".join([*lines, "};\n", "const size_t shfind_golden_row_count = sizeof shfind_golden_rows / sizeof shfind_golden_rows[0];\n"])


def main():
    above = os.path.join(sys.argv[1], "above")
    os.makedirs(above)
    try:
        root = make_in_order(above)
        for name, text in (("shfind_golden_tree.c", tree_text()), ("shfind_golden.c", rows_text(root, sys.argv[2]))):
            with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), name), "w", encoding="ascii") as out:
                out.write(text)
    finally:
        shutil.rmtree(above)


if __name__ == "__main__":
    main()
