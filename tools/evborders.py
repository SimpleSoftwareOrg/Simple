#!/usr/bin/env python3
"""Border check of plan/wave5/runtime.md section 7.4, driven by tools/evscopes.toml.

Exit 0: everything named in the summary line was checked and nothing was found.
Exit 1: findings, one line each: `<finding> <file>:<line>: <detail>`.
Exit 2: a scope file, BUCK file or source the check cannot read or understand. It never passes.
"""

import argparse
import ast
import collections
import os
import re
import sys
import tomllib

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import evlock  # noqa: E402
from evlock import Finding, InputError  # noqa: E402

SCOPE_FILE = "tools/evscopes.toml"
BUCK_ROOTS = ("systems", "apps", "lib/mod", "lib/drv", "lib/edge", "lib/view", "lib/rt")
LISTS = ("module_may_use", "test_may_use", "driver_may_use", "edge_may_use", "view_may_use", "runtime_may_use")
LIBRARY_KINDS = {"driver": ("lib/drv", "driver_may_use"), "edge": ("lib/edge", "edge_may_use"),
                 "view": ("lib/view", "view_may_use"), "runtime": ("lib/rt", "runtime_may_use")}
LIBRARY_TIERS = {"drv": "driver", "edge": "edge", "view": "view", "rt": "runtime"}
MODULE_LINES = 2000
MODULE_KINDS = {"module", "shared", "generic"}
CATALOG_KINDS = {"catalog", "foreign", "library-catalog"}
RULES = {"c_library", "c_test", "c_fuzz", "c_embed", "c_binary", "c_shared", "c_perf", "c_mutants"}
TEST_RULES = {"c_test", "c_fuzz", "c_perf", "c_mutants"}
LABEL_LISTS = ("deps", "exported_deps", "tests", "perf")
RUNTIME_KINDS = {"EV_KIND_STARTED", "EV_KIND_STEP_REFUSED"}
WORD = r"[a-z][a-z0-9_]*"
LIST_ENTRY = re.compile(r"lib(?:/(?:[a-z0-9_]+|\*))*")
APART_TEST = "tools/measure/apart/tests/measure_apart_test.c"
WIRING_TEST = re.compile(r"tests/[a-z0-9_]+_wiring_test\.c")
ACTS_MODULE = "lib/mod/acts"
RAW_CALL = re.compile(r"\bev_reserve\s*\(|\bev_view_state\s*\(|\bout\s*->|\bview\s*->")
SLOT_CONSTANT = re.compile(r"\b(\w+)\s*=\s*EV_SCOPE_SLOT\s*\*\s*EV_SCOPE_KINDS\s*\+\s*\d+")
COMMENT_OR_LITERAL = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|/\*.*?\*/|//[^\n]*', re.S)
INCLUDE_LINE = re.compile(r'\s*#\s*include\s+(?:<[\w./]+>|"[\w./]+")\s*')
NOT_PLAIN = re.compile(r"[^\n\t -~]|%:|\?\?|\\[ \t]*$", re.M)
STRING = re.compile(r'"(?:\\.|[^"\\\n])*"')
CONTRACT = "lib/rt/evcontract/evcontract.h"
NOT_OURS = {".git", "buck-out", "cache", "gate", "third_party", "tools/tests/fixtures"}
# A directive once spliced lines are joined, with white space and comments between its words, and what may stand before it on its line.
GAP = rb"(?:[^!-~]|/\*.*?\*/)*+"
DIRECTIVE = re.compile(rb"#(?=" + GAP + rb"(define|include|import|pragma)" + GAP + rb"([!-~]*))", re.S)
LINE_START = re.compile(rb"(?:.*(?:\r|\*/))?[^!-~]*", re.S)
HEADER = re.compile(rb'include (?:\\|["<](?!(?:' + "|".join(sorted(NOT_OURS)).encode() + rb')/)(?:[\w+-][\w.+-]*/)*[\w+-][\w.+-]*\.h[">])')
LOOSE_SPLICE = re.compile(rb"\\[^!-~\n]*(?:[^!-~\n]\n|\r)")

Scopes = collections.namedtuple("Scopes", "applications systems lists legacy names")
Application = collections.namedtuple("Application", "name root systems")
Place = collections.namedtuple("Place", "kind system subsystem")
Target = collections.namedtuple("Target", "package name rule deps srcs src line kit")


def expect_table(value, allowed, required, where):
    if not isinstance(value, dict):
        raise InputError(f"{SCOPE_FILE}: {where} must be a table")
    unknown, missing = set(value) - set(allowed), set(required) - set(value)
    if unknown or missing:
        raise InputError(f"{SCOPE_FILE}: {where}: unknown keys {sorted(unknown)}, missing keys {sorted(missing)}")
    return value


def string_list(value, pattern, where):
    if not isinstance(value, list) or not all(isinstance(item, str) and pattern.fullmatch(item) for item in value):
        raise InputError(f"{SCOPE_FILE}: {where} must be a list of paths of the form {pattern.pattern}")
    return value


def application_of(value):
    table = expect_table(value, ("name", "root", "systems"), ("name", "root", "systems"), "[[application]]")
    if not isinstance(table["name"], str) or table["root"] != "apps/" + str(table["name"]) or \
            not re.fullmatch(WORD, table["name"]):
        raise InputError(f"{SCOPE_FILE}: an application needs a name and the root apps/<name>")
    if not isinstance(table["systems"], list):
        raise InputError(f"{SCOPE_FILE}: application {table['name']} systems must be a list")
    return Application(table["name"], table["root"], [evlock.system_entry(value)[0] for value in table["systems"]])


def legacy_roots(data, roots):
    table = expect_table(data.get("legacy", {"roots": []}), ("roots",), ("roots",), "[legacy]")
    legacy = string_list(table["roots"], re.compile(f"(?:systems|apps|lib/rt)/{WORD}"), "[legacy] roots")
    if set(legacy) & set(roots):
        raise InputError(f"{SCOPE_FILE}: a legacy root is also a declared system or application")
    return legacy


def load_scopes(root):
    text = evlock.ascii_text(evlock.read_bytes(os.path.join(root, SCOPE_FILE)), SCOPE_FILE)
    try:
        data = tomllib.loads(text)
    except tomllib.TOMLDecodeError as error:
        raise InputError(f"{SCOPE_FILE}: {error}") from error
    expect_table(data, ("application", "libraries", "legacy", "limits"), ("application", "libraries"), "the file")
    if not isinstance(data["application"], list):
        raise InputError(f"{SCOPE_FILE}: 'application' must be an array of tables")
    applications = [application_of(value) for value in data["application"]]
    libraries = expect_table(data["libraries"], LISTS, LISTS, "[libraries]")
    lists = {name: string_list(libraries[name], LIST_ENTRY, name) for name in LISTS}
    systems = {system for application in applications for system in application.systems}
    roots = systems | {application.root for application in applications}
    names = evlock.system_names(data["application"])
    return Scopes(applications, systems, lists, legacy_roots(data, roots), names)


def system_name(scopes, word):
    """The name the scope file gives the system root systems/<word>; the word itself for a root it does not list."""
    return scopes.names.get(f"systems/{word}", word)


def under(path, root):
    return path == root or path.startswith(root + "/")


HELPERS = frozenset()
SHARED_HELPERS = frozenset()
SHARED_REFUSALS = {}
IMPURE_ROOTS = ("lib/rt", "lib/drv", "lib/edge", "lib/mod", "lib/view")


def system_place(parts):
    system = parts[1] if len(parts) > 1 else None
    if len(parts) == 4 and "/".join(parts) in HELPERS:
        return Place("helper", system, parts[2])
    if len(parts) == 3 and parts[2] in ("foreign", "system"):
        return Place(parts[2], system, None)
    if len(parts) == 4 and parts[2] == "system":
        return Place("system-tests", system, None)
    if len(parts) == 4 and parts[2] == "shared" and "/".join(parts) in SHARED_HELPERS:
        return Place("shared-helper", system, "shared")
    if len(parts) == 4 and parts[2] == "shared":
        return Place("shared", system, "shared")
    if len(parts) == 4 and parts[2] not in ("foreign", "system"):
        return Place("catalog" if parts[3] == "catalog" else "module", system, parts[2])
    return Place("unknown", system, None)


def library_place(parts):
    """lib/drv/**, lib/edge/**, lib/view/** and lib/rt/<M>/** by their tier; lib/mod/<L> and lib/mod/<L>/<M> are generic
    modules (ruling AM1), lib/mod/<L>/catalog a library catalog; the tier directory itself is no package."""
    if parts[1] == "mod" and len(parts) == 3:
        return Place("generic", None, None)
    if parts[1] == "mod" and len(parts) == 4 and parts[3] == "catalog":
        return Place("library-catalog", None, None)
    if parts[1] == "mod" and len(parts) == 4:
        return Place("generic", None, None)
    if parts[1] in LIBRARY_TIERS and len(parts) > 2:
        return Place(LIBRARY_TIERS[parts[1]], None, None)
    return Place("unknown" if parts[1] == "mod" or len(parts) == 2 else "library", None, None)


def place_of(package):
    """The path kind of a package by its shape alone (section 7.4, ruling G8)."""
    parts = package.split("/")
    if parts[0] == "systems":
        return system_place(parts)
    if parts[0] == "apps" and len(parts) > 1:
        return Place("composition", None, None)
    if parts[0] == "lib" and len(parts) > 1:
        return library_place(parts)
    return Place("unknown", None, None)


def declared(package, scopes):
    """A package's place when it lies in a declared root and has a known shape; None when it has no scope."""
    place = place_of(package)
    if place.kind == "unknown":
        return None
    if package.startswith("systems/") and "/".join(package.split("/")[:2]) not in scopes.systems:
        return None
    if package.startswith("apps/") and "/".join(package.split("/")[:2]) not in \
            {application.root for application in scopes.applications}:
        return None
    return place


def label_package(label, package, where):
    if label.startswith(":"):
        return package
    if label.startswith(("gate//", "root//")):
        return None
    for cell in ("//", "simple//"):
        if label.startswith(cell) and re.fullmatch(r"[a-z0-9_]+(?:/[a-z0-9_]+)*(?::[\w.+-]+)?", label[len(cell):]):
            return label[len(cell):].split(":")[0]
    raise InputError(f"{where}: dependency label '{label}' not understood")


def list_value(node, constants, where, key):
    """A list of strings: a literal list, a list assigned earlier in the same file, or a sum of those."""
    if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Add):
        return list_value(node.left, constants, where, key) + list_value(node.right, constants, where, key)
    if isinstance(node, ast.Name) and node.id in constants:
        return constants[node.id]
    if isinstance(node, ast.List) and all(isinstance(item, ast.Constant) and isinstance(item.value, str)
                                          for item in node.elts):
        return [item.value for item in node.elts]
    raise InputError(f"{where}: '{key}' must be a literal list of strings, a list assigned earlier in the file, "
                     f"or a sum of those")


def literal_string(node, where, key):
    if not isinstance(node, ast.Constant) or not isinstance(node.value, str):
        raise InputError(f"{where}: '{key}' must be a literal string")
    return node.value


def is_test(target):
    """A test target, or a test kit, which may depend on what a test target may (the lead's test-kit ruling)."""
    return target.rule in TEST_RULES or target.kit


def test_kit(call, keywords, constants, where):
    """A c_library whose sources and headers, at least one, all lie under its package's tests/ directory. One file
    outside tests/, or a list this tool cannot read (glob), makes it a product library."""
    if call.func.id != "c_library":
        return False
    try:
        files = [path for key in ("srcs", "headers") if key in keywords
                 for path in list_value(keywords[key], constants, where, key)]
    except InputError:
        return False
    return bool(files) and all(path.startswith("tests/") and ".." not in path.split("/") for path in files)


def gate_allowed(label, testing, kind):
    """A test target may use the gate cell; a library of another kind its third-party code (mbedTLS, revision 5)."""
    return testing or (kind in LIBRARY_KINDS and label.startswith("gate//third_party/"))


def labels_of(keywords, constants, where, testing, kind):
    labels = [label for key in LABEL_LISTS if key in keywords
              for label in list_value(keywords[key], constants, where, key)]
    if "module" in keywords:
        labels.append(literal_string(keywords["module"], where, "module"))
    for label in labels:
        if label.startswith(("gate//", "root//")) and not gate_allowed(label, testing, kind):
            raise InputError(f"{where}: '{label}': only a test target may depend on the gate cell, and a "
                             f"library its gate//third_party code")
    return labels


def sources_of(keywords, constants, where):
    """The listed sources, or None when they are computed (glob); only the wiring test reads them."""
    try:
        return list_value(keywords["srcs"], constants, where, "srcs") if "srcs" in keywords else None
    except InputError:
        return None


def target_of(call, package, path, constants):
    where = f"{path}:{call.lineno}"
    if call.func.id not in RULES or call.args:
        raise InputError(f"{where}: rule '{call.func.id}' or its positional arguments not understood")
    keywords = {keyword.arg: keyword.value for keyword in call.keywords}
    if None in keywords:
        raise InputError(f"{where}: '**' arguments not understood")
    kit = test_kit(call, keywords, constants, where)
    labels = labels_of(keywords, constants, where, kit or call.func.id in TEST_RULES, place_of(package).kind)
    src = keywords["src"].value if isinstance(keywords.get("src"), ast.Constant) else None
    deps = [(label, label_package(label, package, where)) for label in labels]
    return Target(package, literal_string(keywords.get("name"), where, "name"), call.func.id, deps,
                  sources_of(keywords, constants, where), src, call.lineno, kit)


def assign(statement, constants, path):
    """`NAME = <list of strings>` at the top of a BUCK file; a name is assigned once, before its use."""
    targets = statement.targets
    if len(targets) != 1 or not isinstance(targets[0], ast.Name) or targets[0].id in constants:
        raise InputError(f"{path}:{statement.lineno}: only one assignment of a new name per statement is understood")
    constants[targets[0].id] = list_value(statement.value, constants, f"{path}:{statement.lineno}", targets[0].id)


def parse_buck(root, package):
    path = f"{package}/BUCK"
    text = evlock.ascii_text(evlock.read_bytes(os.path.join(root, path)), path)
    try:
        module = ast.parse(text, filename=path)
    except SyntaxError as error:
        raise InputError(f"{path}:{error.lineno}: does not parse as Starlark") from error
    targets, constants = [], {}
    for statement in module.body:
        if isinstance(statement, ast.Assign):
            assign(statement, constants, path)
            continue
        call = statement.value if isinstance(statement, ast.Expr) else None
        if not isinstance(call, ast.Call) or not isinstance(call.func, ast.Name):
            raise InputError(f"{path}:{statement.lineno}: only load(), rule calls and list assignments are understood")
        if call.func.id != "load":
            targets.append(target_of(call, package, path, constants))
    return targets


EV_MODULE_WORD = re.compile(r"\bev_module\b")


def is_helper(root, package):
    """Ruling BU1: a package systems/<system>/<subsystem>/<name> with its header <name>.h and no src/<name>_glue.c, whose own sources (src/ and the
    headers beside BUCK; tests/ and nested packages are not read) never name the type ev_module outside comments and
    literals. The word test is textual and cheap: a descriptor in any other file of the package keeps it a module."""
    parts = package.split("/")
    if len(parts) != 4 or parts[0] != "systems" or parts[2] in ("foreign", "system", "shared") or parts[3] == "catalog":
        return False
    name = parts[3]
    if not os.path.isfile(os.path.join(root, package, f"{name}.h")):
        return False
    if os.path.isfile(os.path.join(root, package, "src", f"{name}_glue.c")):
        return False
    for path in module_sources(root, package):
        text = evlock.ascii_text(evlock.read_bytes(os.path.join(root, path)), path)
        if EV_MODULE_WORD.search(COMMENT_OR_LITERAL.sub(" ", text)):
            return False
    return True


GLUE_NAME = re.compile(r"\w*_glue(?:_\w+)?\.c")


def shared_shape_refusal(root, package):
    """Ruling BU1a, the shape half: why systems/<system>/shared/<name> is no pure shared helper (a glue file in src/,
    a catalog directory or a *.lock file anywhere in the package, an ev_module named in its own sources), or None."""
    source = os.path.join(root, package, "src")
    if any(GLUE_NAME.fullmatch(name) for name in (os.listdir(source) if os.path.isdir(source) else [])):
        return "it has a glue file in src/"
    for directory, subdirectories, files in os.walk(os.path.join(root, package), onerror=evlock.walk_error):
        subdirectories.sort()
        if "catalog" in subdirectories or any(name.endswith(".lock") for name in files):
            return "it holds a catalog or a .lock file"
    for path in module_sources(root, package):
        text = evlock.ascii_text(evlock.read_bytes(os.path.join(root, path)), path)
        if EV_MODULE_WORD.search(COMMENT_OR_LITERAL.sub(" ", text)):
            return "it names ev_module"
    return None


def pure_dep(dep, system, helpers, scopes):
    """A dependency a pure shared helper may have: a lib/ library a module may use outside the runtime, driver, edge,
    generic-module and view tiers, or another pure shared helper of the same system."""
    if dep.startswith("lib/"):
        return allowed_by(dep, scopes.lists["module_may_use"]) and not any(under(dep, top) for top in IMPURE_ROOTS)
    return dep in helpers and dep.split("/")[1] == system


def impure_dep(package, targets, helpers, scopes):
    """The first dependency of a product target (not a test, not a test kit) a pure shared helper may not have."""
    for target in targets:
        for label, dep in ([] if is_test(target) else target.deps):
            if dep != package and (dep is None or not pure_dep(dep, package.split("/")[1], helpers, scopes)):
                return label
    return None


def shared_helpers(root, found, targets, scopes):
    """Ruling BU1a: the pure shared helpers, found by removing candidates until every remaining one depends only on
    pure lib/ libraries and on remaining helpers of its own system. Also the reason each other shared package is not
    one."""
    refusals = {package: shared_shape_refusal(root, package) for package in found
                if re.fullmatch(rf"systems/{WORD}/shared/{WORD}", package)}
    helpers = {package for package, reason in refusals.items() if reason is None}
    while True:
        impure = {package: impure_dep(package, targets[package], helpers, scopes) for package in sorted(helpers)}
        impure = {package: label for package, label in impure.items() if label is not None}
        if not impure:
            break
        helpers -= set(impure)
        refusals.update({package: f"it depends on {label}" for package, label in impure.items()})
    return frozenset(helpers), {package: reason for package, reason in refusals.items() if package not in helpers}


def packages(root, scopes):
    """Packages under the roots of section 7.4, and the number of legacy packages left unchecked."""
    found, legacy = [], 0
    for top in BUCK_ROOTS:
        if not os.path.isdir(os.path.join(root, top)):
            continue
        for directory, subdirectories, files in os.walk(os.path.join(root, top), onerror=evlock.walk_error):
            subdirectories.sort()
            package = os.path.relpath(directory, root)
            if any(under(package, legacy_root) for legacy_root in scopes.legacy):
                legacy += "BUCK" in files
            elif "BUCK" in files:
                found.append(package)
    return found, legacy


def allowed_by(path, entries):
    """A list entry allows its directory and everything under it; '*' matches exactly one path part."""
    parts = path.split("/")
    return any(len(parts) >= len(entry.split("/")) and
               all(want in ("*", got) for want, got in zip(entry.split("/"), parts)) for entry in entries)


def kind_rule(target, place, dep, scopes):
    """A driver, edge, view or runtime target uses its kind's list and its kind's root; a test target of it also
    test_may_use (revision 5)."""
    own_root, list_name = LIBRARY_KINDS[place.kind]
    names = [list_name] + (["test_may_use"] if is_test(target) else [])
    if under(dep, own_root) or any(allowed_by(dep, scopes.lists[name]) for name in names):
        return None
    return "library-reaches-outside", f"'{dep}' is outside {' and '.join(names)} and {own_root}"


def library_rule(target, place, dep, scopes):
    """module-reaches-host and library-reaches-outside: the lists bound direct deps (section 7.4)."""
    if place.kind in LIBRARY_KINDS:
        return kind_rule(target, place, dep, scopes)
    if place.kind not in MODULE_KINDS | CATALOG_KINDS | {"shared-helper"} or not dep.startswith("lib/"):
        return None
    lists = scopes.lists["module_may_use"] + (scopes.lists["test_may_use"] if is_test(target) else [])
    if allowed_by(dep, lists):
        return None
    return "module-reaches-host", f"'{dep}' is outside module_may_use" + (" and test_may_use" if
                                                                          is_test(target) else "")


def generic_rule(place, dep):
    if place.kind in ("generic", "library-catalog") and (dep.startswith("systems/") or dep.startswith("apps/")):
        return "generic-reaches-system", f"'{dep}' is under systems/ or apps/"
    return None


def test_rule(place, other, shown):
    """A module's test may reach modules of its own subsystem only (ruling G7)."""
    if other.kind in ("catalog", "foreign"):
        return None
    if other.kind == "system" or other.system != place.system:
        return "test-reaches-component", f"a {other.kind} of system '{shown}'"
    if other.kind == "module" and other.subsystem != place.subsystem:
        return "test-reaches-component", f"a module of subsystem '{other.subsystem}'"
    return None


def outside_helper_rule(target, dep, other):
    if other.kind == "helper" and not is_test(target):
        return "helper-used-outside", f"'{dep}' is a helper of {other.system}/{other.subsystem}, used outside its subsystem"
    return shared_helper_rule(target, dep, other)


def shared_helper_rule(target, dep, other):
    """Ruling BU1a: a pure shared helper serves the packages of its own system only."""
    if other.kind == "shared-helper" and not is_test(target):
        return "shared-helper-used-outside", f"'{dep}' is a shared helper of system {other.system}, used outside it"
    return None


def own_catalog(place, other):
    """Ruling BU1b: a helper may depend on the catalog of its own subsystem, for its types and constants."""
    return place.kind == "helper" and other == Place("catalog", place.system, place.subsystem)


def system_rule(target, place, dep, scopes):
    """Systems are compared by root, which the scope file maps one to one onto names; findings print the name."""
    if not dep.startswith("systems/"):
        return None
    other = place_of(dep)
    if place.system is None:
        return outside_helper_rule(target, dep, other)
    shown = system_name(scopes, other.system)
    if other.kind == "helper" and not is_test(target) and (place.system, place.subsystem) != (other.system, other.subsystem):
        return "helper-used-outside", f"'{dep}' is a helper of {other.system}/{other.subsystem}, used outside its subsystem"
    if other.system != place.system and shared_helper_rule(target, dep, other):
        return shared_helper_rule(target, dep, other)
    if place.kind == "helper" and not is_test(target) and other.kind in ("module", "catalog", "foreign", "system") and \
            not own_catalog(place, other):
        return "helper-depends-on-module", (f"'{dep}' is a {other.kind}, not a lib/ library, a shared module or the "
                                            f"catalog of its own subsystem")
    if place.kind in ("module", "shared", "helper", "shared-helper") and is_test(target):
        return test_rule(place, other, shown)
    if place.kind in ("module", "shared", "catalog", "foreign", "system", "system-tests", "helper", "shared-helper") and \
            other.system != place.system:
        if other.kind not in ("catalog", "foreign"):
            return "crosses-system", f"'{dep}' is a {other.kind} of system '{shown}'"
        return None
    if place.kind == "module" and other.kind == "module" and other.subsystem != place.subsystem:
        return "crosses-subsystem", f"'{dep}' is a module of subsystem '{other.subsystem}'"
    return None


def target_findings(target, place, scopes):
    findings = []
    for label, dep in target.deps:
        if dep is None or dep == target.package:
            continue
        for found in (library_rule(target, place, dep, scopes), generic_rule(place, dep),
                      system_rule(target, place, dep, scopes)):
            if found:
                findings.append(Finding(found[0], f"{target.package}/BUCK:{target.line}",
                                        f"{target.name} depends on {label}: {found[1]}"))
    return findings


def label_target(label, package):
    """The (package, name) a dependency label names, or None outside this repository's cell."""
    target_package = label_package(label, package, label)
    if target_package is None:
        return None
    name = label.rpartition(":")[2] if ":" in label else target_package.rsplit("/", 1)[-1]
    return target_package, name


def kit_findings(targets):
    """testkit-in-product: only test targets and other test kits may depend on a test kit."""
    kits = {(target.package, target.name) for items in targets.values() for target in items if target.kit}
    return [Finding("testkit-in-product", f"{target.package}/BUCK:{target.line}",
                    f"{target.name} is a {target.rule}, not a test, and depends on the test kit {label}")
            for items in targets.values() for target in items if not is_test(target)
            for label, _ in target.deps if label_target(label, target.package) in kits]


def catalog_directories(root, scopes):
    """Every catalog directory of every form: systems/<S>/<B>/catalog, systems/<S>/foreign, lib/mod/<L>/catalog."""
    found = []
    for base in sorted(scopes.systems) + ["lib/mod"]:
        if not os.path.isdir(os.path.join(root, base)):
            continue
        for name in sorted(os.listdir(os.path.join(root, base))):
            if base.startswith("systems/") and name == "foreign":
                found.append(f"{base}/foreign")
            elif name not in ("foreign", "system", "shared") and os.path.isdir(os.path.join(root, base, name, "catalog")):
                found.append(f"{base}/{name}/catalog")
    return [directory for directory in found if os.path.isdir(os.path.join(root, directory))]


def lock_findings(root, directory, targets):
    locks = sorted(name for name in os.listdir(os.path.join(root, directory)) if name.endswith(".lock"))
    missing = []
    if "tests" in directory.split("/"):
        missing.append("it lies under a tests directory, where tools/evlock.py reads no catalog and no lock")
    elif not locks:
        missing.append("no *.lock file")
    elif not {target.src for target in targets if target.rule == "c_embed"} & set(locks):
        missing.append("no c_embed of its lock file")
    if not any(target.rule == "c_test" and target.name.endswith("_lock_test") for target in targets):
        missing.append("no *_lock_test c_test")
    return [Finding("catalog-without-lock", directory, ", ".join(missing))] if missing else []


def wiring_sources(root, application, targets):
    package = f"{application.root}/app"
    sources = [f"{package}/{source}" for target in targets.get(package, []) if target.rule == "c_test"
               for source in target.srcs or [] if WIRING_TEST.fullmatch(source)]
    return [source for source in sources if os.path.isfile(os.path.join(root, source))]


def linked_packages(application, targets):
    """The packages the product targets of an application's app package depend on, over any number of steps."""
    known = {(target.package, target.name): target for items in targets.values() for target in items}
    waiting = [target for target in targets.get(f"{application.root}/app", []) if not is_test(target)]
    seen, linked = set(), set()
    while waiting:
        target = waiting.pop()
        if (target.package, target.name) in seen:
            continue
        seen.add((target.package, target.name))
        for label, package in target.deps:
            linked.add(package)
            waiting += [known[key] for key in [label_target(label, target.package)] if key in known]
    return linked


def calls_acts_wiring(root, application, source):
    text = evlock.ascii_text(evlock.read_bytes(os.path.join(root, source)), source)
    code = COMMENT_OR_LITERAL.sub(" ", text)
    return re.search(rf"\bacts_wiring_good\s*\(\s*&\s*{re.escape(application.name)}_application\s*\)", code) is not None


def wiring_findings(root, application, targets):
    package = f"{application.root}/app"
    sources = wiring_sources(root, application, targets)
    if not sources:
        return [Finding("application-without-wiring-test", application.root,
                        f"no c_test in {package}/BUCK lists an existing tests/*_wiring_test.c")]
    if ACTS_MODULE not in linked_packages(application, targets) or \
            any(calls_acts_wiring(root, application, source) for source in sources):
        return []
    return [Finding("application-without-acts-wiring", application.root,
                    f"it links {ACTS_MODULE}, and no wiring test of {package} calls "
                    f"acts_wiring_good(&{application.name}_application)")]


def apart_findings(root, scopes, notes):
    """Rule R1 of docs/measurements.md is tested for the applications in the list `declared` of APART_TEST.

    One whose folder does not exist yet has no descriptor to list; application_findings names it as not checked."""
    try:
        with open(os.path.join(root, APART_TEST), encoding="utf-8") as handle:
            rows = re.search(r"\bdeclared\[\] = \{(.*?)\};", handle.read(), re.DOTALL)
    except FileNotFoundError:
        notes.append(f"{APART_TEST} not present, not checked")
        return []
    listed = set(re.findall(r"&(\w+)_application\b", rows.group(1))) if rows else set()
    return [Finding("application-not-apart", application.root, f"{APART_TEST} does not list &{application.name}_application")
            for application in scopes.applications
            if application.name not in listed and os.path.isdir(os.path.join(root, application.root))]


def module_sources(root, package):
    """The .c and .h files of a module, outside tests/ and outside nested packages such as catalog/."""
    found = []
    for directory, subdirectories, files in os.walk(os.path.join(root, package), onerror=evlock.walk_error):
        subdirectories[:] = sorted(name for name in subdirectories if name != "tests" and
                                   not os.path.isfile(os.path.join(directory, name, "BUCK")))
        found += [os.path.relpath(os.path.join(directory, name), root) for name in sorted(files)
                  if name.endswith((".c", ".h"))]
    return found


def blank_comment(match):
    found = match.group(0)
    return re.sub(r"[^\n]", " ", found) if found.startswith("/") else found


def code_lines(root, package):
    """module-too-large's count: lines with anything but white space once comments are blanked, over the .c and .h
    files of the package and its subdirectories, without tests/ and without a subdirectory with its own BUCK."""
    total = 0
    for path in module_sources(root, package):
        try:
            text = evlock.read_bytes(os.path.join(root, path)).decode("utf-8")
        except UnicodeDecodeError as error:
            raise InputError(f"{path}: not UTF-8 text") from error
        total += sum(1 for line in COMMENT_OR_LITERAL.sub(blank_comment, text).split("\n") if line.strip())
    return total


def size_findings(context, package):
    lines = code_lines(context.root, package)
    context.sizes.append((lines, package))
    if lines <= MODULE_LINES:
        return []
    return [Finding("module-too-large", package, f"{lines} code lines, limit {MODULE_LINES} (comments, blank lines, "
                    f"tests/ and subdirectories with their own BUCK not counted)")]


def raw_call_findings(root, package, sources):
    """raw-contract-call is textual: it relies on the parameter names `view` and `out` (section 7.4)."""
    findings = []
    for path in sources:
        if re.fullmatch(r"src/\w+_glue\.c", os.path.relpath(path, package)):
            continue
        text = evlock.ascii_text(evlock.read_bytes(os.path.join(root, path)), path)
        for number, line in enumerate(text.split("\n"), 1):
            if RAW_CALL.search(line):
                findings.append(Finding("raw-contract-call", f"{path}:{number}", line.strip()))
    return findings


NAME = re.compile(r"[A-Za-z_]\w*")
TAG_WORDS = {"struct", "union", "enum"}
DECLARATION_WORDS = {"extern", "static", "inline", "const", "volatile", "_Noreturn", "_Thread_local", "_Atomic"}


def without_braces(tokens):
    """The tokens outside every '{...}': a declaration without its struct body, enum body, initializer or body."""
    kept, depth = [], 0
    for token in tokens:
        depth += token.text == "{"
        if depth == 0:
            kept.append(token)
        depth -= token.text == "}"
    return kept


def without_attributes(tokens):
    """The tokens without every `__attribute__((...))`: it names neither the function nor the object it stands before."""
    kept, depth, inside = [], 0, False
    for token in tokens:
        if token.text == "__attribute__" and not inside:
            inside = True
            continue
        if not inside:
            kept.append(token)
            continue
        depth += (token.text == "(") - (token.text == ")")
        inside = depth != 0
    return kept


def declarator_name(tokens):
    """The function or object one declarator names, or None: `struct s`, `enum { A }` and the like name neither."""
    texts = evlock.words(tokens)
    stop = next((index for index, text in enumerate(texts) if text in ("(", "[", "=")), len(texts))
    if texts[stop:stop + 2] == ["(", "*"]:
        return next((text for text in texts[stop + 2:] if NAME.fullmatch(text)), None)
    found = [text for index, text in enumerate(texts[:stop]) if NAME.fullmatch(text) and
             text not in TAG_WORDS | DECLARATION_WORDS and (index == 0 or texts[index - 1] not in TAG_WORDS)]
    return found[-1] if found else None


def is_scalar_constant(texts):
    """`static const <type> NAME = <expression>;`, which C spells as an object and the catalogs use as a constant."""
    return {"static", "const"} <= set(texts[:2]) and "=" in texts and not {"{", "["} & set(texts) and \
        "(" not in texts[:texts.index("=")]


def declared_names(statement, header):
    """The functions and tables a top-level statement of a catalog file makes known outside it; a static one is
    known outside its file only from a header."""
    statement = without_attributes(statement)
    texts = evlock.words(statement)
    if not texts or texts[0] in ("typedef", "_Static_assert") or ("static" in texts[:3] and not header) or is_scalar_constant(texts):
        return set()
    return {declarator_name(part) for part in evlock.split_top(without_braces(statement), ",")} - {None}


def catalog_names(root, directories):
    """Every function and table the catalogs under systems/ declare, with its catalog. Types, constants (of an enum or
    a scalar `static const`) and preprocessor lines are not among them."""
    found = {}
    for directory in directories:
        for path in module_sources(root, directory) if directory.startswith("systems/") else []:
            for statement in evlock.parse_file(root, path)[0]:
                found.update({name: directory for name in declared_names(statement, path.endswith(".h"))})
    return found


def blank_outside_code(match):
    return re.sub(r"[^\n]", " ", match.group(0))


def catalog_use_findings(context, package):
    """helper-uses-catalog-table (ruling BU1b): a helper takes types and constants from a catalog, never a function or
    a table. Textual: any use of such a name in the helper's own sources counts, also a local one of the same name."""
    findings = []
    for path in module_sources(context.root, package):
        text = evlock.ascii_text(evlock.read_bytes(os.path.join(context.root, path)), path)
        for number, line in enumerate(COMMENT_OR_LITERAL.sub(blank_outside_code, text).split("\n"), 1):
            findings += [Finding("helper-uses-catalog-table", f"{path}:{number}", f"'{name}' is a function or table of "
                                 f"{context.catalog_names()[name]}; a helper may use its types and constants only")
                         for name in sorted(set(NAME.findall(line)) & context.catalog_names().keys())]
    return findings


# The glue items of section 5.2, in C with <placeholders>; <m> is the module's name.
TEMPLATES = (
    ("handler-thunk", "static void <m>_thunk_<event>(const ev_view *view, const ev_head *head, "
                      "const unsigned char *payload, ev_out *out) { <type> event; memcpy(&event, payload, sizeof event); "
                      "<m>_on_<event>(view, head, &event, out); }"),
    ("fold-thunk", "static void <m>_<sel>_thunk_<event>(void *state, const ev_head *head, const unsigned char *payload) "
                   "{ <type> event; memcpy(&event, payload, sizeof event); <m>_<sel>_on_<event>(state, head, &event); }"),
    ("fold-thunk", "static void <m>_<sel>_thunk_<event>(void *state, const ev_head *head, const unsigned char *payload) "
                   "{ <type> event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event; "
                   "ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; "
                   "<m>_<sel>_on_<event>(state, head, &event, tail); }"),
    ("emits", "static const ev_emit <m>_<event>_emits[] = {<rows>}"),
    ("handlers", "static const ev_handler <m>_handlers[] = {<rows>}"),
    ("folds", "static const ev_fold <m>_<sel>_folds[] = {<rows>}"),
    ("selectors", "static const ev_selector <m>_selectors[] = {<rows>}"),
    ("reads", "static const ev_read <m>_reads[] = {<rows>}"),
    ("slots", "static const ev_entry *const <m>_slots[] = {<rows>}"),
    ("slot-enum", "enum {<rows>}"),
    ("descriptor", "const ev_module <m>_module = {<rows>}"),
    ("accessor", "const <type> *<m>_read_<sel>(const ev_view *view) { return ev_view_state(view, <k>, sizeof(<type>)); }"),
    ("accessor", "const <type> *<m>_read_<sel>(const ev_view *view) { enum { row = <k> }; "
                 "return ev_view_state(view, row, sizeof(<type>)); }"),
    ("emit", "bool <m>_emit_<entry>(ev_out *out, const <type> *event) { unsigned char *payload = ev_reserve(out, <kind>, "
             "sizeof *event); if (payload == NULL) return false; memcpy(payload, event, sizeof *event); ev_commit(out); "
             "return true; }"),
    ("emit", "void <m>_emit_<entry>(ev_out *out, const <type> *event) { unsigned char *payload = ev_reserve(out, <kind>, "
             "sizeof *event); if (payload == NULL) return; memcpy(payload, event, sizeof *event); ev_commit(out); }"),
    ("emit", "unsigned char *<m>_emit_<entry>(ev_out *out, const <type> *event, uint32_t tail_bytes) { "
             "unsigned char *payload = ev_reserve(out, <kind>, <bytes> + tail_bytes); if (payload == NULL) return NULL; "
             "memcpy(payload, event, sizeof *event); return payload + sizeof *event; }"),
    ("emit-slot", "unsigned char *<m>_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes) { "
                  "return ev_reserve(out, ev_view_kind(view, slot), bytes); }"),
)
ROW_KEYS = {
    "emits": ({"kind", "most", "bytes", "entry"}, {"kind", "most", "entry"}),
    "handlers": ({"kind", "least", "entry", "handle", "emits", "emit_count"}, {"kind", "least", "entry", "handle"}),
    "folds": ({"kind", "least", "entry", "fold"}, {"kind", "least", "entry", "fold"}),
    "selectors": ({"name", "offset", "bytes", "folds", "fold_count"}, {"name", "offset", "bytes"}),
    "reads": ({"selector", "bytes"}, {"selector", "bytes"}),
}
DESCRIPTOR_KEYS = {"name", "handlers", "handler_count", "reads", "read_count", "selectors", "selector_count", "slots",
                   "slot_count", "state_bytes", "scratch_bytes"}
SINGLE_ITEMS = {"handlers", "selectors", "reads", "slots", "slot-enum", "descriptor", "emit-slot"}
MEMBER_FORBIDDEN = {"slot-enum", "accessor", "emit", "emit-slot"}
FAMILY_FIRST, FAMILY_LAST = 2, 16
MEMBER_FILE = re.compile(r"(\w+)_glue_(\w+)\.c")
DECLARATION_TYPES = "ev_module|ev_handler|ev_fold|ev_selector|ev_read|ev_emit"
DECLARATION = re.compile(rf"^[ \t]*(?:static[ \t]+)?(?:const[ \t]+)?(?:(?:{DECLARATION_TYPES})[ \t]+\w+|"
                         rf"ev_entry[ \t]*\*[ \t]*const[ \t]+\w+)[ \t]*(?:\[[^\]\n]*\])?[ \t]*=", re.M)


def template_pattern(template, module):
    seen, pieces = set(), []
    for token in evlock.tokenize(re.sub(r"<([a-z]+)>", r"PH\1HP", template)):
        pieces.append(re.escape(token.text))

    def group(match):
        name = match.group(1)
        if name == "m":
            return re.escape(module)
        if name in seen:
            return f"(?P={name})"
        seen.add(name)
        return f"(?P<{name}>.*)" if name == "rows" else f"(?P<{name}>\\w+)"
    return re.compile(re.sub(r"PH([a-z]+)HP", group, " ".join(pieces)))


def norm(tokens):
    return " ".join(evlock.words(tokens))


class Glue:
    """One glue file split into its items (section 5.2)."""

    def __init__(self, path, module, number=None):
        self.path, self.module, self.number, self.items, self.problems = path, module, number, [], []
        self.patterns = [(kind, template_pattern(self.template(text), module)) for kind, text in TEMPLATES
                         if number is None or kind not in MEMBER_FORBIDDEN]

    def template(self, text):
        """A member of a numbered family names its descriptor <m>_<n>_module (section 7.4)."""
        return text if self.number is None else text.replace("<m>_module", f"<m>_{self.number}_module")

    def problem(self, line, detail):
        finding = Finding("glue-shape", f"{self.path}:{line}", detail)
        if finding not in self.problems:
            self.problems.append(finding)

    def kinds(self, wanted):
        return [(match, tokens) for kind, match, tokens in self.items if kind == wanted]


def plain_text(glue, text):
    """The text without comments. What a compiler could cut into other lines, comments or directives than this tool is
    refused: a control character, a digraph or trigraph of '#' or '\\', a line that goes on in the next, a character literal."""
    blanked = evlock.blank_comments(text)
    for number, (line, code) in enumerate(zip(text.split("\n"), blanked.split("\n")), 1):
        if NOT_PLAIN.search(line) or "'" in STRING.sub("", code):
            glue.problem(number, "a control character, '%:', '??', a '\\' at the end of the line or a character literal")
    return blanked


def glue_statements(glue, text):
    text = plain_text(glue, text)
    for number, line in enumerate(text.split("\n"), 1):
        if line.lstrip().startswith("#") and not INCLUDE_LINE.fullmatch(line):
            glue.problem(number, "a preprocessor line other than #include")
    text, _ = evlock.split_directives(text, glue.path)
    return evlock.split_statements(evlock.tokenize(text), glue.path)


def item_of(glue, statement):
    text = norm(statement)
    for kind, pattern in glue.patterns:
        match = pattern.fullmatch(text)
        if match:
            return kind, match, statement
    glue.problem(statement[0].line, f"not a glue item of section 5.2: '{text[:80]}'")
    return None


def read_glue(root, path, module, number=None):
    glue = Glue(path, module, number)
    for statement in glue_statements(glue, evlock.ascii_text(evlock.read_bytes(os.path.join(root, path)), path)):
        item = item_of(glue, statement)
        glue.items += [item] if item else []
    for kind in SINGLE_ITEMS:
        if len(glue.kinds(kind)) > 1:
            glue.problem(glue.kinds(kind)[1][1][0].line, f"a second {kind} item")
    return glue


def table_rows(glue, tokens, kind):
    rows = []
    for element in evlock.split_top(evlock.braced(tokens, glue.path), ","):
        if evlock.words(element)[:1] != ["{"]:
            raise InputError(f"{glue.path}:{element[0].line}: a row must be a braced initializer")
        values = evlock.designators(evlock.braced(element, glue.path), glue.path)
        allowed, required = ROW_KEYS[kind]
        if set(values) - allowed or required - set(values):
            glue.problem(element[0].line, f"a {kind} row needs {sorted(required)} and allows {sorted(allowed)}")
        rows.append({key: norm(value) for key, value in values.items()})
    return rows


def rows_of_kind(glue, kind):
    rows = []
    for _, tokens in glue.kinds(kind):
        try:
            rows += table_rows(glue, tokens, kind)
        except InputError as error:
            glue.problem(tokens[0].line, str(error))
    return rows


def check_enum(glue):
    upper = glue.module.upper()
    member = re.compile(rf"{upper}_SLOT_\w+ = EV_SCOPE_SLOT \* EV_SCOPE_KINDS \+ \d+|{upper}_\w+ = \d+")
    for _, tokens in glue.kinds("slot-enum"):
        for part in evlock.split_top(evlock.braced(tokens, glue.path), ","):
            if not member.fullmatch(norm(part)):
                glue.problem(part[0].line, f"enum member '{norm(part)}' is neither a slot of {upper} nor a constant")


def check_lists(glue):
    for _, tokens in glue.kinds("slots"):
        for part in evlock.split_top(evlock.braced(tokens, glue.path), ","):
            if not re.fullmatch(r"& \w+|NULL", norm(part)):
                glue.problem(part[0].line, "a slot is '&<entry>' or NULL")
    for _, tokens in glue.kinds("descriptor"):
        values = evlock.designators(evlock.braced(tokens, glue.path), glue.path)
        state = values.get("state_bytes")
        if set(values) - DESCRIPTOR_KEYS or (state and norm(state) not in (f"sizeof ( {glue.module}_state )", "0")):
            glue.problem(tokens[0].line, f"descriptor members or '.state_bytes = sizeof({glue.module}_state)'")


def reserved_kinds(glue):
    """The kinds passed to ev_reserve, except the open-slot emit's, whose kind is the slot's bound kind."""
    kinds = []
    for kind, _, tokens in glue.items:
        for match in re.finditer(r"\bev_reserve \( \w+ , (.+?) ,", norm(tokens)):
            kinds += [] if kind == "emit-slot" else [(match.group(1), tokens[0].line)]
    return kinds


def emit_findings(glue, first):
    """Every kind the first glue reserves is in an emit row of this file; the open-slot emit of the first glue needs
    an emit row with `.entry = NULL` here (5.2; for a family member, rule 3 of 7.4)."""
    rows = rows_of_kind(glue, "emits")
    declared_kinds = {row.get("kind") for row in rows}
    findings = [Finding("glue-emit-undeclared", f"{glue.path}:{line if glue is first else 1}",
                        f"'{kind}' is in no ev_emit row of this file")
                for kind, line in reserved_kinds(first) if kind not in declared_kinds]
    if first.kinds("emit-slot") and not any(row.get("entry") == "NULL" for row in rows):
        line = first.kinds("emit-slot")[0][1][0].line if glue is first else 1
        findings.append(Finding("glue-emit-undeclared", f"{glue.path}:{line}",
                                f"{glue.module}_emit_slot reserves an open slot, and no ev_emit row of this file "
                                f"has '.entry = NULL'"))
    return findings


def read_findings(glue, first):
    """Every accessor of the first glue reads a row of this file's read table that says its size; `row` is the name of a
    number in an accessor and cannot also be its type."""
    sizes = [row.get("bytes") for row in rows_of_kind(glue, "reads")]
    findings = []
    for match, tokens in first.kinds("accessor"):
        index = int(match.group("k")) if re.fullmatch(r"0|[1-9][0-9]*", match.group("k")) else len(sizes)
        wanted = f"sizeof ( {match.group('type')} )"
        if index >= len(sizes) or sizes[index] != wanted or match.group("type") == "row":
            findings.append(Finding("glue-read-mismatch", f"{glue.path}:{tokens[0].line if glue is first else 1}",
                                    f"read row {match.group('k')} does not say {wanted.replace(' ', '')}"))
    return findings


def thunk_types(glue):
    return {evlock.words(tokens)[2]: match.group("type") for kind in ("handler-thunk", "fold-thunk")
            for match, tokens in glue.kinds(kind)}


def thunk_finding(glue, row, thunk, structs):
    entry = row.get("entry", "")
    if not re.fullmatch(r"& \w+", entry) or entry[2:] not in structs:
        raise InputError(f"{glue.path}: '.entry = {entry}' names no entry of a catalog source")
    struct, types = structs[entry[2:]], thunk_types(glue)
    if row.get(thunk) not in types:
        glue.problem(1, f"'.{thunk} = {row.get(thunk)}' names no thunk of this file")
        return None
    if types[row[thunk]] != struct or row.get("least") not in (f"sizeof ( {struct} )", f"sizeof {struct}"):
        return f"{row[thunk]} uses {types[row[thunk]]} and .least = {row.get('least')}; the entry's struct is {struct}"
    return None


def thunk_findings(glue, structs):
    findings = []
    for kind, thunk in (("handlers", "handle"), ("folds", "fold")):
        for row in rows_of_kind(glue, kind):
            detail = thunk_finding(glue, row, thunk, structs)
            if detail:
                findings.append(Finding("thunk-entry-mismatch", glue.path, detail))
    return findings


def absolute_findings(glue, slots):
    """A generic module names every non-runtime kind by slot (R2-9)."""
    kinds = [(row.get("kind"), kind) for kind in ("emits", "handlers", "folds") for row in rows_of_kind(glue, kind)]
    kinds += [(kind, "ev_reserve") for kind, _ in reserved_kinds(glue)]
    return [Finding("generic-absolute-kind", glue.path, f"kind '{kind}' in {where} is neither a slot nor a runtime kind")
            for kind, where in kinds if kind not in slots and kind not in RUNTIME_KINDS]


def slot_constants(root, sources):
    found = set()
    for path in sources:
        found |= set(SLOT_CONSTANT.findall(evlock.ascii_text(evlock.read_bytes(os.path.join(root, path)), path)))
    return found


def family_number(name):
    """The member number of `<m>_glue_<n>.c` as written in canonical decimal, 2 to 16; None for any other number."""
    found = re.fullmatch(r"\w+_glue_([1-9][0-9]*)\.c", name)
    number = int(found.group(1)) if found else 0
    return number if FAMILY_FIRST <= number <= FAMILY_LAST else None


def family_findings(package, module, names):
    """The member files in order and the glue-shape findings of the family (rule 1 of 7.4)."""
    members, findings = {}, []
    for name in names:
        number = family_number(name)
        if number is not None and name == f"{module}_glue_{number}.c":
            members[number] = f"{package}/src/{name}"
        elif MEMBER_FILE.fullmatch(name):
            findings.append(Finding("glue-shape", f"{package}/src/{name}", f"a family member is src/{module}_glue_<n>.c "
                                    f"with n written in decimal from {FAMILY_FIRST} to {FAMILY_LAST}"))
    if sorted(members) != list(range(FAMILY_FIRST, FAMILY_FIRST + len(members))):
        findings.append(Finding("glue-shape", f"{package}/src", f"the members of the glue family are numbered "
                                f"{FAMILY_FIRST} upward without a gap, found {sorted(members)}"))
    return [members[number] for number in sorted(members)], findings


def glue_paths(root, package):
    """The first glue file src/<module>_glue.c of a module and its numbered family src/<module>_glue_<n>.c; any
    other *_glue.c or *_glue_*.c is a shape problem. Returns the first path (None when absent), the member paths in
    order and the findings."""
    module = os.path.basename(package)
    source = os.path.join(root, package, "src")
    names = sorted(os.listdir(source)) if os.path.isdir(source) else []
    findings = [Finding("glue-shape", f"{package}/src/{name}", f"the glue file of this module is src/{module}_glue.c")
                for name in names if name.endswith("_glue.c") and name != f"{module}_glue.c"]
    members, family = family_findings(package, module, names)
    if f"{module}_glue.c" not in names:
        refusal = SHARED_REFUSALS.get(package)
        findings.append(Finding("glue-shape", package, f"module has no src/{module}_glue.c" +
                                (f", and is no pure shared helper (ruling BU1a): {refusal}" if refusal else "")))
        return None, [], findings + family
    return f"{package}/src/{module}_glue.c", members, findings + family


def glue_checks(glue, first, context):
    check_lists(glue)
    return emit_findings(glue, first) + read_findings(glue, first) + thunk_findings(glue, context.structs())


def glue_findings(root, package, place, context):
    path, members, findings = glue_paths(root, package)
    if path is None:
        return findings
    module = os.path.basename(package)
    first = read_glue(root, path, module)
    check_enum(first)
    glues = [first] + [read_glue(root, member, module, family_number(os.path.basename(member))) for member in members]
    slots = slot_constants(root, module_sources(root, package)) if place.kind == "generic" else None
    for glue in glues:
        findings += glue_checks(glue, first, context)
        findings += absolute_findings(glue, slots) if slots is not None else []
    return findings + [problem for glue in glues for problem in glue.problems]


def own_sources(root):
    """Every .c and .h file of the repository but those of the gate, of third parties and of the tool tests' fixtures."""
    for directory, subdirectories, files in os.walk(root, onerror=evlock.walk_error):
        place = os.path.relpath(directory, root)
        subdirectories[:] = sorted(name for name in subdirectories if os.path.normpath(os.path.join(place, name)) not in NOT_OURS)
        yield from (os.path.normpath(os.path.join(place, name)) for name in sorted(files) if name.endswith((".c", ".h")))


def hidden_macros(path, text):
    """The directives of a file, spliced lines joined, as (path, what stands there, the name of the macro). The name is None for
    what could hide a macro from this check: a header it does not read, a pragma, a trigraph, white space behind a '\\'."""
    joined = text.replace(b"\\\n", b"").replace(b"%:", b"#")
    found = [(word, None) for word in (b"??=", b"??/", b"_Pragma") if word in joined]
    found += [(splice, None) for splice in LOOSE_SPLICE.findall(text)]
    for match in DIRECTIVE.finditer(joined):
        shown = b" ".join(match.groups())
        if not HEADER.match(shown) and LINE_START.fullmatch(joined[joined.rfind(b"\n", 0, match.start()) + 1:match.start()]):
            found.append((shown, re.match(rb"\w*", match.group(2)).group(0) if match.group(1) == b"define" else None))
    return [(path, *item) for item in found]


def macro_findings(root):
    """glue-word-macro: no macro of ours has the name of a word of the glue items, of any glue file or of the contract header,
    so a glue file and the calls in it say to the compiler what they say here."""
    words = {word.encode() for _, template in TEMPLATES for word in re.findall(r"[\w<>]+", template) if "<" not in word}
    found = []
    for path in own_sources(root):
        text = evlock.read_bytes(os.path.join(root, path))
        if GLUE_NAME.fullmatch(os.path.basename(path)) or path == CONTRACT:
            words.update(re.findall(rb"\b[a-z]\w*" if path == CONTRACT else rb"[A-Za-z_]\w*", text))
        found += hidden_macros(path, text)
    return [Finding("glue-word-macro", path, f"'{shown.decode('ascii', 'backslashreplace')}' can change what a glue file says")
            for path, shown, name in found if name is None or name in words]


def declaration_findings(root, package, sources):
    """declaration-outside-glue (rule 4 of 7.4): a module object or a slot table defined outside the glue files."""
    module = os.path.basename(package)
    glue = re.compile(rf"src/{module}_glue(?:_[1-9][0-9]*)?\.c")
    findings = []
    for path in sources:
        if glue.fullmatch(os.path.relpath(path, package)):
            continue
        text = evlock.blank_comments(evlock.ascii_text(evlock.read_bytes(os.path.join(root, path)), path))
        found = DECLARATION.search(text)
        if found:
            findings.append(Finding("declaration-outside-glue", f"{path}:{text.count(chr(10), 0, found.start()) + 1}",
                                    f"'{found.group(0).strip()}' is a module object or slot table outside the glue "
                                    f"files src/{module}_glue.c and src/{module}_glue_<n>.c"))
    return findings


class Context:
    """The tree being checked; the catalog index is built only when a glue file needs it."""

    def __init__(self, root, scopes):
        self.root, self.scopes, self.index, self.glue_files, self.sizes = root, scopes, None, 0, []
        self.names = None

    def catalog_names(self):
        if self.names is None:
            self.names = catalog_names(self.root, catalog_directories(self.root, self.scopes))
        return self.names

    def structs(self):
        self.glue_files += 1
        if self.index is None:
            self.index = evlock.build_index(self.root)
        return {symbol: entry_struct(entry) for symbol, entry in self.index.entries.items()}


def entry_struct(entry):
    rows = evlock.rows_of(entry, "fields", "field_count")
    return evlock.single_struct(rows, entry.unit) if rows else None


def package_findings(context, package, targets):
    place = declared(package, context.scopes)
    if place is None:
        return [Finding("target-without-scope", f"{package}/BUCK:{target.line}",
                        f"{target.name} is in no declared system or application root, or in no path kind")
                for target in targets]
    findings = [finding for target in targets for finding in target_findings(target, place, context.scopes)]
    if place.kind in MODULE_KINDS:
        sources = module_sources(context.root, package)
        findings += raw_call_findings(context.root, package, sources)
        findings += glue_findings(context.root, package, place, context)
        findings += declaration_findings(context.root, package, sources)
    if place.kind == "helper":
        findings += catalog_use_findings(context, package)
    if place.kind == "system-tests":
        findings += product_in_tests_findings(package, targets)
    return findings


def product_in_tests_findings(package, targets):
    """systems/<S>/system/<P> holds the tests of the composed system that are too many for one package, and nothing else."""
    return [Finding("system-tests-only", f"{package}/BUCK:{target.line}",
                    f"{target.name} is no test and no test kit; a package below system/ holds only those")
            for target in targets if not is_test(target)]


def application_modules(application, found):
    """The module, shared, shared-helper and generic packages one application links: its systems' and lib/mod's."""
    modules = []
    for package in found:
        place = place_of(package)
        owned = any(under(package, system) for system in application.systems) or package.startswith("lib/mod/")
        if place.kind in MODULE_KINDS | {"shared-helper"} and owned:
            modules.append(package)
    return modules


def basename_findings(application, found):
    """D50: two packages of one application with one last directory name would define the same C symbols."""
    groups = collections.defaultdict(list)
    for package in application_modules(application, found):
        groups[package.rsplit("/", 1)[-1]].append(package)
    return [Finding("module-basename-twice", f"{sorted(group)[0]}/BUCK",
                    f"{' and '.join(sorted(group))} have the last directory name '{name}' in application "
                    f"'{application.name}': one C prefix for several modules")
            for name, group in sorted(groups.items()) if len(group) > 1]


def application_findings(root, scopes, targets, notes):
    findings = []
    for application in scopes.applications:
        findings += basename_findings(application, sorted(targets))
        if os.path.isdir(os.path.join(root, application.root)):
            findings += wiring_findings(root, application, targets)
        else:
            notes.append(f"application '{application.name}': {application.root} not present, not checked")
    return findings


def run(root):
    global HELPERS, SHARED_HELPERS, SHARED_REFUSALS
    scopes = load_scopes(root)
    found, legacy = packages(root, scopes)
    HELPERS = frozenset(package for package in found if is_helper(root, package))
    targets = {package: parse_buck(root, package) for package in found}
    SHARED_HELPERS, SHARED_REFUSALS = shared_helpers(root, found, targets, scopes)
    context, notes = Context(root, scopes), []
    findings = [finding for package in found for finding in package_findings(context, package, targets[package]) +
                size_findings(context, package)]
    catalogs = catalog_directories(root, scopes)
    for directory in catalogs:
        findings += lock_findings(root, directory, targets.get(directory, []))
    findings += application_findings(root, scopes, targets, notes) + apart_findings(root, scopes, notes) + kit_findings(targets)
    findings += macro_findings(root)
    count = sum(len(items) for items in targets.values())
    kits = sum(target.kit for items in targets.values() for target in items)
    largest = max(context.sizes, default=(0, "none"))
    notes.append(f"evborders: {len(found)} packages with {count} targets ({kits} test kits), {context.glue_files} "
                 f"glue files, "
                 f"{len(catalogs)} catalog directories checked, the largest package {largest[1]} with {largest[0]} "
                 f"code lines; {legacy} legacy packages under {', '.join(scopes.legacy) or 'no legacy root'} not "
                 f"checked; {len(findings)} findings")
    return findings, notes


def main(argv=None):
    parser = argparse.ArgumentParser(prog="evborders.py", description="Border check (runtime.md 7.4).")
    parser.add_argument("--root", default=".", help="the repository tree to check (default: .)")
    options = parser.parse_args(argv)
    try:
        findings, notes = run(options.root)
    except InputError as error:
        print(f"evborders: error: {error}", file=sys.stderr)
        return evlock.EXIT_ERROR
    for finding in findings:
        print(f"{finding.name} {finding.where}: {finding.detail}")
    print("\n".join(notes))
    return evlock.EXIT_FINDINGS if findings else evlock.EXIT_CLEAN


if __name__ == "__main__":
    sys.exit(main())
