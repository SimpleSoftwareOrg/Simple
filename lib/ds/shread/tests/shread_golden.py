"""Writes shread_golden_tree.c, an invented tree, and shread_golden.c, command lines and what GNU coreutils and findutils say about them
on that tree (LC_ALL=C), into the folder of this script. The tree is made in the folder that is named, and removed again.

    python3 -I -B shread_golden.py FOLDER

Three things are not taken from the programs: owner and time of `ls -l`, the size and the blocks of a folder (they belong to the
file system; here 4096 bytes and 4 blocks), and the order of `find`, which is that of the disk; here the names are in byte order.
The widths of the columns of `ls -l` follow from the size of a folder, so they are worked out here. The same rule must first give the
widths that the real program has printed, with the real sizes; otherwise the script stops."""
import itertools
import os
import re
import shlex
import shutil
import stat
import subprocess
import sys

LINES = "".join(f"line {number}\n" for number in range(1, 26))
TREE = [
    ("+plus", "PLAIN", "plus\n"),
    ("-x", "PLAIN", "dash\n"),
    (".config/set", "PLAIN", "set\n"),
    (".profile", "PLAIN", "hidden\n"),
    ("Read.md", "PLAIN", "# Read\n\nSome words here.\n"),
    ("a.txt", "PLAIN", "one\ntwo\nthree\n"),
    ("again", "LINK", "a.txt"),
    ("bin/run.sh", "EXECUTABLE", "#!/bin/sh\necho run\n"),
    ("blank", "PLAIN", "\n\nfirst\n\n  second\n\n"),
    ("bytes", "PLAIN", "a\001b \x80 \xa0 c\x85d\te\vf\fg\rh\n"),
    ("empty", "PLAIN", ""),
    ("lib-a/one.c", "PLAIN", "int one;\n"),
    ("lib.c", "PLAIN", "int lib;\n"),
    ("lib/.hidden/file", "PLAIN", "x\n"),
    ("lib/deep/er/last.h", "PLAIN", "#define LAST 1\n"),
    ("lib/deep/two.c", "PLAIN", "int two;\nint three;\n"),
    ("lib/one.c", "PLAIN", "int one;\n"),
    ("lib/way", "LINK", "deep/er"),
    ("lines", "PLAIN", LINES),
    ("lost", "LINK", "nowhere"),
    ("name with space", "PLAIN", "space\n"),
    ("no_end", "PLAIN", "first\nlast without end"),
    ("way", "LINK", "lib/deep"),
    ("wide", "PLAIN", "0123456789abcde\n" * 64),
]
COMMANDS = r"""
ls
ls -a
ls -l
ls -la
ls -l -- lib
ls -R
ls -aR lib
ls -lR lib
ls -laR lib
ls -d
ls -ld
ls -ld lib lib/ a.txt
ls -d lib way lost .
ls lib
ls lib/
ls ./lib//deep/
ls -l lib
ls -l lib/deep lib-a
ls -la bin
ls lib a.txt
ls lines a.txt lib-a lib
ls -l lines a.txt empty lib-a
ls -l empty lib
ls -l lib a.txt lib-a
ls -l empty nope lib/way/ -- lib//
ls a.txt a.txt
ls nope
ls nope a.txt
ls nope lib
ls nope lib bin a.txt
ls a.txt/
ls a.txt/x
ls way
ls way/
ls -l way
ls -l way/
ls lost
ls lost/
ls -l lost again
ls -R way
ls -R lib-a bin
ls -R lib//
ls -aR .//
ls -R lib//deep/// bin
ls -lR a.txt lib//
ls -R a.txt
ls -a lib/.hidden
ls -- -x
ls -l -- -x +plus
ls lib/../bin
ls lib/way/..
ls /tree
ls /tree/lib
ls -1 -a lib/deep
ls lib -a
ls -lR lib/way
cat a.txt
cat a.txt no_end a.txt
cat -n a.txt
cat -n a.txt no_end Read.md
cat -n blank empty lines
cat nope a.txt
cat lib a.txt
cat a.txt/
cat a.txt/x
cat again
cat lost
cat way
cat way/two.c
cat lib/way/last.h
cat empty
cat ./lib/../a.txt
cat 'name with space'
cat -- -x
cat -nn a.txt
cat a.txt -n
cat /tree/a.txt
cat < one\ntwo
cat - < one\ntwo
cat -n - a.txt < one\ntwo
cat a.txt - < one\n
cat <
head lines
head -n 3 lines
head -n3 lines
head -3 lines
head -n 0 lines
head -n 100 lines
head -n -20 lines
head -n -30 lines
head -n -0 lines
head -n -1 no_end
head -c 10 lines
head -c10 lines
head -c -100 lines
head -c 1000 lines
head -c 0 lines
head -n 2 a.txt no_end
head -n 2 a.txt no_end nope lib a.txt
head -n 2 empty a.txt
head nope
head lib
head -n 0 lib a.txt
head -c 0 lib
head -n -0 lib
head -c -1 lib
head lib nope a.txt
head -n 1 < one\ntwo\n
head -n 1 - a.txt < one\ntwo\n
head -2 -- a.txt
head -n 2 again
head a.txt/x
tail lines
tail -n 3 lines
tail -n3 lines
tail -3 lines
tail -n -3 lines
tail -n 0 lines
tail -n 100 lines
tail -n +20 lines
tail -n +0 a.txt
tail -n +1 a.txt
tail -n +2 a.txt
tail -n +100 a.txt
tail -n 1 no_end
tail -n 2 no_end
tail -n 2 blank
tail -c 10 lines
tail -c 1000 a.txt
tail -c +5 a.txt
tail -c +0 a.txt
tail -c 0 a.txt
tail -n 0 nope a.txt
tail -c 0 lib a.txt
tail -n 1 a.txt no_end
tail -n 1 a.txt nope lib no_end
tail -n +2 a.txt no_end
tail nope
tail lib
tail -n 1 < one\ntwo\n
tail -n 1 - a.txt < one\ntwo\n
tail -1 < one\ntwo\n
wc a.txt
wc -l a.txt
wc -w a.txt
wc -c a.txt
wc -lw a.txt
wc -c -l a.txt
wc -l a.txt lines
wc a.txt lines wide
wc -l a.txt nope lines
wc nope
wc nope nope
wc lib
wc -l lib
wc lib a.txt
wc empty
wc -l no_end
wc bytes
wc blank Read.md
wc again
wc a.txt/x
wc < one two\n
wc -l < one two\n
wc -l - < one two\n
wc - a.txt < one two\n
wc -c < one two\n
wc << one two\n
wc <<
wc - a.txt << one two\n
wc -l 'name with space'
nl -ba a.txt
nl -ba blank
nl -b a blank
nl blank
nl -bt blank
nl -ba no_end a.txt
nl no_end empty blank
nl nope a.txt
nl lib
nl -ba < one\n\ntwo
nl -ba lines
find
find .
find lib
find lib/
find ./lib
find lib//
find lib/deep/..
find lib -name '*.c'
find . -name '*.c'
find . -name '*.C'
find . -iname '*.C'
find . -iname 'read*'
find . -name '.*'
find . -name '*.[ch]'
find . -name '[!a-l]*'
find . -name '[^a-l]*'
find . -iname '[A-C]*'
find . -name '[]x-]*'
find . -name '?ib*'
find . -name 'lib\-a'
find . -name 'name with*'
find lib/ -name lib
find lib/deep -name deep
find . -name .
find . -path './lib/*'
find . -path '*deep*'
find lib -path 'lib/*/two.c'
find . -type f
find . -type d
find . -type l
find . -maxdepth 0
find . -maxdepth 1
find . -maxdepth 2 -type f
find . -maxdepth 1 -type d
find . -type d -maxdepth 1
find . -not -name '*.c'
find . -not -not -name '*.c'
find . ! -name '*.c' -type f
find . -name '*.c' -o -name '*.h'
find . -name '*.c' -o -name '*.h' -print
find . -name '*.c' -print -o -name '*.h' -print
find . -type f -name '*.c' -print
find . -name a.txt -print -print
find . -not -print -name a.txt
find . -not -name '*.c' -not -path './.*' -type f
find lib bin -type f
find nope
find lib nope bin -name '*.sh'
find a.txt
find a.txt/
find way
find way/
find lost
find lib -name a/b
find /tree/lib -type d
find . -name ''
find lib -maxdepth 1 -o -name x
stat -c %s a.txt
stat -c %n a.txt
stat -c '%n %s' a.txt lines
stat -c '%s\n%%' a.txt
stat -c '' a.txt
stat -c '%s %n' again lost
stat -c %s nope a.txt
stat -c %s a.txt/x
stat -c%s wide
stat -c %n lib way/
stat a.txt -c 'size: %s.'
pwd
basename lib/one.c
basename lib/one.c .c
basename lib/deep/
basename /
basename //
basename .c .c
basename a.c a.c
basename ''
basename a.txt txt
basename a ''
basename lib///
dirname lib/one.c
dirname lib
dirname lib/deep/ /a a//b ///a/b '' /
dirname a/b//
echo
echo one two
echo 'one  two' ''
echo -x
echo one -n
echo 'a\nb'
echo -
echo --
echo -nx
printf 'plain'
printf 'one\ntwo\t%%\\\"\n'
printf '%s\n' one two three
printf '%s\n'
printf '%s-%s\n' one two three
printf '%s=%d\n' one 1 two -2 three
printf '%d\n' 0 12 -34
printf ''
printf '%s' ''
printf '%d%s.x\n' 7
true
false
true a
test
test a
test ''
test -f a.txt
test -f lib
test -f again
test -f lost
test -f nope
test -f a.txt/x
test -d lib
test -d way
test -d a.txt
test -e a.txt
test -e ''
test -e lost
test -L lost
test -h again
test -L a.txt
test -s a.txt
test -s empty
test -s lib
test -x bin/run.sh
test -x a.txt
test -x lib
test -r a.txt
test -n ''
test -n a
test -z ''
test -z a
test -n
test ! ''
test ! a
test ! -f a.txt
test ! -f nope
test a = a
test a == b
test a != b
test a != a
test ! a = a
test ! = !
test ! ! a
test 1 -eq 1
test 1 -eq 2
test 1 -ne 2
test 2 -ne 2
test 1 -lt 2
test 2 -lt 2
test 2 -le 2
test 3 -le 2
test 3 -gt 2
test 2 -gt 2
test 2 -ge 2
test 1 -ge 2
test -3 -lt 2
test 007 -eq 7
[ a = a ]
[ a = b ]
[ ]
[ -d lib ]
[ ! -d lib ]
""".strip("\n").split("\n")
MODES = {"PLAIN": 0o644, "EXECUTABLE": 0o755}
ROW = re.compile(r"^ *(\d+) ([dl-][rwx-]{9}) ( *\d+) \S+ +\S+ ( *\d+) .{12} (.*)$")
ROOM = 150


def program(name):
    ours = f"/usr/bin/gnu{name}"
    path = ours if os.path.exists(ours) else f"/usr/bin/{name}"
    asked = path.replace("test", "cat").replace("[", "cat")
    if "GNU" not in subprocess.run([asked, "--version"], capture_output=True, text=True, check=False).stdout:
        raise SystemExit(f"{path} is not the one of GNU")
    return path


def make(root):
    for path, mode, text in TREE:
        full = os.path.join(root, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        if mode == "LINK":
            os.symlink(text, full)
            continue
        with open(full, "w", encoding="latin-1", newline="") as out:
            out.write(text)
        os.chmod(full, MODES[mode])
    for folder, _, _ in os.walk(root):
        os.chmod(folder, 0o755)


def named_folders(words, root):
    """The folders among the operands of `ls -l`, in the form of the rows of long_block."""
    end = words.index("--") if "--" in words else len(words)
    names = [word for word in words[1:end] if word[:1] != "-"] + words[end + 1:]
    paths = [os.path.join(root, name) for name in names if name]
    found = [os.lstat(path) for path in paths if os.path.lexists(path)]
    return [["", "d", str(entry.st_nlink), str(entry.st_size), ""] for entry in found if stat.S_ISDIR(entry.st_mode)]


def widths(rows):
    return tuple(max([len(row[column].strip()) for row in rows] or [0]) for column in (2, 3))


def long_block(block, folders):
    """One block of rows: folders count as 4096 bytes in 4 blocks, and the columns are as wide as they then must be. The files among the
    operands are the block without a head; there the program also counts the folders among the operands."""
    head = [line for line in block if not ROW.match(line)]
    rows = [list(ROW.match(line).groups()) for line in block if ROW.match(line)]
    if head and head[-1] != f"total {sum(int(row[0]) for row in rows)}":
        raise SystemExit(f"the sum of the blocks is another one: {head[-1]}")
    counted = rows if head else rows + folders
    if any((len(row[2]), len(row[3])) != widths(counted) for row in rows):
        raise SystemExit(f"the columns have other widths: {block}")
    for row in counted:
        if row[1][0] == "d":
            row[0], row[3] = "4", "4096"
    if head:
        head[-1] = f"total {sum(int(row[0]) for row in rows)}"
    links, size = widths(counted)
    return head + [f"{mode} {link.strip():>{links}} agent agent {length.strip():>{size}} Jan  1  1970 {name}" for _, mode, link, length, name in rows]


def long_rows(text, folders):
    blocks = text.removesuffix("\n").split("\n\n")
    return "\n\n".join("\n".join(long_block(block.split("\n"), folders)) for block in blocks) + "\n" if text else ""


def sorted_paths(text, words):
    first_term = next((index for index, word in enumerate(words) if word[:1] in ("-", "!")), len(words))
    starts = words[1:first_term] or ["."]

    def key(line):
        first = next(index for index, start in enumerate(starts) if line == start or line.startswith(start.rstrip("/") + "/"))
        return first, line[len(starts[first].rstrip("/")):].split("/")
    return "".join(line + "\n" for line in sorted(text.splitlines(), key=key))


def split(command):
    """`<` gives input through a pipe, `<<` a file as input."""
    head, sign, text = command, "", ""
    for mark in (" <<", " <"):
        if mark in command:
            head, text = command.split(mark, 1)
            sign = mark.strip()
            break
    return shlex.split(head), sign == "<<", text[1:].replace("\\n", "\n")


def ask(words, is_file, text, root):
    real = [word.replace("/tree", root, 1) if word.startswith("/tree") else word for word in words]
    is_long = words[0] == "ls" and any(word[:1] == "-" and "l" in word for word in itertools.takewhile("--".__ne__, words[1:]))
    if is_long:
        real.insert(1, "-s")
    given = {"input": text.encode("latin-1")}
    if is_file:
        source = open(os.path.join(os.path.dirname(root), "input"), "w+", encoding="latin-1")
        source.write(text)
        source.seek(0)
        given = {"stdin": source}
    done = subprocess.run(real, executable=program(words[0]), cwd=root, env={"LC_ALL": "C", "PWD": root}, capture_output=True, check=False, **given)
    output, errors = (part.decode("latin-1").replace(root, "/tree") for part in (done.stdout, done.stderr))
    if is_long:
        output = long_rows(output, named_folders(real, root))
    if words[0] == "find":
        output = sorted_paths(output, words)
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
    lines = ['#include "lib/ds/shread/tests/shread_golden.h"\n', "const shread_golden_file shread_golden_files[] = {"]
    lines += [f"    {{{quoted(path)}, TREEROWS_{mode},\n     {quoted(text)}}}," for path, mode, text in sorted(TREE)]
    return "\n".join([*lines, "};\n", "const size_t shread_golden_file_count = sizeof shread_golden_files / sizeof shread_golden_files[0];\n"])


def rows_text(root):
    lines = ['#include "lib/ds/shread/tests/shread_golden.h"\n', "const shread_golden_row shread_golden_rows[] = {"]
    for command in COMMANDS:
        words, is_file, text = split(command)
        code, output, errors = ask(words, is_file, text, root)
        parts = [quoted("|".join(words)), quoted(text), str(is_file).lower(), str(code), quoted(output), quoted(errors)]
        line = f"    {{{', '.join(parts)}}},"
        if len(line) > ROOM or "\n" in line:
            is_short = len(parts[4].split("\n")[-1]) + len(parts[5].split("\n")[0]) < ROOM
            line = f"    {{{', '.join(parts[:4])},\n     {parts[4]},{' ' if is_short else chr(10) + '     '}{parts[5]}}},"
        lines.append(line)
    return "\n".join([*lines, "};\n", "const size_t shread_golden_row_count = sizeof shread_golden_rows / sizeof shread_golden_rows[0];\n"])


def main():
    above = os.path.join(sys.argv[1], "above")
    root = os.path.join(above, "tree")
    os.makedirs(root)
    os.chmod(above, 0o755)
    make(root)
    for name, text in (("shread_golden_tree.c", tree_text()), ("shread_golden.c", rows_text(root))):
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), name), "w", encoding="ascii") as out:
            out.write(text)
    shutil.rmtree(above)


if __name__ == "__main__":
    main()
