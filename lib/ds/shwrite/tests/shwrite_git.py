"""Writes shwrite_git.c, patches as git writes them with the files before and after, into the folder of this script. The files are made
in the folder that is named, and removed again.

    python3 -I -B shwrite_git.py FOLDER"""
import os
import shutil
import subprocess
import sys

TEN = "".join(f"line {number}\n" for number in range(1, 11))
LONG = "".join(f"row {number}\n" for number in range(1, 41))


def put(text, old, new):
    return text.replace(old, new, 1)


CASES = [
    ("one_line_changed", [], {"a.txt": "one\ntwo\nthree\n"}, {"a.txt": "one\nTWO\nthree\n"}),
    ("a_line_added_at_the_begin", [], {"a.txt": TEN}, {"a.txt": "new\n" + TEN}),
    ("a_line_added_at_the_end", [], {"a.txt": TEN}, {"a.txt": TEN + "new\n"}),
    ("lines_removed_in_the_middle", [], {"a.txt": TEN}, {"a.txt": put(TEN, "line 5\nline 6\n", "")}),
    ("two_hunks", [], {"a.txt": LONG}, {"a.txt": put(put(LONG, "row 3\n", "three\nand\n"), "row 30\n", "")}),
    ("three_hunks_with_a_heading", [], {"a.c": "int one(void) {\n" + LONG + "}\n"},
     {"a.c": put(put(put("int one(void) {\n" + LONG + "}\n", "row 2\n", "2\n"), "row 20\n", "20\n"), "row 40\n", "40\n")}),
    ("a_new_file", [], {"a.txt": "a\n"}, {"a.txt": "a\n", "lib/new.txt": "one\ntwo\n"}),
    ("a_new_empty_file", [], {"a.txt": "a\n"}, {"a.txt": "a\n", "empty": ""}),
    ("a_new_program", [], {"a.txt": "a\n"}, {"a.txt": "a\n", "+run.sh": "#!/bin/sh\n"}),
    ("a_deleted_file", [], {"a.txt": "a\n", "old.txt": "one\ntwo\n"}, {"a.txt": "a\n"}),
    ("a_deleted_empty_file", [], {"a.txt": "a\n", "old": ""}, {"a.txt": "a\n"}),
    ("renamed_only", [], {"a.txt": TEN}, {"lib/b.txt": TEN}),
    ("renamed_and_changed", [], {"a.txt": TEN}, {"lib/b.txt": put(TEN, "line 4\n", "four\n")}),
    ("copied_and_changed", ["-C", "--find-copies-harder"], {"a.txt": TEN}, {"a.txt": TEN, "b.txt": put(TEN, "line 4\n", "four\n")}),
    ("no_end_before", [], {"a.txt": "one\ntwo"}, {"a.txt": "one\ntwo\n"}),
    ("no_end_after", [], {"a.txt": "one\ntwo\n"}, {"a.txt": "one\ntwo"}),
    ("no_end_on_both_sides", [], {"a.txt": "one\ntwo"}, {"a.txt": "ONE\ntwo"}),
    ("no_end_and_a_changed_last_line", [], {"a.txt": "one\ntwo"}, {"a.txt": "one\nthree"}),
    ("made_a_program", [], {"a.sh": "a\n"}, {"+a.sh": "a\n"}),
    ("made_a_program_and_changed", [], {"a.sh": "a\nb\n"}, {"+a.sh": "a\nc\n"}),
    ("several_files", [], {"a.txt": "a\n", "b/c.txt": TEN, "d.txt": "d\n"}, {"a.txt": "A\n", "b/c.txt": put(TEN, "line 9\n", ""), "e.txt": "e\n"}),
    ("no_lines_around", ["-U0"], {"a.txt": TEN}, {"a.txt": put(put(TEN, "line 3\n", "line 3\nnew\n"), "line 8\n", "")}),
    ("a_file_emptied", [], {"a.txt": "one\ntwo\n"}, {"a.txt": ""}),
    ("an_empty_file_filled", [], {"a.txt": ""}, {"a.txt": "one\n"}),
    ("lines_that_look_like_a_patch", [], {"a.txt": "a\n-- b\n++ c\n@@ d\n"}, {"a.txt": "a\n- c\n+ d\n@@ d\n"}),
    ("a_name_with_a_blank", [], {"a b.txt": "a\n"}, {"a b.txt": "b\n"}),
    ("without_the_letters_in_front", ["--no-prefix"], {"lib/a.txt": "a\n"}, {"lib/a.txt": "b\n"}),
    ("renamed_and_made_a_program", [], {"a.sh": TEN}, {"+lib/b.sh": TEN}),
]
ROOM = 150


def git(root, *words):
    settings = {"GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1", "PATH": "/usr/bin", "LC_ALL": "C"}
    return subprocess.run(["git", *words], cwd=root, env=settings, capture_output=True, check=True).stdout.decode()


def tree_of(root, files):
    for name in os.listdir(root):
        if name != ".git":
            full = os.path.join(root, name)
            shutil.rmtree(full) if os.path.isdir(full) else os.remove(full)
    for path, text in files.items():
        full = os.path.join(root, path.lstrip("+"))
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "w", encoding="ascii") as out:
            out.write(text)
        os.chmod(full, 0o755 if path[0] == "+" else 0o644)
    git(root, "add", "-A")
    return git(root, "write-tree").strip()


def patches(root):
    git(root, "init", "-q", ".")
    for name, options, before, after in CASES:
        yield name, before, git(root, "diff", "-M", *options, tree_of(root, before), tree_of(root, after)), after


def quoted(text, indent="     "):
    signs = {"\n": "\\n", "\t": "\\t", '"': '\\"', "\\": "\\\\"}
    parts = [""]
    for sign in text:
        add = signs.get(sign, sign)
        if len(parts[-1]) + len(add) > ROOM:
            parts.append("")
        parts[-1] += add
    return ("\n" + indent).join(f'"{part}"' for part in parts)


def files_text(files):
    rows = [f"{{{quoted(path.lstrip('+'))}, TREEROWS_{'EXECUTABLE' if path[0] == '+' else 'PLAIN'},\n      {quoted(text, '      ')}}}"
            for path, text in sorted(files.items(), key=lambda row: row[0].lstrip("+"))]
    return "{" + ",\n      ".join(rows) + "}"


def main():
    root = os.path.join(sys.argv[1], "shwrite-tree")
    os.makedirs(root)
    lines = ['#include "lib/ds/shwrite/tests/shwrite_git.h"\n', "const shwrite_git_row shwrite_git_rows[] = {"]
    for name, before, patch, after in patches(root):
        lines.append(f"    {{{quoted(name)},\n     {files_text(before)},\n     {quoted(patch)},\n     {files_text(after)}}},")
    lines += ["};\n", "const size_t shwrite_git_row_count = sizeof shwrite_git_rows / sizeof shwrite_git_rows[0];\n"]
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "shwrite_git.c"), "w", encoding="ascii") as out:
        out.write("\n".join(lines))
    shutil.rmtree(root)


if __name__ == "__main__":
    main()
