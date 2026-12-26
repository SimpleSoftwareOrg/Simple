"""outside.py [--root DIR] check [--quiet] | found | repin: what stands in this tree and is not ours, compared with outside.toml.

check compares both ways: found and in no row, in a row and gone, another version or digest; and it reads every row for its fields.
found prints what is there: way, name, version, digest and the files that say so.
repin writes the version and digest of things that already have a row anew into outside.toml.
Exit 0: good. Exit 1: check found something, one line each. Exit 2: usage, or something cannot be read or changed.
"""

import ast
import collections
import hashlib
import json
import os
import pathlib
import re
import sys
import tomllib
import urllib.parse

LIST = "tools/outside/outside.toml"
NONE = "-"
OWN_OUTPUT = (".git", ".buckd", "buck-out", "__pycache__")
OWN_CACHE = "cache"
OWN_FILES = ("BUCK", "README.md")
FOREIGN_FOLDERS = ("third_party", "third-party", "thirdparty", "3rdparty", "vendor", "vendored", "external", "extern", "node_modules")
LICENCE_FILE = re.compile(r"(?i)([\w+.-]*[-_.])?((un)?licen[cs]es?|copying|copyright|notice|ofl)([-_.][\w+.-]*)?")
LICENCE_FOLDERS = ("licenses", "licences")
CODE_ENDINGS = (".c", ".h", ".py", ".sh", ".js", ".json", ".toml", ".bzl", ".lock")
MANIFEST = re.compile(r"requirements[\w.-]*\.(txt|in)|package(-lock)?\.json|npm-shrinkwrap\.json|yarn\.lock|pnpm-lock\.yaml|pyproject\.toml|setup\.(py|cfg)|"
                      r"Pipfile(\.lock)?|(poetry|uv)\.lock|environment\.ya?ml|Cargo\.(toml|lock)|go\.(mod|sum)|Gemfile(\.lock)?|composer\.(json|lock)|"
                      r"pom\.xml|build\.gradle(\.kts)?|pubspec\.(yaml|lock)|conanfile\.(txt|py)|vcpkg\.json")
DIGEST = re.compile(r"[0-9a-f]{64}|[0-9a-f]{40}")
IMAGE = re.compile(r"(?P<name>[^\s:@]+(?::[0-9]+/[^\s:@]+)?)(?::(?P<tag>[^\s@]+))?(?:@sha256:(?P<digest>[0-9a-f]{64}))?")
ENDINGS = "ai|app|bg|cloud|co|com|dev|eu|io|me|net|org"
HOST = re.compile(rf'"((?:[a-z0-9-]+\.)+(?:{ENDINGS}))"')
HOST_LINE = re.compile(rf"(?m)^(?:GET|HEAD|POST|PUT|PATCH|DELETE) ((?:[a-z0-9-]+\.)+(?:{ENDINGS})) /")
PYTHON_PIN = re.compile(r"(?<![\w.$-])([A-Za-z][\w.-]*)(?:\[[\w,. -]*\])?==([0-9][\w.]*)")
IMAGE_BY_DIGEST = re.compile(r"(?<![\w./:@-])([a-z0-9][\w./:-]*@sha256:[0-9a-f]{64})(?![0-9a-f])")
SYNTAX = re.compile(r"(?i)\A(?:#.*\n)*?#[ \t]*syntax[ \t]*=[ \t]*(\S+)")
HEREDOC = re.compile(r"(?<!<)<<-?[ \t]*([\"']?)([A-Za-z_]\w*)\1")
REDIRECT = re.compile(r"(?:(?<!\S)[0-9]+|&)?(?:>>?|<{1,3})\s*&?[^\s<>]*")
ACTION = re.compile(r"(?m)(?:^|[\s{,])uses:[ \t]*[\"']?(?!docker://)([^\s\"'@#,}]+)@([^\s\"'#,}]+)[\"']?(?:[ \t]*#[ \t]*(\S+))?")
STEP_IMAGE = re.compile(r"(?m)(?:^|[\s{,])(?:uses:[ \t]*[\"']?docker://|(?:image|container):[ \t]*[\"']?(?:docker://)?)([^\s\"'#,{}]+)")
INSTALLERS = ("apt", "apt-get", "aptitude", "apk", "dnf", "microdnf", "yum", "zypper", "pip", "pip3", "pipx", "uv", "npm", "yarn", "pnpm", "gem", "cargo", "go")
INSTALL_WORDS = ("install", "download", "add")
SHORT_WORDS = {"npm": "i", "pnpm": "i", "go": "get"}
OPTIONS_WITH_VALUE = ("-o", "--snapshot", "-t", "-r")
OF_DEBIAN = ("base", "debian", "kernel")
FIELDS = ("name", "for", "kind", "licence", "pins", "where", "instead", "leave", "watch")
COPIED = ("folder", "file", "manifest", "archive", "submodule", "python", "program")
KINDS = {"library": COPIED, "build tool": (*COPIED, "action"), "image program": ("image", "package", "archive", "manifest"),
         "service": ("host", "runner", "provider")}


class InputError(Exception):
    """Something this program needs cannot be read."""


Thing = collections.namedtuple("Thing", "way name version digest")


class Tree:
    """All files of the repository and of its submodules, each with its path from the root."""

    def __init__(self, root):
        self.root, self.found = root, collections.defaultdict(set)
        self.submodules = re.findall(r"(?m)^\s*path\s*=\s*(\S+)\s*$", self.text(".gitmodules")) if (root / ".gitmodules").is_file() else []
        self.caches = {OWN_CACHE, *(f"{path}/{OWN_CACHE}" for path in self.submodules)}
        self.files = self.walk("")
        for path in self.submodules:
            inside = self.walk(path)
            if not inside:
                raise InputError(f"{path}: the submodule is empty, fetch it first")
            self.files += inside
        self.files.sort()

    def walk(self, start):
        paths = []
        for folder, inner, names in os.walk(self.root / start, onerror=self.unreadable):
            here = os.path.relpath(folder, self.root)
            here = "" if here == "." else here + "/"
            inner[:] = [name for name in inner if name not in OWN_OUTPUT and here + name not in self.caches.union(self.submodules)]
            paths += [here + name for name in names]
        return paths

    def unreadable(self, error):
        raise InputError(f"{error.filename}: cannot be read ({type(error).__name__})")

    def text(self, path):
        try:
            return (self.root / path).read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError) as error:
            raise InputError(f"{path}: cannot be read ({type(error).__name__})") from error

    def add(self, place, way, name, version=NONE, digest=NONE):
        self.found[Thing(way, name, version or NONE, digest or NONE)].add(place)

    def add_whole(self, way, path):
        """A file that is itself the thing: its digest is the one of its bytes."""
        self.add(path, way, path, NONE, hashlib.sha256((self.root / path).read_bytes()).hexdigest())


def folder_of(path):
    return path.rpartition("/")[0]


def beside(path, name):
    return f"{folder_of(path)}/{name}".lstrip("/")


def name_of(path):
    return path.rpartition("/")[2]


def is_test(path):
    return any(part in ("test", "tests") for part in path.split("/")[:-1])


# ---- code from elsewhere that lies in the tree

def foreign_part(path):
    """The project of this file, a folder or the file alone, when it lies directly below a folder for code of others, else None."""
    parts = path.split("/")
    for place, part in enumerate(parts[:-1]):
        if part.lower() in FOREIGN_FOLDERS:
            return "/".join(parts[:place + 2])
    return None


def licensed_folder(path):
    """The folder for which this file is the licence, else None."""
    folder = folder_of(path)
    if path.endswith(CODE_ENDINGS):
        return None
    if name_of(folder).lower() in LICENCE_FOLDERS:
        return folder_of(folder)
    return folder if LICENCE_FILE.fullmatch(name_of(path)) else None


def content_digest(tree, folder):
    """One digest over all files that came with the code: not our BUCK files, README and tests."""
    lines = []
    for path in tree.files:
        inner = path[len(folder) + 1:]
        if path.startswith(folder + "/") and inner.split("/")[0] not in (*OWN_FILES, "tests"):
            lines.append(f"{hashlib.sha256((tree.root / path).read_bytes()).hexdigest()} {inner}\n")
    return hashlib.sha256("".join(lines).encode()).hexdigest()


def find_folders(tree):
    """Folders and single files below third_party and its like, and every other folder that brings a licence of its own."""
    folders = set()
    for path in tree.files:
        part, licensed = foreign_part(path), licensed_folder(path)
        if part == path:
            if name_of(path) not in OWN_FILES:
                tree.add_whole("file", path)
        elif part:
            folders.add(part)
        elif licensed and licensed not in tree.submodules:
            folders.add(licensed)
    for folder in folders:
        fetched = folder + "/BUCK" in tree.files and any(archives_in(tree, folder + "/BUCK"))
        tree.add(folder, "folder", folder, NONE, NONE if fetched else content_digest(tree, folder))


def find_manifests(tree):
    """Files in which a package manager is told what to fetch. Each is one thing: another name or version in it is another digest."""
    for path in tree.files:
        if MANIFEST.fullmatch(name_of(path)) and not foreign_part(path):
            tree.add_whole("manifest", path)


def find_submodules(tree):
    for path in tree.submodules:
        tree.add(".gitmodules", "submodule", path)


# ---- archives and programs that a build file fetches

def words_of(call):
    return {word.arg: word.value.value for word in call.keywords if word.arg and isinstance(word.value, ast.Constant)}


def addresses(node, words, field=""):
    """(words of the nearest call, name of its argument, address) of each plain address in a build file."""
    if isinstance(node, ast.Call) and node.keywords:
        words = words_of(node)
    if isinstance(node, ast.keyword):
        field = node.arg or ""
    if isinstance(node, ast.Constant) and isinstance(node.value, str) and re.match("https?://", node.value):
        yield words, field, node.value
    for inner in ast.iter_child_nodes(node):
        yield from addresses(inner, words, field)


def version_in(address):
    numbers = re.search(r"[0-9]+(\.[0-9]+)+", urllib.parse.unquote(address).rpartition("/")[2])
    return numbers.group() if numbers else NONE


def archives_in(tree, path):
    try:
        parsed = ast.parse(tree.text(path))
    except SyntaxError as error:
        raise InputError(f"{path}:{error.lineno}: cannot be read") from error
    for words, field, address in addresses(parsed, {}):
        part = re.sub("_?urls?$", "", field)
        name = words.get("name") or address.partition("://")[2]
        yield f"{name}:{part}" if part else name, version_in(address), words.get(f"{part}_sha256" if part else "sha256")


def find_archives(tree):
    for path in tree.files:
        if path.endswith((".bzl", "/BUCK")) or path == "BUCK":
            for name, version, digest in archives_in(tree, path):
                tree.add(path, "archive", name, version, digest)


def find_programs(tree):
    """A file NAME.version that holds nothing but a digest pins the program NAME."""
    for path in tree.files:
        if path.endswith(".version"):
            text = tree.text(path).strip()
            digest = text if DIGEST.fullmatch(text) else NONE
            tree.add(path, "program", name_of(path).removesuffix(".version"), NONE if digest == text else "".join(text.split()), digest)


def find_python(tree):
    for path in tree.files:
        if path.endswith((".py", ".sh")) and not is_test(path):
            for name, version in PYTHON_PIN.findall(tree.text(path)):
                tree.add(path, "python", name, version)


# ---- images

def is_image_file(path):
    name = name_of(path)
    return name in ("Dockerfile", "Containerfile") or name.startswith("Dockerfile.") or name.endswith(".Dockerfile")


def add_image(tree, path, text):
    parts = IMAGE.fullmatch(text)
    if parts:
        tree.add(path, "image", parts["name"], parts["tag"], parts["digest"])
    else:
        tree.add(path, "image", text)


def instructions(text):
    """(word, rest, lines of its here-documents) of each instruction of a Dockerfile, its lines joined."""
    lines = [line for line in text.splitlines() if not line.lstrip().startswith("#")]
    lines = re.sub(r"\\[ \t]*\n", " ", "\n".join(lines)).splitlines()
    while lines:
        word, _, rest = lines.pop(0).strip().removeprefix("ONBUILD ").strip().partition(" ")
        body = []
        for _, end in HEREDOC.findall(rest):
            ends = [place for place, line in enumerate(lines) if line.strip() == end]
            if ends:
                body += lines[:ends[0]]
                del lines[:ends[0] + 1]
        if word:
            yield word.upper(), rest.strip(), body


def flags_of(rest):
    return re.match(r"(?:--\S+\s+)*", rest).group()


def shell_text(rest):
    """What a RUN runs: its text without the flags, and the words of the form RUN ["program", "word"] with blanks between."""
    text = rest[len(flags_of(rest)):]
    try:
        words = json.loads(text)
    except ValueError:
        return text
    return " ".join(map(str, words)) if isinstance(words, list) else text


def packages_in(command):
    """(name, version) of each package that one shell command installs."""
    words = REDIRECT.sub(" ", re.sub(r"[()`\"']", " ", command)).split()
    programs = [name_of(word) for word in words if name_of(word) in INSTALLERS]
    if not programs:
        return
    known = (*INSTALL_WORDS, *(SHORT_WORDS[program] for program in programs if program in SHORT_WORDS))
    start = next((place for place, word in enumerate(words) if word in known), len(words))
    before = ""
    for word in words[start + 1:]:
        if not word.startswith("-") and before not in OPTIONS_WITH_VALUE:
            name, _, version = word.partition("=")
            yield name, version.lstrip("=")
        before = word


def pinned_beside(tree, path):
    """The lines `base IMAGE` and `snapshot DAY` of a versions.txt beside a Dockerfile."""
    name = beside(path, "versions.txt")
    lines = [line.split() for line in tree.text(name).splitlines()] if name in tree.files else []
    return {words[0]: words[1] for words in lines if len(words) == 2 and words[0] in ("base", "snapshot")}


def add_addresses(tree, path, text):
    for address in re.findall(r"https?://[^\s\"']+", text):
        tree.add(path, "archive", address, version_in(address))


def run_step(tree, path, text, snapshot):
    for command in re.split(r"&&|\|\||[;|\n]", text):
        for name, version in packages_in(command):
            tree.add(path, "package", name, version or snapshot)
        add_addresses(tree, path, command)


def filled(text, values):
    """The text with the values that ARG gives by itself; a name without one stays as it is."""
    return re.sub(r"\$\{?(\w+)(?::-([^}]*))?\}?", lambda part: values.get(part[1]) or part[2] or part[0], text)


def images_taken(word, rest, pinned):
    """(images that this instruction starts from or takes files from, the name of the stage it begins)."""
    if word == "FROM":
        image, _, stage = re.sub(r"(?i)\s+as\s+", " ", rest[len(flags_of(rest)):]).partition(" ")
        return [pinned["base"] if "$" in image and "base" in pinned else image], stage.strip()
    if word in ("COPY", "RUN"):
        return re.findall(r"--from=(\S+)|--mount=(?:\S*,)?from=([^,\s]+)", flags_of(rest)), None
    return [], None


def read_image_file(tree, path):
    pinned, stages, values = pinned_beside(tree, path), {"scratch"}, {}
    text = tree.text(path)
    for image in SYNTAX.findall(text):
        add_image(tree, path, image)
    for word, rest, body in instructions(text):
        images, stage = images_taken(word, rest, pinned)
        for image in ("".join(image) for image in images):
            if image not in stages and not image.isdigit():
                add_image(tree, path, filled(image, values))
        stages.add(stage)
        if word in ("RUN", "ADD"):
            run_step(tree, path, "\n".join([shell_text(rest), *body]), pinned.get("snapshot"))
        if word in ("ARG", "ENV"):
            add_addresses(tree, path, rest)
        if word == "ARG":
            values.update((name, value.strip("\"'")) for name, value in re.findall(r"(\w+)=(\S+)", rest))
        for name, version in re.findall(r"(\w+_VERSION)[= ](\S+)", rest) if word in ("ENV", "ARG") else ():
            tree.add(path, "package", name, version)


def find_images(tree):
    for path in tree.files:
        if is_image_file(path):
            read_image_file(tree, path)
        elif path.endswith((".c", ".h", ".py", ".sh")) and not is_test(path):
            for image in IMAGE_BY_DIGEST.findall(tree.text(path)):
                add_image(tree, path, image)


def read_package_list(tree, path):
    """Asked for by name, or not from Debian: a thing of its own. What those need: one thing with one digest over all."""
    asked = beside(path, "packages.txt")
    wanted = tree.text(asked).split("\n") if asked in tree.files else []
    others = []
    for number, line in enumerate(tree.text(path).splitlines(), 1):
        words = line.split()
        if not words or line.startswith("#") or words[0] in ("snapshot", "base") and len(words) == 2:
            continue
        if len(words) != 7 or not DIGEST.fullmatch(words[5]):
            raise InputError(f"{path}:{number}: a source, name, version, machine, size, SHA-256 and address are needed")
        if words[1] in wanted or words[0] not in OF_DEBIAN:
            tree.add(path, "package", words[1], words[2], words[5])
        else:
            others.append(f"{words[1]} {words[2]} {words[5]}\n")
    if others:
        tree.add(path, "package", path, f"{len(others)}-packages", hashlib.sha256("".join(sorted(others)).encode()).hexdigest())


def find_package_lists(tree):
    for path in tree.files:
        if name_of(path) == "versions.txt":
            read_package_list(tree, path)


# ---- services

def find_actions(tree):
    for path in tree.files:
        if not re.fullmatch(r"\.github/workflows/[^/]+\.ya?ml|(?:.*/)?action\.ya?ml", path):
            continue
        text = "\n".join(line for line in tree.text(path).splitlines() if not line.lstrip().startswith("#"))
        for name, at, version in ACTION.findall(text):
            digest = at if DIGEST.fullmatch(at) else NONE
            tree.add(path, "action", name, version if digest == at else at, digest)
        for image in STEP_IMAGE.findall(text):
            if not is_image_file(image):
                add_image(tree, path, image)
        for label in re.findall(r"(?m)^\s*runs-on:\s*([^#\n]+)", text):
            tree.add(path, "runner", "".join(label.split()))


def find_hosts(tree):
    for path in tree.files:
        pattern = HOST if path.endswith((".c", ".h")) else HOST_LINE if path.endswith(".txt") else None
        if pattern and not is_test(path) and path.split("/")[0] not in tree.submodules:
            for host in pattern.findall(tree.text(path)):
                tree.add(path, "host", host)


def find_providers(tree):
    """The model services that OpenCode's settings allow."""
    for path in tree.files:
        if name_of(path) == "opencode.json":
            try:
                rules = json.loads(tree.text(path)).get("policies", [])
                allowed = [rule["resource"] for rule in rules if (rule["action"], rule["effect"]) == ("provider.use", "allow")]
            except (ValueError, KeyError, TypeError, AttributeError) as error:
                raise InputError(f"{path}: cannot be read ({type(error).__name__})") from error
            for name in allowed:
                tree.add(path, "provider", name)


def look(root):
    tree = Tree(root)
    for find in (find_folders, find_manifests, find_submodules, find_archives, find_programs, find_python, find_images, find_package_lists, find_actions,
                 find_hosts, find_providers):
        find(tree)
    return tree


# ---- the list

def read_list(root):
    """(text, rows of things from outside, rows of our own things). No list is an empty one: then everything found is in no row."""
    path = root / LIST
    if not path.is_file():
        return "", [], []
    try:
        text = path.read_text(encoding="utf-8")
        parsed = tomllib.loads(text)
    except (tomllib.TOMLDecodeError, UnicodeDecodeError) as error:
        raise InputError(f"{LIST}: {error}") from error
    rows, ours = parsed.pop("outside", []), parsed.pop("ours", [])
    if parsed or not all(isinstance(part, list) and all(isinstance(row, dict) for row in part) for part in (rows, ours)):
        raise InputError(f"{LIST}: only the tables [[outside]] and [[ours]] are known")
    return text, rows, ours


def is_text(value):
    return isinstance(value, str) and value.strip() not in ("", NONE)


def is_texts(value):
    return isinstance(value, list) and value != [] and all(map(is_text, value))


def pin_wrong(pin):
    words = pin.split(" ")
    if len(words) != 3 or not all(words) or not (words[2] == NONE or DIGEST.fullmatch(words[2])):
        yield f"the pin '{pin}' is not a name, a version and a digest, with '{NONE}' for what the tree does not say"


def fields_wrong(row, fields):
    for field in fields:
        good = is_texts if field in ("pins", "where") else is_text
        if not good(row.get(field)):
            yield f"'{field}' is missing or empty"
    for field in sorted(set(row) - set(fields)):
        yield f"'{field}' has no place here"


def row_wrong(row):
    service = row.get("kind") == "service"
    yield from fields_wrong(row, FIELDS + ("limit",) if service else FIELDS)
    if is_text(row.get("kind")) and row["kind"] not in KINDS:
        yield f"unknown kind '{row['kind']}'"
    for pin in pins_of(row):
        yield from pin_wrong(pin)


def pins_of(row):
    return row["pins"] if is_texts(row.get("pins")) else []


def places_wrong(root, row):
    for place in row["where"] if is_texts(row.get("where")) else []:
        if place.startswith("/") or ".." in place.split("/") or not (root / place).exists():
            yield f"'{place}' is not in the tree"


def twice(values):
    return [value for value, count in collections.Counter(values).items() if count > 1]


def rows_wrong(root, rows, ours):
    wrong = []
    for row in rows:
        texts = [*row_wrong(row), *places_wrong(root, row)]
        wrong += [f"row {LIST}: '{row.get('name', '?')}': {text}" for text in texts]
    for row in ours:
        wrong += [f"row {LIST}: ours '{row.get('name', '?')}': {text}" for text in fields_wrong(row, ("name", "why"))]
    names = [row["name"] for row in rows if is_text(row.get("name"))]
    pins = [pin for row in rows for pin in pins_of(row)]
    owned = [row["name"] for row in ours if is_text(row.get("name"))]
    both = set(owned) & {pin.split(" ")[0] for pin in pins}
    return wrong + [f"row {LIST}: '{value}' stands there twice" for value in twice(names) + twice(pins) + twice(owned) + sorted(both)]


def compare(found, rows, ours):
    """What is there and in no row, what has a row and is gone, and what has another version, digest or kind."""
    kinds = {pin: str(row.get("kind")) for row in rows for pin in pins_of(row)}
    listed = {pin.split(" ")[0] for pin in kinds}
    owned = {str(row.get("name")) for row in ours}
    there = {" ".join(thing[1:]): thing for thing in found}
    names = {thing.name for thing in found}
    wrong = []
    for pin, thing in there.items():
        place = min(found[thing])
        if thing.name not in listed | owned:
            wrong.append(f"unlisted {place}: {thing.way} '{pin}' stands in no row")
        elif thing.name in listed and pin not in kinds:
            said = ", ".join(sorted(f"'{other}'" for other in kinds if other.split(" ")[0] == thing.name))
            wrong.append(f"changed {place}: '{pin}' is there, the list says {said}")
        elif kinds.get(pin) in KINDS and thing.way not in KINDS[kinds[pin]]:
            wrong.append(f"row {LIST}: '{thing.name}' is no {kinds[pin]}, it was found as {thing.way}")
    gone = [pin for pin in kinds if pin not in there and (pin.split(" ")[0] not in names or not unlisted_pins(pin, there, kinds))]
    gone += [name for name in owned if name not in names]
    return sorted(wrong) + sorted(f"gone {LIST}: '{name}' has a row and is not in the tree" for name in gone)


def unlisted_pins(pin, there, kinds):
    """Pins of the same name that are in the tree and in no row: the thing changed, so the old pin is not reported as gone too."""
    return [other for other in there if other.split(" ")[0] == pin.split(" ")[0] and other not in kinds]


def check(root, quiet):
    tree = look(root)
    _, rows, ours = read_list(root)
    wrong = rows_wrong(root, rows, ours) + compare(tree.found, rows, ours)
    for text in wrong:
        print(text)
    if wrong:
        return 1
    if not quiet:
        kinds = collections.Counter(row["kind"] for row in rows)
        print(f"outside: {len(tree.found)} things found, {len(rows)} rows, {len(ours)} of our own: " + ", ".join(f"{kinds[kind]} {kind}" for kind in KINDS))
    return 0


def print_found(root):
    for thing, places in sorted(look(root).found.items()):
        print("\t".join([*thing, " ".join(sorted(places))]))
    return 0


def repin(root):
    """Writes a new version and digest only where one old pin and one new one of the same name stand against each other."""
    tree = look(root)
    text, rows, _ = read_list(root)
    listed = [pin for row in rows for pin in pins_of(row)]
    there = {" ".join(thing[1:]) for thing in tree.found}
    changed = 0
    for name in sorted({pin.split(" ")[0] for pin in listed}):
        old = [pin for pin in listed if pin.split(" ")[0] == name and pin not in there]
        new = [pin for pin in there if pin.split(" ")[0] == name and pin not in listed]
        if len(old) == len(new) == 1:
            if text.count(f'"{old[0]}"') != 1:
                raise InputError(f"{LIST}: '{old[0]}' does not stand there once in double quotes")
            text = text.replace(f'"{old[0]}"', f'"{new[0]}"')
            changed += 1
            print(f"{old[0]} -> {new[0].partition(' ')[2]}")
    if changed:
        (root / LIST).write_text(text, encoding="utf-8")
    print(f"outside: {changed} pins written anew; look at the change, then run check")
    return 0


def main(words):
    root = pathlib.Path(__file__).resolve().parents[2]
    if words[:1] == ["--root"] and len(words) > 1:
        root, words = pathlib.Path(words[1]).resolve(), words[2:]
    if words in (["check"], ["check", "--quiet"]):
        return check(root, len(words) == 2)
    if words == ["found"]:
        return print_found(root)
    if words == ["repin"]:
        return repin(root)
    raise InputError("usage: outside.py [--root DIR] check [--quiet] | found | repin")


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except (InputError, OSError) as error:
        print(f"outside.py: {error}", file=sys.stderr)
        sys.exit(2)
