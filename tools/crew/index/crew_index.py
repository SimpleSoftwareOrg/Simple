"""crew_index.py ROOT FOLDER...: a map of the repository for the brief of an agent, at most 8 KiB. `--missing ROOT` lists modules without a sentence.

Exit 0: printed. Exit 1: usage. Exit 2: ROOT has none of the folders of TOPS.
"""

import os
import re
import sys

TOPS = ("lib", "systems", "apps", "tools")
LIBRARY = "lib"
SYSTEMS = "systems"
LIBRARY_ORDER = ("base", "fmt", "ds", "view", "rt", "drv", "io", "mod", "sim", "edge", "draw")
SKIPPED = ("src", "tests", "buck-out")
BUILD_FILE = "BUCK"
READ_ME = "README.md"
MOST_BYTES = 8192
NEAR_BYTES = 3072
SYSTEM_BYTES = 1536
LAST_LINE_BYTES = 160
TEXT_BYTES = 56
FEWEST_WORDS = 4
NEEDS = re.compile(r'"//([A-Za-z0-9_./-]+):')
SENTENCE_END = re.compile(r"(?<![. (][A-Za-z])[.!?](?=\s+[^a-z\s]|$)")
LINK = re.compile(r"\[([^\]]*)\]\([^)]*\)")
NOT_A_SENTENCE = ("|", "- ", "* ", "```", "<", "!", ">", "1. ")


def read_text(root, folder, name):
    """The text of one file, or nothing when it is not there or only a link."""
    path = os.path.join(root, folder, name)
    if os.path.islink(path) or not os.path.isfile(path):
        return ""
    with open(path, encoding="utf-8", errors="replace") as file:
        return file.read()


def folders_below(root, folder, listing):
    """Every folder below ROOT/folder with its file names; hidden folders, SKIPPED ones and links are left out."""
    waiting = [folder]
    while waiting:
        here = waiting.pop()
        names = listing(os.path.join(root, here))
        yield here, names
        for name in names:
            path = os.path.join(root, here, name)
            wanted = name.isprintable() and not name.startswith(".") and name not in SKIPPED
            if wanted and os.path.isdir(path) and not os.path.islink(path):
                waiting.append(here + "/" + name)


def modules_of(root, listing=os.listdir):
    """{module: {modules its build file names}} in the order of the names; a module has a build file or a README."""
    found = {}
    for top in TOPS:
        if not os.path.isdir(os.path.join(root, top)):
            continue
        for folder, names in folders_below(root, top, listing):
            if folder != top and (BUILD_FILE in names or READ_ME in names):
                found[folder] = set(NEEDS.findall(read_text(root, folder, BUILD_FILE))) - {folder}
    return dict(sorted(found.items()))


def first_sentence(text):
    """The first sentence below the title, or nothing when a table, a list, code or less than FEWEST_WORDS words stand there."""
    lines = [line.strip() for line in text.splitlines()]
    start = 0
    while start < len(lines) and (not lines[start] or lines[start].startswith("#")):
        start += 1
    end = start
    while end < len(lines) and lines[end] and not lines[end].startswith(NOT_A_SENTENCE + ("#",)):
        end += 1
    words = LINK.sub(r"\1", " ".join(lines[start:end]))
    words = " ".join("".join(sign if sign.isprintable() else " " for sign in words).split())
    stop = SENTENCE_END.search(words)
    words = (words[: stop.start()] if stop else words.rstrip(":")).replace("`", "").replace("**", "")
    return words if len(words.split()) >= FEWEST_WORDS else ""


def cut_at_word(text, most):
    if len(text.encode()) <= most:
        return text
    kept = ""
    for word in text.split():
        longer = kept + " " + word if kept else word
        if len(longer.encode()) + len(" ...") > most:
            break
        kept = longer
    return kept.rstrip(",;:") + " ..." if kept else ""


def sentence_of(root, module):
    return first_sentence(read_text(root, module, READ_ME))


def line_of(root, module):
    text = cut_at_word(sentence_of(root, module), TEXT_BYTES)
    return module + (": " + text if text else "") + "\n"


def is_below(path, folder):
    return path == folder or path.startswith(folder + "/")


def owned_by(modules, folders):
    """The modules of the task: those in or below its folders, and the nearest one above each folder."""
    own = {module for module in modules for folder in folders if is_below(module, folder)}
    for folder in folders:
        above = [module for module in modules if is_below(folder, module)]
        own |= {max(above, key=len)} if above else set()
    return own


def near(modules, own):
    """First the task's own modules, then what they use, then what uses them; each group by name."""
    used = {need for module in own for need in modules[module] if need in modules} - own
    users = {module for module, needs in modules.items() if needs & own} - own - used
    return sorted(own) + sorted(used) + sorted(users)


def library_place(folders):
    """The key for the order of the library: tiers of the task first, then LIBRARY_ORDER, then the others by name."""
    tiers = {folder.split("/")[1] for folder in folders if folder.startswith(LIBRARY + "/")}

    def place(module):
        tier = module.split("/")[1]
        number = LIBRARY_ORDER.index(tier) if tier in LIBRARY_ORDER else len(LIBRARY_ORDER)
        return (tier not in tiers, number, tier, module)

    return place


def that_fit(lines, most):
    """The first lines that together have at most MOST bytes; a line that does not fit ends it."""
    size = 0
    for count, line in enumerate(lines):
        size += len(line.encode())
        if size > most:
            return lines[:count]
    return lines


def last_line(count):
    return "%d more are not listed. Look in %s/ and %s/, each folder has a %s.\n" % (count, LIBRARY, SYSTEMS, READ_ME)


def map_text(root, folders, listing=os.listdir):
    modules = modules_of(root, listing)
    close = near(modules, owned_by(modules, folders))
    first = that_fit([line_of(root, module) for module in close], NEAR_BYTES)
    shown = set(close[: len(first)])
    others = sorted({"/".join(module.split("/")[:2]) for module in modules if module.startswith(SYSTEMS + "/")})
    others = [name for name in others if name not in shown and not any(is_below(folder, name) for folder in folders)]
    last = that_fit([line_of(root, name) for name in others], SYSTEM_BYTES)
    library = [module for module in modules if module.startswith(LIBRARY + "/") and module not in shown]
    library.sort(key=library_place(folders))
    room = MOST_BYTES - LAST_LINE_BYTES - len("".join(first + last).encode())
    middle = that_fit([line_of(root, module) for module in library], room)
    listed = set(close) | set(library) | set(others)
    left = len(listed) - len(first) - len(middle) - len(last)
    return "".join(first + middle + last) + (last_line(left) if left else "")


def missing_text(root, listing=os.listdir):
    return "".join(module + "\n" for module in modules_of(root, listing) if not sentence_of(root, module))


def main(arguments, out):
    only_missing = arguments[:1] == ["--missing"]
    rest = arguments[1:] if only_missing else arguments
    if not rest or (only_missing and len(rest) != 1) or (not only_missing and len(rest) < 2):
        sys.stderr.write(__doc__)
        return 1
    root, folders = rest[0], [os.path.normpath(folder) for folder in rest[1:]]
    if any(folder.startswith(("/", "..")) or folder == "." for folder in folders):
        sys.stderr.write("a folder is named from the root of the checkout\n")
        return 1
    if not any(os.path.isdir(os.path.join(root, top)) for top in TOPS):
        sys.stderr.write("no module folder below " + root + "\n")
        return 2
    out.write(missing_text(root) if only_missing else map_text(root, folders))
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    sys.exit(main(sys.argv[1:], sys.stdout))
