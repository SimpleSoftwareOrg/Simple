"""known.py [--root DIR] check [--before FILE] | rows FILE | list [--versions FILE]: which checks are protected, and which part of the tree a path belongs to.

check reads known.tsv, stage.tsv, corners.tsv and gone.tsv and names each wrong line; --before compares corners.tsv with an older one.
rows names every check in lines of tools/checkrows that no line of known.tsv covers.
list prints the present stage, each corner, how many checks may go at once, and one line for each check; --versions takes the version of each check from a file.
Exit 0: good. Exit 1: check found something. Exit 2: usage, or something cannot be read; nothing is printed then.
"""

import ast
import datetime
import hashlib
import pathlib
import re
import subprocess
import sys

PROJECT = "simple"
CHECKS = "tools/checks"
KNOWN, STAGE, CORNERS = f"{CHECKS}/known.tsv", f"{CHECKS}/stage.tsv", f"{CHECKS}/corners.tsv"
GONE = f"{CHECKS}/gone.tsv"
PROOFS = f"{CHECKS}/proofs"
WHOLE_TREE = "."
GROUPS = ("security", "memory", "lost_data", "secrets", "sandbox", "old_logs", "way_back", "incident")
TARGET_KINDS = ("test", "random", "stored", "lock", "border", "end_to_end")
CHECK_KINDS = ("gate", "house")
STATES = ("trial", "always", "removed")
STAGES = ("record", "repair", "add", "switch")
TEST_RULES = ("c_test", "c_fuzz")
OUTSIDE = (".git", ".buckd", "buck-out", "cache", "gate")
MOST_CORNERS, MOST_NAME_BYTES, RECORD_DAYS, GONE_DAYS = 200, 160, 30, 14


class InputError(Exception):
    """Something this program needs cannot be read."""


def read_text(path):
    try:
        return path.read_text(encoding="utf-8")
    except (OSError, UnicodeDecodeError) as error:
        raise InputError(f"{path}: cannot be read ({type(error).__name__})") from error


def table_lines(text):
    """(line number, fields) of each line that is not empty and no comment."""
    rows = enumerate(text.splitlines(), 1)
    return [(number, line.split("\t")) for number, line in rows if line.strip() and not line.startswith("#")]


class Line:
    def __init__(self, number, fields):
        self.number = number
        self.name, self.kind, self.group, self.state, self.proof, self.guards = fields

    def is_pattern(self):
        return "*" in self.name

    def covers(self, name):
        if name.startswith("check:") != self.name.startswith("check:"):
            return False
        return re.fullmatch(".*".join(re.escape(part) for part in self.name.split("*")), name) is not None

    def weight(self):
        """An exact name before every pattern, then the pattern with more letters, then the first."""
        return (not self.is_pattern(), len(self.name.replace("*", "")), -self.number)


def known_lines(root):
    lines, wrong = [], []
    for number, fields in table_lines(read_text(root / KNOWN)):
        if len(fields) == 6:
            lines.append(Line(number, fields))
        else:
            wrong.append(f"{KNOWN}:{number}: {len(fields)} columns, 6 are needed")
    return lines, wrong


def folders(root):
    """The folders below root, without what does not belong to this repository."""
    try:
        return sorted(path for path in root.iterdir() if path.is_dir() and not path.is_symlink() and path.name != "__pycache__")
    except OSError as error:
        raise InputError(f"{root}: cannot be read ({type(error).__name__})") from error


def own_folders(root):
    return [path for path in folders(root) if path.name not in OUTSIDE]


def target_names(text, package):
    """Names of the test targets of one BUCK file, as package:name."""
    names = []
    for node in ast.walk(ast.parse(text)):
        if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and node.func.id in TEST_RULES:
            words = {word.arg: word.value for word in node.keywords}
            if not isinstance(words.get("name"), ast.Constant):
                raise InputError(f"{package}/BUCK:{node.lineno}: a test without a plain name")
            names.append(f"{package}:{words['name'].value}")
    return names


def tests_of(root):
    names = []
    for top in own_folders(root):
        for path in sorted(top.rglob("BUCK")):
            package = path.parent.relative_to(root).as_posix()
            try:
                names += target_names(read_text(path), package)
            except SyntaxError as error:
                raise InputError(f"{package}/BUCK:{error.lineno}: cannot be read") from error
    return names


def gate_checks(root):
    return ["check:" + name for name in read_text(root / "gate/gate/order.txt").split()]


def house_check_exists(root, name):
    """The script is there and wave5-check.sh calls it, with the word behind the first '-' when the name has one."""
    stem, _, word = name.removeprefix("check:").partition("-")
    calls = [line for line in read_text(root / "tools/wave5-check.sh").splitlines() if not line.startswith("#")]
    for script in (stem + ".py", stem + ".sh"):
        called = [line for line in calls if f"/{script}" in line and (not word or word in line.split())]
        if called and (root / "tools" / script).is_file():
            return True
    return False


def words_wrong(line):
    if line.kind not in TARGET_KINDS + CHECK_KINDS:
        yield f"unknown kind '{line.kind}'"
    if line.group not in GROUPS + ("none",):
        yield f"unknown group '{line.group}'"
    if line.state not in STATES:
        yield f"unknown state '{line.state}'"
    if not line.guards.strip():
        yield "says not what it guards"
    if (line.kind in CHECK_KINDS) != line.name.startswith("check:"):
        yield f"the name does not fit the kind '{line.kind}'"


def removal_wrong(line):
    if line.state != "removed":
        if line.proof != "-":
            yield "a proof belongs only to 'removed'"
        return
    if not re.fullmatch("[0-9a-f]{64}", line.proof):
        yield "'removed' without the SHA-256 of a proof"
    if line.is_pattern():
        yield "'removed' needs one exact name, no pattern"


def proof_wrong(root, line):
    """The table behind a digest lies beside the list, so that everybody can open it."""
    if line.state != "removed" or not re.fullmatch("[0-9a-f]{64}", line.proof):
        return
    path = root / PROOFS / f"{line.proof}.tsv"
    if not path.is_file():
        yield f"its proof is not there: {PROOFS}/{line.proof}.tsv"
    elif hashlib.sha256(path.read_bytes()).hexdigest() != line.proof:
        yield "the file of its proof has another SHA-256"


def exists(root, line, tests, gate):
    if line.state == "removed":
        return True
    if line.kind == "house":
        return house_check_exists(root, line.name)
    return any(line.covers(name) for name in (gate if line.kind == "gate" else tests))


def known_wrong(root, tests, gate):
    lines, wrong = known_lines(root)
    seen = set()
    for line in lines:
        found = list(words_wrong(line)) + list(removal_wrong(line)) + list(proof_wrong(root, line))
        if line.name in seen:
            found.append("this name has a line already")
        seen.add(line.name)
        if not exists(root, line, tests, gate):
            found.append(f"'{line.name}' names nothing that exists")
        wrong += [f"{KNOWN}:{line.number}: {text}" for text in found]
    return wrong


def number_of(name):
    return hashlib.sha256(f"{PROJECT}:{name}".encode()).hexdigest()[:16]


def by_number(name):
    """The number as a reader compares it, smallest byte first: not the order of its digits."""
    return int.from_bytes(bytes.fromhex(number_of(name)), "little")


def check_names(lines, tests, gate):
    """The name of each check that has a line in 'list', once."""
    return set(tests + gate + [line.name for line in lines if line.kind == "house" or line.state == "removed"])


def names_wrong(names):
    for name in sorted(names):
        if len(name.encode()) > MOST_NAME_BYTES:
            yield f"'{name}': {len(name.encode())} bytes, at most {MOST_NAME_BYTES} are allowed"
        if number_of(name) == "0" * 16:
            yield f"'{name}': its number is 0, and that means no check"


def day_of(text):
    try:
        return datetime.date.fromisoformat(text) if re.fullmatch("[0-9]{4}-[0-9]{2}-[0-9]{2}", text) else None
    except ValueError:
        return None


def stage_wrong(root):
    rows, wrong, before = table_lines(read_text(root / STAGE)), [], None
    if not 1 <= len(rows) <= len(STAGES):
        return [f"{STAGE}: one to four stages are needed, not {len(rows)}"]
    for (number, fields), stage in zip(rows, STAGES):
        day = day_of(fields[1]) if len(fields) == 2 else None
        if fields[0] != stage:
            wrong.append(f"{STAGE}:{number}: '{stage}' must stand here")
        elif day is None:
            wrong.append(f"{STAGE}:{number}: a stage and the day it began (YYYY-MM-DD) are needed")
        elif before and (day - before).days < (RECORD_DAYS if stage == "repair" else 0):
            wrong.append(f"{STAGE}:{number}: '{stage}' began too early")
        before = day
    return wrong


def has_two_parts(path):
    parts = path.split("/")
    return len(parts) == 2 and all(part not in ("", ".", "..") for part in parts)


def corner_rows(text, name):
    """{number: (path, state, line number)} and what is wrong with single lines."""
    rows, wrong = {}, []
    for place, (number, fields) in enumerate(table_lines(text), 1):
        if len(fields) != 3 or fields[0] != str(place) or fields[2] not in ("here", "gone"):
            wrong.append(f"{name}:{number}: number {place}, a path, and 'here' or 'gone' are needed")
        elif (fields[1] == WHOLE_TREE) != (place == 1):
            wrong.append(f"{name}:{number}: number 1 is '{WHOLE_TREE}', the whole tree, and no other number has this path")
        elif place > 1 and not has_two_parts(fields[1]):
            wrong.append(f"{name}:{number}: '{fields[1]}' is no path of two parts")
        elif fields[1] in [row[0] for row in rows.values()]:
            wrong.append(f"{name}:{number}: '{fields[1]}' has a number already")
        else:
            rows[place] = (fields[1], fields[2], number)
    return rows, wrong


def corners_wrong(root, before):
    rows, wrong = corner_rows(read_text(root / CORNERS), CORNERS)
    there = [WHOLE_TREE] + [path.relative_to(root).as_posix() for top in own_folders(root) for path in folders(top)]
    if len(rows) > MOST_CORNERS:
        wrong.append(f"{CORNERS}: {len(rows)} corners, at most {MOST_CORNERS} are allowed")
    for path, state, number in rows.values():
        if (path in there) != (state == "here"):
            wrong.append(f"{CORNERS}:{number}: '{path}' is {'not there' if state == 'here' else 'there again'}")
    listed = [row[0] for row in rows.values()]
    wrong += [f"{CORNERS}: '{path}' has no number" for path in there if path not in listed]
    if before is not None:
        old, broken = corner_rows(read_text(before), str(before))
        if broken:
            raise InputError(broken[0])
        wrong += [f"{CORNERS}: number {number} was '{row[0]}' before" for number, row in old.items() if rows.get(number, ("",))[0] != row[0]]
    return wrong


def today():
    return datetime.datetime.now(datetime.timezone.utc).date()


def gone_line(root):
    """(line number, how many, day) of the only line of gone.tsv or None, and what is wrong."""
    rows, wrong = table_lines(read_text(root / GONE)), []
    if len(rows) > 1:
        return None, [f"{GONE}: at most one line is allowed, not {len(rows)}"]
    for number, fields in rows:
        if len(fields) == 2 and re.fullmatch("[1-9][0-9]{0,8}", fields[0]) and day_of(fields[1]):
            return (number, *fields), []
        wrong.append(f"{GONE}:{number}: a whole number above 0 and the day it was written (YYYY-MM-DD) are needed")
    return None, wrong


def is_old(day):
    return (today() - day_of(day)).days > GONE_DAYS


def print_gone_note(gone):
    """An old line is no fault, else the main line would turn red by itself."""
    if gone and is_old(gone[2]):
        print(f"{GONE}:{gone[0]}: a note: this line is older than {GONE_DAYS} days and counts no more, take it out")


def check(root, before=None):
    tests, gate = tests_of(root), gate_checks(root)
    names = check_names(known_lines(root)[0], tests, gate)
    gone, gone_wrong = gone_line(root)
    wrong = known_wrong(root, tests, gate) + list(names_wrong(names)) + stage_wrong(root) + corners_wrong(root, before) + gone_wrong
    for text in wrong:
        print(text)
    if wrong:
        return 1
    print_gone_note(gone)
    print(f"known.py: {len(known_lines(root)[0])} lines, {len(tests)} tests, {len(gate)} checks of the gate: good")
    return 0


def judged(lines, name):
    """(line that speaks for this check or None, its group)."""
    covering = [line for line in lines if line.covers(name)]
    if not covering:
        return None, "unknown"
    protected = [line.group for line in covering if line.group != "none"]
    return max(covering, key=Line.weight), protected[0] if protected else "none"


def good_lines(root):
    lines, wrong = known_lines(root)
    wrong += [text for line in lines for text in [*words_wrong(line), *removal_wrong(line)]]
    if wrong:
        raise InputError(f"{KNOWN} is not good, 'known.py check' says where")
    return lines


def rows(root, path):
    lines, names = good_lines(root), []
    for number, line in enumerate(read_text(path).splitlines(), 1):
        fields = line.split("\t")
        if fields[0] != "check":
            continue
        if len(fields) < 2 or not fields[1]:
            raise InputError(f"{path}:{number}: a check without a name")
        names.append(fields[1])
    for name in sorted(set(names)):
        line, group = judged(lines, name)
        if line is None:
            print(f"{number_of(name)}\t{name}\t{group}")
    return 0


def git(root, *words):
    done = subprocess.run(["git", "-C", str(root), *words], capture_output=True, text=True)
    if done.returncode != 0:
        raise InputError("git: " + (done.stderr.strip().splitlines() or ["failed"])[0])
    return done.stdout


def commits(root, path):
    """{line number of a table: the first 16 digits of the commit that brought it to the main line, or -}."""
    if git(root, "rev-parse", "--is-shallow-repository").strip() != "false":
        raise InputError("git: this copy has no whole history")
    found = {}
    for line in git(root, "blame", "--first-parent", "--line-porcelain", "--", path).splitlines():
        head = re.match("([0-9a-f]{40,64}) [0-9]+ ([0-9]+)", line)
        if head:
            found[int(head[2])] = "-" if set(head[1]) == {"0"} else head[1][:16]
    return found


def versions_of(path):
    """{name: first 16 digits of its version} from lines with a name, a tab and 64 digits."""
    found = {}
    for number, line in enumerate(read_text(path).splitlines(), 1):
        name, _, version = line.partition("\t")
        if name in found or not re.fullmatch("[0-9a-f]{64}", version):
            raise InputError(f"{path}:{number}: a name and the 64 digits of its version are needed, each name once")
        found[name] = version[:16]
    return found


def version_of(name, line, versions):
    if versions is None:
        return "-"
    if name not in versions and not (line and line.state == "removed"):
        raise InputError(f"no version of '{name}'")
    return versions.get(name, "-")


def table_heads(root):
    """The present stage, then each corner by its number, then how many checks may go at once."""
    corners, wrong = corner_rows(read_text(root / CORNERS), CORNERS)
    gone, gone_wrong = gone_line(root)
    wrong += stage_wrong(root) + gone_wrong
    if wrong:
        raise InputError(wrong[0])
    number, (stage, day) = table_lines(read_text(root / STAGE))[-1]
    heads = [["stage", stage, day, commits(root, STAGE)[number]]]
    heads += [["corner", str(place), path, state] for place, (path, state, _) in corners.items()]
    if gone:
        heads.append(["gone", gone[1], gone[2], commits(root, GONE)[gone[0]]])
    return heads


def print_list(root, versions=None):
    lines, brought, printed = good_lines(root), commits(root, KNOWN), table_heads(root)
    for name in sorted(check_names(lines, tests_of(root), gate_checks(root)), key=by_number):
        line, group = judged(lines, name)
        said = [line.kind, line.state, line.proof, brought[line.number]] if line else ["-", "always", "-", "-"]
        printed.append(["check", number_of(name), name, group, *said, version_of(name, line, versions)])
    for fields in printed:
        print("\t".join(fields))
    return 0


def main(words):
    root = pathlib.Path(__file__).resolve().parents[2]
    if words[:1] == ["--root"] and len(words) > 1:
        root, words = pathlib.Path(words[1]).resolve(), words[2:]
    if words == ["check"]:
        return check(root)
    if len(words) == 3 and words[:2] == ["check", "--before"]:
        return check(root, pathlib.Path(words[2]))
    if len(words) == 2 and words[0] == "rows":
        return rows(root, pathlib.Path(words[1]))
    if words == ["list"]:
        return print_list(root)
    if len(words) == 3 and words[:2] == ["list", "--versions"]:
        return print_list(root, versions_of(pathlib.Path(words[2])))
    raise InputError("usage: known.py [--root DIR] check [--before FILE] | rows FILE | list [--versions FILE]")


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except (InputError, OSError) as error:
        print(f"known.py: {error}", file=sys.stderr)
        sys.exit(2)
