r"""Writes shtext_golden_tree.c, a few invented files, and shtext_golden.c, command lines and what GNU sed and GNU coreutils say about
them, into the folder of this script. The files are made in the folder that is named, and removed again.

    python3 -I -B shtext_golden.py FOLDER

sed runs with LC_ALL=C.UTF-8, all others with LC_ALL=C. `sed -i` answers with the changed files, each behind a line `=== PATH`."""
import os
import shlex
import shutil
import subprocess
import sys

TREE = [
    ("abc", "a\nb\nc\n"),
    ("code.c", "#include <x.h>\n\nint one(void) {\n    return 1;\n}\n\nint two(void) {\n    return 2;\n}\n"),
    ("empty", ""),
    ("letters", "Abc def\nXYZ-12\n\tin\n"),
    ("lib/one.txt", "red\ngreen\nblue\n"),
    ("lib/two.txt", "red\nblack\n"),
    ("no_end", "first\nlast"),
    ("numbers", "10\n9\n-3\n2.5\n2.45\n\n007\n 8\n+4\nx\n-0\n.5\n10 a\n"),
    ("rows", "b:2:x\na:10:y\nc::z\na:2:x\nno\n"),
    ("sizes", "1K\n1023\n2M\n1.5K\n3G\n0\n-1K\n12k\n500\n"),
    ("table", "pear  3 red\napple 12 green\nfig 3 blue\n  lime 1 green\n"),
    ("ten", "".join(f"{number}\n" for number in range(1, 11))),
    ("twice", "a\na\nb\na\nc\nc\nc\nB\n"),
    ("words", "жaж\nплод one\n"),
]
SED = r"""
sed -n 3p ten
sed -n '2,4p' ten
sed -n '$p' ten
sed -n '$=' ten
sed -n '$=' abc ten
sed '2,9d' ten
sed '/[5-9]/d' ten
sed -n '/[5-9]/,3p' ten
sed -n '2,/[2-4]/p' ten
sed -n '5,2p' ten
sed -n '/[37]/,+1p' ten
sed -n '/3/,/3/p' ten
sed -n '9,+5p' ten
sed -n '2,4!p' ten
sed -n '2d;2,3p' ten
sed -n '2d;2,/5/p' ten
sed -n '2d;2,+1p' ten
sed -n '2,3d;2,3p' ten
sed -n '2,3d;2,+1p' ten
sed -n '2,3d;1,+1p' ten
sed -n '2,3d;1,2p' ten
sed -n '1,4d;2,$p' ten
sed -n '/[1-3]/d;/4/,3p' ten
sed '1d;1,2!d' ten
sed '2d;2,3s/^/>/' abc
sed '2d;2,3c C' ten
sed -n '$!p' ten
sed ' 2 , 9 d ; p' ten
sed '2 ! d' abc
sed 2q ten
sed '$q' no_end
sed -n 'p;$q' no_end
sed '$a x
$q' no_end
sed '2q;p' ten
sed '1d;$d' abc no_end
sed '$d' no_end
sed p no_end
sed = no_end
sed '$!d' abc no_end abc
sed '' abc empty no_end
sed 's/a/b/' abc
sed 's/b*/x/g' <abc
sed 's/b*/x/g' <baaac
sed 's/b*/x/2' <baaac
sed 's/b*/x/2g' <abc\nbbbb
sed 's/x*/-/g' <abc\n\n
sed 's/a*/<&>/g' <baaac
sed 's/^a/x/g' <aaa
sed 's/a$/x/g' <aaa
sed 's/a/x/2' <aaaa
sed 's/a/x/3g' <aaaaa
sed 's/A/x/ig' <aAa
sed 's/A/x/I2' <aAa
sed -n 's/a/x/p' abc
sed 's/a/x/p' abc
sed -n 's/a/x/gp;s/x/y/p' <aba
sed -e 's/a/b/' -e 's/b/c/g' abc
sed 's/a/b/;s/b/c/g;' abc
sed -E 's/([a-z]+) ([a-z]+)/\2 \1/' letters
sed -E 's/(x)|(b)/<\2\1>/' abc
sed 's/\([a-z]*\)-\{0,1\}/[\1]/' letters
sed 's/one\|two/THREE/' code.c
sed 's/\<int\>/long/;s/\bvoid\b//' code.c
sed 's/[[:space:]]*$//' <'a  \n b\t\n'
sed 's/\t/TAB/g' letters
sed 's/ /\t/' letters
sed 's/ /\n/' letters
sed 's/b/&&\&/' abc
sed 's/b/\\/' abc
sed 's/b/a\
b/' abc
sed 's,/usr/bin,/opt,' </usr/bin/x
sed 's#a#/#' abc
sed 's|a|\||' abc
sed 's/\//|/g' <a/b/c
sed 's,a\,b,c,' <a,b
sed 's/\./x/g' <a.b.c
sed 's/a.c/x/' <abc\na.c
sed 's/a\+/x/g' <baab
sed -E 's/a+/x/g' <baab
sed -E 's/a{2}/x/g' <baaab
sed -E 's/a{,2}b|[]){]|\)|\{|}/x/g' <aab){]a}
sed -E 's/(a|ab)(c|bcd)/[\1|\2]/' <abcd
sed 's/$/;/' abc
sed 's/^/  /' no_end
sed 's/.*/"&"/' abc
sed '/^$/d' code.c
sed '/int one/,/^}/d' code.c
sed '/int two/s/void/int x/' code.c
sed '/B/Id' twice
sed '/a/!s/$/ no/' twice
sed 'a hi' no_end
sed 'i hi' no_end
sed 'c hi' no_end
sed '1i one' abc
sed '$a end' abc
sed '2i\  in' abc
sed '2a\in' abc
sed '2a\
  two\
three' abc
sed '2c\
new' abc
sed '1a   lead  ' abc
sed '1a a one\\two' abc
sed '1a x\ty\nz' abc
sed '1,2c C' abc
sed '1,2!c C' abc
sed '$!c C' abc
sed '2,1c C' abc
sed '2,/x/c C' abc
sed '2,$c C' abc
sed '/c/,$c C' abc
sed '1,+0c C' abc
sed '3,9c C' abc
sed -e '1a one' -e '1a two' -e '1i zero' abc
sed '2a x
2d' abc
sed '1a x;p' abc
sed '2=' abc
sed -n '/b/=' abc
sed 's/ж/x/g' words
sed 's/./x/g' words
sed 's/о/&&/' words
sed -- p abc
sed p -n abc
sed -ne p abc
sed -n -e2p abc
sed -i 's/red/RED/' lib/one.txt lib/two.txt
sed -i 1d lib/one.txt empty no_end
sed -i '2d;2,3s/^/>/' lib/one.txt abc
sed -i '$q' no_end
sed -i 2q ten lib/one.txt
sed -i -e '$a x' no_end
sed -i -n '2,3p' lib/one.txt lib/two.txt
sed -i '/r/,/g/d' lib/one.txt lib/two.txt
"""
SORT = r"""
sort abc twice
sort -r twice
sort -u twice
sort -ru twice
sort numbers
sort -n numbers
sort -rn numbers
sort -nu numbers
sort -h sizes
sort -hr sizes
sort -h <1.K\n1K\n0K\n0M\nK\n-2G\n-3K
sort -n <00.50\n.5\n0.5000\n-.5\n-0.50\n--5\n5-\n5x\n1,000\n123456789012345678901234567890\n99999999999999999999999999999
sort -t: -k2 rows
sort -t : -k 2,2 rows
sort -t: -k2,2n rows
sort -t: -k2n -k1,1r rows
sort -t: -k1,1 -k2,2nr rows
sort -n -t: -k2,2 -k3,3r rows
sort -r -t: -k1,1 rows
sort -u -t: -k1,1 rows
sort -u -t: -k3,3 rows
sort -t: -k3,2 rows
sort -t: -k9 rows
sort -k2 table
sort -k2,2 table
sort -k2,2n table
sort -k3,3 -k2,2n table
sort -k 2nr table
sort -k1,1 table
sort -u -k3 table
sort no_end abc
sort empty
sort -
sort - no_end <z\nb
sort <b\n\na\n\n
sort numbers -n
sort -n <1 b\n01 a\n1 a\n1.0
sort -rn <1 b\n01 a\n1 a\n1.0
sort -nu <1 b\n01 a\n1 a\n1.0
sort -- abc
uniq twice
uniq -c twice
uniq -d twice
uniq -u twice
uniq -cd twice
uniq -c no_end
uniq <\n\n\na
uniq empty
"""
SMALL = r"""
cut -d: -f1 rows
cut -d: -f2- rows
cut -d: -f-2 rows
cut -d: -f1,3 rows
cut -d: -f3,1 rows
cut -d : -f 2 rows
cut -f1 letters
cut -f2 <a\tb\tc\nno\n\t\t
cut -d' ' -f1-2,2-3,7 table
cut -c1 letters
cut -c2-3 letters
cut -c-2,5- letters
cut -b3 no_end
cut -c5,1-2 letters
cut -d: -f2 no_end
cut -d: -f2 <a:b\n:\n\n:x
cut -c 9 abc
tr a b <banana
tr abc xy <aabbccdd
tr a-z A-Z <Abc-xyz
tr '[a-z]' '[A-Z]' <[ab]z
tr '[:lower:]' '[:upper:]' <Abc-xyz
tr '[:upper:]' '[:lower:]' <Abc-XYZ
tr -d '\n' <a\nb\n
tr -d a-c <abcdabcd
tr -d '[:space:]' <'a b\tc\n'
tr -d '[:punct:][:digit:]' <a.b,c-1_2
tr -cd '[:alnum:]\n' <'a-b c_1\n'
tr -c 'a-z\n' _ <'a-B c9\n'
tr -c a xy <ab
tr '[:alpha:]' x-z <aAb1
tr -s ' ' <'a   b  c'
tr -s 'a-z' <aabbccAA
tr -s ab xx <aabbab-x
tr -ds a-b c-d <abccddab
tr -cs 'a-z' '\n' <'one, two;;three\n'
tr '\n' ' ' <a\nb\n
tr ' ' '\n' <'a b c'
tr '\t' '\\' <'a\tb'
tr '\141' x <abc
tr -d '\000-\037' <'a\tb\nc'
tr a- x_ <a-b
tr -- -a xy <a-b
tac abc
tac no_end
tac abc no_end
tac empty
tac <\n\na
paste -sd, abc
paste -sd, no_end
paste -s abc
paste -s -d ' ' abc lib/one.txt
paste -sd, empty
paste -sd, empty abc
paste -sd '\n' abc
paste -d, -s - <x\ny
"""
ROOM = 150
SIGN = "\037"


def program(name):
    ours = f"/usr/bin/gnu{name}"
    path = ours if os.path.exists(ours) else f"/usr/bin/{name}"
    if "GNU" not in subprocess.run([path, "--version"], capture_output=True, text=True, check=False).stdout:
        raise SystemExit(f"{path} is not the one of GNU")
    return path


def make(root):
    for path, text in TREE:
        full = os.path.join(root, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "wb") as out:
            out.write(text.encode())


def commands(text):
    """A command goes on in the next line while a quote is open."""
    held = ""
    for line in text.strip("\n").split("\n"):
        held = f"{held}\n{line}" if held else line
        if held.count("'") % 2:
            continue
        yield split(held)
        held = ""


def split(command):
    head, _, text = command.partition(" <")
    if text.startswith("'"):
        text = text.strip("'")
    return shlex.split(head), text.replace("\\n", "\n").replace("\\t", "\t")


def files_after(words, root):
    parts = []
    for path in [word for word in words if os.path.isfile(os.path.join(root, word))]:
        with open(os.path.join(root, path), "rb") as source:
            text = source.read().decode()
        if text != dict(TREE)[path]:
            parts.append(f"=== {path}\n{text}")
    return "".join(parts)


def ask(words, text, root):
    make(root)
    language = "C.UTF-8" if words[0] == "sed" else "C"
    done = subprocess.run(words, executable=program(words[0]), cwd=root, env={"LC_ALL": language}, capture_output=True, check=False,
                          input=text.encode())
    if done.returncode != 0 or done.stderr:
        raise SystemExit(f"{words}: {done.stderr.decode()}")
    return files_after(words, root) if "-i" in words else done.stdout.decode()


def quoted(text, indent="     "):
    signs = {"\n": "\\n", "\t": "\\t", '"': '\\"', "\\": "\\\\", "?": "\\?"}
    parts = [""]
    for byte in text.encode():
        sign = chr(byte)
        add = signs.get(sign, sign if " " <= sign <= "~" else f"\\{byte:03o}")
        if len(parts[-1]) + len(add) > ROOM:
            parts.append("")
        parts[-1] += add
    return ("\n" + indent).join(f'"{part}"' for part in parts)


def tree_text():
    lines = ['#include "lib/ds/shtext/tests/shtext_golden.h"\n', "const shtext_golden_file shtext_golden_files[] = {"]
    lines += [f"    {{{quoted(path)},\n     {quoted(text)}}}," for path, text in sorted(TREE)]
    return "\n".join([*lines, "};\n", "const size_t shtext_golden_file_count = sizeof shtext_golden_files / sizeof shtext_golden_files[0];\n"])


def rows(root):
    for words, text in [*commands(SED), *commands(SORT), *commands(SMALL)]:
        yield words, text, ask(words, text, root)


def rows_text(root):
    lines = ['#include "lib/ds/shtext/tests/shtext_golden.h"\n', "const shtext_golden_row shtext_golden_rows[] = {"]
    lines += [f"    {{{quoted(SIGN.join(words))},\n     {quoted(text)},\n     {quoted(output)}}}," for words, text, output in rows(root)]
    return "\n".join([*lines, "};\n", "const size_t shtext_golden_row_count = sizeof shtext_golden_rows / sizeof shtext_golden_rows[0];\n"])


def main():
    root = os.path.join(sys.argv[1], "shtext-tree")
    os.makedirs(root)
    for name, text in (("shtext_golden_tree.c", tree_text()), ("shtext_golden.c", rows_text(root))):
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), name), "w", encoding="ascii") as out:
            out.write(text)
    shutil.rmtree(root)


if __name__ == "__main__":
    main()
