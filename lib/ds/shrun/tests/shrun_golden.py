"""Writes shrun_golden.c, command lines and what bash says about them on an invented tree (LC_ALL=C), into the
folder of this script.
The tree is made in the folder that is named, and removed again.

    python3 -I -B shrun_golden.py FOLDER

`cat` takes one file after the other. The words `count`, `upper`, `first` and `fail` are functions here and small C
functions in the kit. Messages of the shell itself lose their beginning (`bash: line 1: `). A changed file stands as PATH=TEXT, a deleted one as PATH-."""
import os
import re
import resource
import shutil
import signal
import subprocess
import sys

LARGEST_FILE = 1 << 20

TREE = {"a.txt": "one\ntwo\nthree\n", "b.txt": "bee\n", "lib-a/one.c": "int first;\n", "lib/.hidden.c": "hidden\n", "lib/deep/two.c": "int two;\n",
        "lib/deep/two.h": "two\n", "lib/one.c": "int one;\n", "no_end": "last", "with space": "space\n", "x1": "1\n", "x2": "2\n"}
FUNCTIONS = (
    'cat(){ [ $# = 0 ] && { command cat; return; }; local r=0 name; for name in "$@"; do command cat "$name" || r=1; done; return $r; }\n'
    'count(){ wc -l; }\n'
    'upper(){ LC_ALL=C tr a-z A-Z; }\n'
    'first(){ head -n 1; }\n'
    'fail(){ echo "$@" >&2; return 3; }\n'
)
COMMANDS = [
    "echo one two", "echo 'a  b' \"c\"d e\\ f ''", "true", "false", "", "# a remark", "cat a.txt | upper | first", "cat a.txt | false",
    "false | true", "false | echo $?", "fail x | count", "! true", "! false | false", "true && echo yes", "false && echo no",
    "false || echo yes", "false && echo a || echo b; echo $?", "true || echo a && echo b", "fail x; echo $?", "false; true; echo $?",
    "for f in lib/*.c; do echo \"$f\"; cat \"$f\"; done", "for f in a b c; do echo $f; done | count", "for f in; do echo x; done; echo $?",
    "for f in x1 x2; do for g in 1 2; do echo $f$g; done; done", "for f in *; do echo $f; done > out; cat out",
    "for f in a b; do false; done; echo $?", "false; for f in a; do echo $?; done", "if true; then echo a; else echo b; fi",
    "if false; then echo a; fi; echo $?", "if cat nope 2>/dev/null; then echo there; else echo missing; fi",
    "if false; then echo a; else fail b; fi", "A=1; echo $A \"$A\" '$A' ${A}b", "A='a  b'; echo $A \"$A\" x${A}y",
    "A=; echo x $A y \"$A\" z", "A='*.txt'; echo $A \"$A\"", "A=1; (A=2; echo $A); echo $A", "A=1; echo x | A=2; echo $A",
    "A=1; A=$A$A; A=$A$A; echo $A", "A=1 | true; true && A=3; echo $A", "false; A=$?; echo $A $?", "echo *.txt", "echo *.none",
    "echo lib*/*.c", "echo */", "echo lib/*/*", "echo '*'.txt \\*.txt \"*\"", "echo x[0-9] x[!1] [ab].txt x[2-9]*", "echo ./*.txt /tree/x?",
    "echo lib/.h*", "echo {a,b}{1,2} x{a,{b,c}}y {b,a}.txt {*.txt,x?}", "echo a{,b}", "echo new > n; cat n",
    "echo a > n; echo b >> n; cat n", "echo a >> a.txt", "> empty", "echo x > a.txt > n", "cat a.txt > a.txt", "echo a > nope/n; echo $?",
    "echo a > lib; echo $?", "echo a > a.txt/n", "cat < nope && echo no; echo $?", "count < a.txt", "< a.txt", "> n && echo made",
    "fail x 2> e; cat e", "fail x 2>&1 | upper", "fail x 2>&1 > n | upper", "fail x > n 2>&1; cat n", "echo a >&2 | count",
    "(echo a; fail b) 2>&1 | upper", "(echo a; fail b) > n 2> e", "fail x 2>/dev/null; echo $?", "cat <<E\none\ntwo\nE",
    "A=1; cat <<E | upper\n$A a ${A}b '*'\nE", "cat <<'E'\n$A\nE", "cat <<E > n\ntext\nE\ncat n", "rm x1; echo x*", "rm x1 x2; echo x*",
    "echo a > n; rm n", "rm a.txt; echo b > a.txt", "rm nope || echo no", "(echo a; echo b) | (first; echo c)", "(false); echo $?",
    "( (echo a) ) | cat", "echo a |\n\nupper\necho b", "echo no_end | cat; cat no_end | upper; echo",
    "for f in 1 2; do echo $f > n; done; cat n", "for f in 1 2; do echo $f >> n; done; cat n",
    "for f in *.txt; do if cat $f | false; then echo a; else echo \"$f\" | upper; fi; done", "LC_ALL=C echo a",
    "echo a b | cat | cat | cat | upper", "cat 'with space'", "for f in with*; do cat \"$f\"; cat $f; done",
    "A=0; A=1 > nope/x; echo $A $?", "A=x; A=y > $A; echo $A", "A=0; > nope/x A=1; echo $A $?",
    "A=0; A=1 >> nope/x; echo $A $?", "A=0; (A=1 > nope/x); echo $A $?", "A=0; (A=1 > nope/x; echo $A); echo $A $?",
    "A=0; for f in a; do A=1 > nope/x; echo $A; done; echo $A $?", "A=0; A=1 > nope/x | cat; echo $A $?",
    "A=0; A=1 >> x1; echo $A $?",
]


def small_files():
    resource.setrlimit(resource.RLIMIT_FSIZE, (LARGEST_FILE, LARGEST_FILE))


def whole_group(words, folder):
    """A command may read what it writes and never end: files stay small, and after the time limit all that it started is ended."""
    program = subprocess.Popen(words, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, cwd=folder,
                               env={"PATH": "/usr/bin:/bin", "LC_ALL": "C"}, start_new_session=True, preexec_fn=small_files)
    try:
        out, err = program.communicate(timeout=10)
        return subprocess.CompletedProcess(words, program.returncode, out, err)
    finally:
        try:
            os.killpg(program.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        program.wait()


def run(folder, command):
    os.mkdir(folder)
    for path, text in TREE.items():
        os.makedirs(os.path.dirname(os.path.join(folder, path)), exist_ok=True)
        with open(os.path.join(folder, path), "w", encoding="ascii") as stream:
            stream.write(text)
    text = FUNCTIONS + command.replace("/tree", folder) + "\n"
    done = whole_group(["bash", "--noprofile", "--norc", "-c", text], folder)
    after = {}
    for top, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(top, name)
            with open(path, encoding="ascii") as stream:
                after[os.path.relpath(path, folder)] = stream.read()
    shutil.rmtree(folder)
    changes = [f"{path}={after[path]}" if path in after else f"{path}-" for path in sorted(set(TREE) | set(after)) if TREE.get(path) != after.get(path)]
    errors = re.sub(r"(?m)^bash: (?:line \d+: )?", "", done.stderr.decode()).replace(folder, "/tree")
    return done.returncode, done.stdout.decode().replace(folder, "/tree"), errors, "|".join(changes)


def text_of(text):
    return '"' + "".join({"\n": "\\n", '"': '\\"', "\\": "\\\\", "?": "\\?"}.get(sign, sign) for sign in text) + '"'


def main(folder):
    here = os.path.dirname(os.path.abspath(__file__))
    made = os.path.join(os.path.abspath(folder), "shrun_golden_made")
    out = '#include "lib/ds/shrun/tests/shrun_golden.h"\n\nconst shrun_golden_file shrun_golden_files[] = {\n'
    for path in sorted(TREE):
        out += f"    {{{text_of(path)}, {text_of(TREE[path])}}},\n"
    out += "};\n\nconst size_t shrun_golden_file_count = sizeof shrun_golden_files / sizeof shrun_golden_files[0];\n\n"
    out += "const shrun_golden_row shrun_golden_rows[] = {\n"
    for command in COMMANDS:
        code, output, errors, changes = run(made, command)
        out += f"    {{{text_of(command)},\n     {code}, {text_of(output)}, {text_of(errors)}, {text_of(changes)}}},\n"
    out += "};\n\nconst size_t shrun_golden_row_count = sizeof shrun_golden_rows / sizeof shrun_golden_rows[0];\n"
    with open(os.path.join(here, "shrun_golden.c"), "w", encoding="ascii", newline="\n") as stream:
        stream.write(out)
    print(f"{len(COMMANDS)} rows")


if __name__ == "__main__":
    main(sys.argv[1])
