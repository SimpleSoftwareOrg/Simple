"""Tests of tools/evborders.py: every finding of runtime.md section 7.4 fails one fixture, and twins pass."""

import os
import unittest

from fixturetree import FIXTURES, evborders, evlock, names, run_main, tree

COUNTER = "systems/demo_tally/counts/counter"
COUNTER_BUCK = f"{COUNTER}/BUCK"
COUNTER_GLUE = f"{COUNTER}/src/counter_glue.c"
COUNTS_BUCK = "systems/demo_tally/counts/catalog/BUCK"
ROLL_BUCK = "lib/mod/roll/BUCK"
ROLL_GLUE = "lib/mod/roll/src/roll_glue.c"
LOOP_BUCK = "lib/drv/loop/BUCK"
ACCESS_BUCK = "lib/edge/access/BUCK"
CALLER_BUCK = "lib/view/caller/BUCK"
EVSTEP = "lib/rt/evstep"
EVSTEP_BUCK = f"{EVSTEP}/BUCK"
DESK_GLUE = "systems/demo_kiosk/desk/desk/src/desk_glue.c"
APP_BUCK = "apps/demo/app/BUCK"
SCOPES = "tools/evscopes.toml"
COUNTER_DEPS = 'deps = ["//lib/rt/evcontract:evcontract"],'
COUNTER_TEST_DEPS = 'deps = [":counter", "//lib/rt/evtest:evtest"],\n)\n\nc_fuzz'
ROLL_DEPS = 'deps = ["//lib/rt/evcontract:evcontract"],'
COUNTS_DEPS = 'deps = ["//lib/mod/roll/catalog:catalog"],'
LOOP_DEPS = '"//lib/drv/socket:socket"]'
ACCESS_DEPS = '"//lib/edge/tokencheck:tokencheck"]'
CALLER_DEPS = '"//lib/mod/people/catalog:catalog"]'
EVSTEP_DEPS = '"//lib/base/core:core"]'
SIM_DEPS = '_SIM_DEPS = ["//lib/sim/simfs:simfs"]'
KIT_FILES = 'srcs = ["tests/kit.c"],\n    headers = ["tests/kit.h"],'
KIT_DEPS = 'exported_deps = [":evstep", "//lib/sim/simfs:simfs"]'
EVSTEP_EXPORTS = 'exported_deps = ["//lib/rt/evdecl:evdecl", "//lib/base/ports:ports"]'
EVDECL_EXPORTS = 'exported_deps = ["//lib/rt/evcontract:evcontract"]'
EVCONTRACT_TEST = 'deps = [":evcontract"])'
LOOP_TEST_DEPS = 'deps = [":loop", "//lib/fmt/jw:jw"]'
CALLER_TEST_DEPS = 'deps = [":caller", "//lib/fmt/jw:jw"]'
ACCESS_TEST_DEPS = 'deps = [":access", "//lib/fmt/jw:jw"]'
STRAY_BUCK = 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(name = "stray", srcs = ["stray.c"], deps = [])\n'
TALES = "systems/demo_tally/system/tales/BUCK"
TALES_TEST = ('load("@gate//rules:c.bzl", "c_library", "c_test")\n\nc_library(name = "kit", srcs = ["tests/kit.c"], deps = [])\n\n'
              'c_test(name = "tales_test", srcs = ["tests/tales_test.c"], deps = [":kit", "%s"])\n')
ROLL_EMIT_ROW = "{.kind = ROLL_SLOT_PRESENT, .most = 1"
ROLL_RESERVE = "ev_reserve(out, ROLL_SLOT_PRESENT,"
EXTRA_FUNCTION = "\nint counter_extra(void) {\n    return 1;\n}\n"
NEW_TAIL = ("desk_ask event;\n    memcpy(&event, payload, sizeof event);\n    uint32_t fixed = sizeof event;\n"
            "    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};")
OLD_TAIL = ("desk_ask event;\n    memcpy(&event, payload, sizeof event);\n"
            "    ev_bytes tail = {payload + sizeof event, head->len - sizeof event};")
ROLL_SLOTS = "ROLL_LABEL_MAX = 32 };"
ROLL_SLOT_LIST = "{&roll_present_entry};"
ROLL_EMIT_LINE = "{.kind = ROLL_SLOT_PRESENT, .most = 1, .entry = &roll_present_entry},"
EMIT_SLOT = ("\nunsigned char *roll_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes) {\n"
             "    return ev_reserve(out, ev_view_kind(view, slot), bytes);\n}\n")
SIZE_BUCK = 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(name = "sub", srcs = ["sub.c"], deps = [])\n'
ACTS_BUCK = 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(name = "acts", srcs = [], deps = [])\n'
ACTS_GLUE = "#include <stddef.h>\n"
ACTS_CALL = "static bool acts_good(void) { return acts_wiring_good(&demo_application); }"
TALLY_ROLL = ("systems/demo_tally/system/BUCK", '"//lib/mod/roll:roll"')
WIRING_TEST = "apps/demo/app/tests/demo_wiring_test.c"
COUNTER_LINES = evborders.code_lines(os.path.join(FIXTURES, "demo"), COUNTER)


COUNTER_GLUE_HEADER = f"{COUNTER}/src/counter_glue.h"
COUNTER_HEADER = f"{COUNTER}/counter.h"
COUNTS_HEADER = "systems/demo_tally/counts/catalog/counts_catalog.h"
READ_TABLE = "    {.selector = \"counts.totals\", .bytes = sizeof(counter_totals)},\n"
READ_NAME = "COUNTER_READ_TOTALS"
READ_ENUM = f"enum {{ {READ_NAME} = 0 }};\n"


def apart_list(names):
    rows = " ".join(f"&{name}_application," for name in names)
    return ("write", evborders.APART_TEST, f"static const ev_application *const declared[] = {{\n    {rows}\n}};\n")


def edit(path, old, new):
    return ("edit", path, old, new)


def add_dep(path, anchor, label):
    return edit(path, anchor, anchor.replace("[", f'["{label}", ', 1))


def counter_dep(label):
    return add_dep(COUNTER_BUCK, COUNTER_DEPS, label)


def counter_test_dep(label):
    return add_dep(COUNTER_BUCK, COUNTER_TEST_DEPS, label)


def library_dep(path, anchor, label):
    return edit(path, anchor, anchor[:-1] + f', "{label}"]')


def test_dep(path, anchor, label):
    return edit(path, anchor, anchor.replace('"]', f'", "{label}"]', 1))


def code_text(lines, word):
    """C text with `lines` code lines, between which lie blank lines, line comments and a block comment."""
    text = ["/* a block comment", "   over two lines */", ""]
    for index in range(lines):
        text += [f"extern int {word}_{index};"] + (["", "// a line comment", "    "] if index % 50 == 0 else [])
    return "\n".join(text) + "\n"


def sized(package, lines, word):
    """`lines` code lines in the package; more under tests/ and in a subdirectory with its own BUCK, not counted."""
    return [("write", f"{package}/src/{word}_big.c", code_text(lines - 10, word)),
            ("write", f"{package}/{word}_big.h", code_text(10, word + "_header")),
            ("write", f"{package}/tests/{word}_big_test.c", code_text(lines, word + "_test")),
            ("write", f"{package}/sub/BUCK", SIZE_BUCK), ("write", f"{package}/sub/sub.c", code_text(300, "sub"))]


def in_header(path, text):
    """The text in front of the last #endif of a header of the sample tree."""
    with open(os.path.join(FIXTURES, "demo", path), encoding="ascii") as handle:
        old = handle.read()
    head, _, tail = old.rpartition("#endif")
    return ("write", path, f"{head}{text}\n#endif{tail}")


def named_read(*edits, name=READ_NAME):
    """The accessor of the counter reads the row `name`; the edits say where that name stands."""
    return [edit(COUNTER_GLUE, "ev_view_state(view, 0,", f"ev_view_state(view, {name},"), *edits]


def void_emit(*faults):
    """The first emit function of the counter without a result, then the faults in it."""
    old = ("bool counter_emit_added(ev_out *out, const counts_added *event) {\n"
           "    unsigned char *payload = ev_reserve(out, COUNTS_ADDED, sizeof *event);\n"
           "    if (payload == NULL) return false;\n    memcpy(payload, event, sizeof *event);\n    ev_commit(out);\n    return true;\n}\n")
    new = old.replace("bool ", "void ").replace("return false;", "return;").replace("    return true;\n", "")
    for good, bad in faults:
        assert new.count(good) == 1, good
        new = new.replace(good, bad)
    return [edit(COUNTER_GLUE, old, new)]


def open_slot(row=True, function=EMIT_SLOT):
    edits = [edit(ROLL_GLUE, ROLL_SLOTS, "ROLL_LABEL_MAX = 32, ROLL_SLOT_OPEN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1 };"),
             edit(ROLL_GLUE, ROLL_SLOT_LIST, "{&roll_present_entry, NULL};"),
             edit(ROLL_GLUE, "return payload + sizeof *event;\n}\n", "return payload + sizeof *event;\n}\n" + function)]
    return edits + ([edit(ROLL_GLUE, ROLL_EMIT_LINE, ROLL_EMIT_LINE + "\n    {.kind = ROLL_SLOT_OPEN, .most = 1, "
                                                                     ".entry = NULL},")] if row else [])


def linked_acts(anchor=(APP_BUCK, '"//lib/mod/roll/catalog:catalog"'), call=None):
    """The sample application links lib/mod/acts at the anchor; `call` is a line of its wiring test."""
    path, label = anchor
    suite = 'CTEST_SUITE("demo_wiring")'
    return [("write", "lib/mod/acts/BUCK", ACTS_BUCK), ("write", "lib/mod/acts/src/acts_glue.c", ACTS_GLUE),
            edit(path, label, f'{label}, "//lib/mod/acts:acts"')] + \
        ([edit(WIRING_TEST, suite, f"{call}\n\n{suite}")] if call else [])


def catalog_under_tests():
    package = "systems/demo_tally/tests/catalog"
    buck = ('load("@gate//rules:c.bzl", "c_embed", "c_library", "c_test")\n\n'
            'c_library(name = "catalog", srcs = ["tests_catalog.c"], deps = ["//lib/rt/evdecl:evdecl"])\n\n'
            'c_embed(name = "tests_lock", src = "tests.lock", symbol = "tests_lock", max_bytes = 65536)\n\n'
            'c_test(name = "tests_lock_test", srcs = ["tests/tests_lock_test.c"], deps = [":tests_lock"])\n')
    return [("write", f"{package}/BUCK", buck), ("write", f"{package}/tests.lock", "lock 1 tally.tests 3\n")]


CASES = [
    ("target-without-scope", [("write", "systems/stray/part/BUCK", STRAY_BUCK)]),
    ("target-without-scope", [("write", "systems/demo_tally/counts/BUCK", STRAY_BUCK)]),
    ("target-without-scope", [("write", "apps/other/app/BUCK", STRAY_BUCK)]),
    ("target-without-scope", [("write", "lib/mod/roll/extra/deeper/BUCK", STRAY_BUCK)]),
    ("module-reaches-host", [counter_dep("//lib/rt/evhost:evhost")]),
    ("module-reaches-host", [counter_dep("//lib/sim/simfs:simfs")]),
    ("module-reaches-host", [counter_test_dep("//lib/io/posix_fs:posix_fs")]),
    ("module-reaches-host", [add_dep(ROLL_BUCK, ROLL_DEPS, "//lib/drv/loop:loop")]),
    ("module-reaches-host", [add_dep(COUNTS_BUCK, COUNTS_DEPS, "//lib/edge/access:access")]),
    ("module-reaches-host", [counter_dep("//lib/mod/people/extra/catalog:catalog")]),
    ("crosses-subsystem", [counter_dep("//systems/demo_tally/other/helper:helper")]),
    ("crosses-system", [counter_dep("//systems/demo_kiosk/desk/desk:desk")]),
    ("crosses-system", [add_dep(COUNTS_BUCK, COUNTS_DEPS, "//systems/demo_kiosk/system:system")]),
    ("generic-reaches-system", [add_dep(ROLL_BUCK, ROLL_DEPS, "//systems/demo_tally/counts/catalog:catalog")]),
    ("test-reaches-component", [counter_test_dep("//systems/demo_tally/system:system")]),
    ("test-reaches-component", [counter_test_dep("//systems/demo_tally/other/helper:helper")]),
    ("test-reaches-component", [counter_test_dep("//systems/demo_kiosk/desk/desk:desk")]),
    ("catalog-without-lock", [("remove", "systems/demo_tally/counts/catalog/counts.lock")]),
    ("catalog-without-lock", [edit(COUNTS_BUCK, 'src = "counts.lock"', 'src = "other.lock"')]),
    ("catalog-without-lock", [edit(COUNTS_BUCK, 'name = "counts_lock_test"', 'name = "counts_layout_test"')]),
    ("catalog-without-lock", [("remove", "lib/mod/probe/catalog/BUCK")]),
    ("application-without-wiring-test", [("remove", "apps/demo/app/tests/demo_wiring_test.c")]),
    ("application-without-wiring-test", [edit(APP_BUCK, "c_test(\n    name", "c_library(\n    name")]),
    ("application-without-acts-wiring", linked_acts()),
    ("application-without-acts-wiring", linked_acts(TALLY_ROLL)),
    ("application-without-acts-wiring", linked_acts(call=ACTS_CALL.replace("&demo_", "&demo_served_"))),
    ("application-without-acts-wiring", linked_acts(call="/* " + ACTS_CALL + " */")),
    ("application-without-acts-wiring", linked_acts(call=f"const char *text = \"{ACTS_CALL}\";")),
    ("application-not-apart", [apart_list(["demo_served", "other"])]),
    ("raw-contract-call", [edit(f"{COUNTER}/src/counter_fold.c", "    state->changes++;",
                                "    state->changes++;\n    (void)ev_view_state(NULL, 0, 0);")]),
    ("raw-contract-call", [edit(f"{COUNTER}/src/counter_on.c", "    (void)head;", "    (void)head;\n    out->commit(out);")]),
    ("glue-emit-undeclared", [edit(COUNTER_GLUE, "ev_reserve(out, COUNTS_REFUSED,", "ev_reserve(out, COUNTS_ADD,")]),
    ("glue-read-mismatch", [edit(COUNTER_GLUE, '.bytes = sizeof(counter_totals)},\n};\n\nconst ev_module',
                                 '.bytes = sizeof(counter_state)},\n};\n\nconst ev_module')]),
    ("glue-read-mismatch", [edit(COUNTER_GLUE, "ev_view_state(view, 0,", "ev_view_state(view, 1,")]),
    ("thunk-entry-mismatch", [edit(COUNTER_GLUE, ".least = sizeof(counts_add)", ".least = sizeof(counts_added)")]),
    ("thunk-entry-mismatch", [edit(COUNTER_GLUE, "    counts_add event;", "    counts_added event;")]),
    ("glue-shape", [edit(COUNTER_GLUE, "\nconst counter_totals", EXTRA_FUNCTION + "\nconst counter_totals")]),
    ("glue-shape", [edit(COUNTER_GLUE, "memcpy(&event, payload, sizeof event);\n    counter_on_add",
                         "memcpy(&event, payload, sizeof(counts_add));\n    counter_on_add")]),
    ("glue-shape", [("remove", COUNTER_GLUE)]),
    ("glue-shape", [("write", f"{COUNTER}/src/extra_glue.c", "#include <stddef.h>\n")]),
    ("glue-shape", void_emit(("    if (payload == NULL) return;\n", ""))),
    ("glue-shape", void_emit(("(payload == NULL) return;", "(payload == NULL) return false;"))),
    ("glue-shape", void_emit(("    ev_commit(out);\n", ""))),
    ("glue-shape", void_emit(("void counter_emit_added", "static void counter_emit_added"))),
    ("glue-shape", [edit(ROLL_GLUE, "ROLL_LABEL_MAX = 32", "LABEL_MAX = 32")]),
    ("glue-shape", [edit(COUNTER_GLUE, "#include <string.h>", "#include <string.h>\n#define COUNTER_ONE 1")]),
    ("generic-absolute-kind", [edit(ROLL_GLUE, ROLL_EMIT_ROW, "{.kind = 4099, .most = 1"),
                               edit(ROLL_GLUE, ROLL_RESERVE, "ev_reserve(out, 4099,")]),
    ("generic-absolute-kind", [edit(ROLL_GLUE, ROLL_EMIT_ROW, "{.kind = COUNTS_ROLL_PRESENT, .most = 1"),
                               edit(ROLL_GLUE, ROLL_RESERVE, "ev_reserve(out, COUNTS_ROLL_PRESENT,")]),
    ("library-reaches-outside", [library_dep(LOOP_BUCK, LOOP_DEPS, "//lib/sim/simfs:simfs")]),
    ("library-reaches-outside", [library_dep(LOOP_BUCK, LOOP_DEPS, "//systems/demo_tally/counts/catalog:catalog")]),
    ("library-reaches-outside", [library_dep(ACCESS_BUCK, ACCESS_DEPS, "//lib/io/posix_fs:posix_fs")]),
    ("library-reaches-outside", [library_dep(ACCESS_BUCK, ACCESS_DEPS, "//lib/drv/loop:loop")]),
    ("library-reaches-outside", [library_dep(CALLER_BUCK, CALLER_DEPS, "//lib/rt/evhost:evhost")]),
    ("library-reaches-outside", [library_dep(CALLER_BUCK, CALLER_DEPS, "//lib/mod/people/extra/catalog:catalog")]),
    ("library-reaches-outside", [library_dep(EVSTEP_BUCK, EVSTEP_DEPS, "//lib/io/posix_fs:posix_fs")]),
    ("library-reaches-outside", [library_dep(EVSTEP_BUCK, EVSTEP_DEPS, "//lib/drv/loop:loop")]),
    ("library-reaches-outside", [library_dep(EVSTEP_BUCK, EVSTEP_DEPS, "//lib/sim/simfs:simfs")]),
    ("library-reaches-outside", [test_dep(EVSTEP_BUCK, SIM_DEPS, "//lib/io/posix_fs:posix_fs")]),
    ("library-reaches-outside", [test_dep(CALLER_BUCK, CALLER_TEST_DEPS, "//lib/io/posix_fs:posix_fs")]),
    ("library-reaches-outside", [test_dep(CALLER_BUCK, CALLER_TEST_DEPS, "//lib/rt/evhost:evhost")]),
    ("target-without-scope", [("write", "systems/demo_tally/system/tales/deeper/BUCK", STRAY_BUCK)]),
    ("system-tests-only", [("write", TALES, STRAY_BUCK)]),
    ("crosses-system", [("write", TALES, TALES_TEST % "//systems/demo_kiosk/desk/desk:desk")]),
    ("testkit-in-product", [counter_dep("//systems/demo_tally/system/tales:kit"),
                            ("write", TALES, TALES_TEST % "//systems/demo_tally/system:system")]),
    ("testkit-in-product", [edit(APP_BUCK, '"//systems/demo_kiosk/foreign:foreign"',
                                 '"//systems/demo_kiosk/foreign:foreign", "//systems/demo_tally/system/tales:kit"'),
                            ("write", TALES, TALES_TEST % "//systems/demo_tally/system:system")]),
    ("target-without-scope", [("write", "lib/rt/BUCK", STRAY_BUCK)]),
    ("target-without-scope", [("write", "lib/drv/BUCK", STRAY_BUCK)]),
    ("module-too-large", sized(EVSTEP, 2001, "evstep")),
    ("module-too-large", [("write", f"{COUNTER}/src/counter_big.h", code_text(2001 - COUNTER_LINES, "counter"))]),
    ("glue-shape", [edit(DESK_GLUE, NEW_TAIL, OLD_TAIL)]),
    ("glue-shape", open_slot(function=EMIT_SLOT.replace("ev_view_kind(view, slot)", "ev_view_kind(view, 0)"))),
    ("glue-emit-undeclared", open_slot(row=False)),
    ("catalog-without-lock", catalog_under_tests()),
    ("library-reaches-outside", [test_dep(EVSTEP_BUCK, KIT_DEPS, "//lib/io/posix_fs:posix_fs")]),
    ("testkit-in-product", [test_dep(EVSTEP_BUCK, EVSTEP_EXPORTS, ":kit")]),
    ("testkit-in-product", [test_dep("lib/rt/evdecl/BUCK", EVDECL_EXPORTS, "//lib/rt/evstep:kit")]),
    ("library-reaches-outside", [edit(EVSTEP_BUCK, KIT_FILES, KIT_FILES.replace('"tests/kit.c"]',
                                                                               '"tests/kit.c", "src/kit_more.c"]'))]),
    ("library-reaches-outside", [edit(EVSTEP_BUCK, KIT_FILES, KIT_FILES.replace('"tests/kit.h"]', '"kit.h"]'))]),
    ("library-reaches-outside", [edit(EVSTEP_BUCK, KIT_FILES, 'srcs = glob(["tests/*.c"]),')]),
]
PASSING = [
    [counter_dep("//systems/demo_tally/other/catalog:catalog")],
    [counter_dep("//systems/demo_kiosk/foreign:foreign")],
    [("write", TALES, TALES_TEST % "//systems/demo_tally/system:system")],
    [counter_dep("//lib/view/rows:rows")],
    [counter_test_dep("//systems/demo_tally/counts/other:other")],
    [counter_test_dep("//lib/sim/simfs:simfs")],
    [library_dep(LOOP_BUCK, LOOP_DEPS, "//lib/drv/https:https")],
    [library_dep(ACCESS_BUCK, ACCESS_DEPS, "//lib/io/rs256:rs256")],
    [library_dep(CALLER_BUCK, CALLER_DEPS, "//lib/view/args:args")],
    [library_dep(CALLER_BUCK, CALLER_DEPS, "//lib/mod/clock/catalog:catalog")],
    [("write", "systems/oldclub/base/kit/BUCK", "_X = 1\nnot starlark at all (\n")],
    [("write", "lib/rt/rx/BUCK", "_X = 1\nnot starlark at all (\n")],
    [library_dep(EVSTEP_BUCK, EVSTEP_DEPS, "//lib/base/ports:ports")],
    [library_dep(EVSTEP_BUCK, EVSTEP_DEPS, "//lib/rt/rawfile:rawfile")],
    [test_dep(EVSTEP_BUCK, SIM_DEPS, "//lib/rt/evtest:evtest")],
    [test_dep(LOOP_BUCK, LOOP_TEST_DEPS, "//lib/io/posix_fs:posix_fs\", \"//lib/sim/simfs:simfs")],
    [test_dep(ACCESS_BUCK, ACCESS_TEST_DEPS, "//lib/sim/simfs:simfs")],
    [test_dep(CALLER_BUCK, CALLER_TEST_DEPS, "//lib/sim/simfs:simfs")],
    [test_dep(CALLER_BUCK, CALLER_TEST_DEPS, "//lib/view/rows:rows")],
    sized(EVSTEP, 2000, "evstep"),
    [("write", f"{COUNTER}/src/counter_big.h", code_text(2000 - COUNTER_LINES, "counter"))],
    open_slot(),
    void_emit(),
    [apart_list(["demo", "demo_served"])],
    [("rmtree", "apps"), apart_list(["other"])],
    linked_acts(call=ACTS_CALL),
    linked_acts(TALLY_ROLL, ACTS_CALL),
    linked_acts((APP_BUCK, '"//lib/rt/evplan:evplan"')),
    [test_dep(EVSTEP_BUCK, KIT_DEPS, "//lib/rt/evtest:evtest")],
    [edit("lib/rt/evcontract/BUCK", EVCONTRACT_TEST, 'deps = [":evcontract", "//lib/rt/evstep:kit"])')],
    [edit(EVSTEP_BUCK, KIT_FILES, 'srcs = [],\n    headers = ["tests/kit.h", "tests/fixtures/kit_rows.h"],')],
    [edit(EVSTEP_BUCK, "_SIM_DEPS = [", 'c_library(name = "kit_more", headers = ["tests/more.h"], deps = [":kit"])'
                                         "\n\n_SIM_DEPS = [")],
]
INPUT_ERRORS = [
    [("remove", SCOPES)],
    [edit(SCOPES, "[legacy]", "[legacy")],
    [edit(SCOPES, "[legacy]", "[extra]\nkey = 1\n\n[legacy]")],
    [edit(SCOPES, 'roots = ["systems/oldclub", "lib/rt/rx"]', 'roots = ["systems/demo_tally"]')],
    [edit(SCOPES, 'root = "apps/demo"', 'root = "apps/other"')],
    [edit(SCOPES, '"lib/mod/*/catalog"]\ntest', '"lib/mod/*/catalog", "../x"]\ntest')],
    [edit(SCOPES, "view_may_use", "views_may_use")],
    [edit(COUNTER_BUCK, COUNTER_DEPS, "deps = _DEPS,")],
    [edit(COUNTER_BUCK, COUNTER_DEPS, 'deps = ["@foo//lib/x:x"],')],
    [edit(COUNTER_BUCK, COUNTER_DEPS, 'deps = ["//lib/rt/evcontract:evcontract"] + glob(["x"]),')],
    [edit(COUNTER_BUCK, COUNTER_DEPS, 'deps = ["//lib/rt/evcontract:evcontract"] * 2,')],
    [edit(EVSTEP_BUCK, SIM_DEPS, SIM_DEPS + "\n\n" + SIM_DEPS)],
    [edit(EVSTEP_BUCK, SIM_DEPS, '_SIM_DEPS = "//lib/sim/simfs:simfs"')],
    [edit(EVSTEP_BUCK, SIM_DEPS, '_SIM_DEPS, _MORE = ["//lib/sim/simfs:simfs"], []')],
    [edit(COUNTER_BUCK, COUNTER_DEPS, 'deps = ["gate//third_party/mbedtls:mbedtls"],')],
    [edit(EVSTEP_BUCK, '"gate//third_party/mbedtls:mbedtls"', '"gate//ctest:ctest"')],
    [edit(SCOPES, 'roots = ["systems/oldclub", "lib/rt/rx"]', 'roots = ["systems/oldclub", "lib/fmt/jw"]')],
    [edit(SCOPES, 'roots = ["systems/oldclub", "lib/rt/rx"]', 'roots = ["systems/oldclub", "lib/rt/rx/src"]')],
    [edit(SCOPES, 'runtime_may_use = ["lib/base"]\n', "")],
    [edit(SCOPES, '{ name = "tally", root = "systems/demo_tally" }', '{ name = "kiosk", root = "systems/demo_tally" }')],
    [edit(SCOPES, '{ name = "tally", root = "systems/demo_tally" }', '{ root = "systems/demo_tally" }')],
    [edit(COUNTER_BUCK, "c_library(", "cxx_library(")],
    [edit(COUNTER_BUCK, "c_library(", "c_library(\n    *ARGS,")],
    [edit(COUNTER_BUCK, "c_library(", "_X = [1]\n\nc_library(")],
    [edit(COUNTER_BUCK, COUNTER_DEPS, 'deps = ["gate//ctest:ctest"],')],
    [edit(COUNTER_BUCK, "c_library(", "c_library((")],
    [edit(COUNTER_GLUE, "static const ev_handler counter_handlers[] = {",
          "static const ev_handler counter_handlers[] = {{")],
    [edit(COUNTER_GLUE, ".entry = &counts_add_entry, .handle", ".entry = &counts_nothing_entry, .handle")],
]


class Findings(unittest.TestCase):

    def test_each_failing_fixture_fails_with_exactly_its_finding(self):
        for position, (finding, edits) in enumerate(CASES):
            with self.subTest(case=position, finding=finding), tree(edits) as built:
                findings, _ = evborders.run(built.root)
                self.assertEqual(names(findings), {finding}, findings)
                self.assertEqual(run_main(evborders.main, ["--root", built.root])[0], evlock.EXIT_FINDINGS)

    def test_the_sample_tree_passes_and_says_what_it_checked(self):
        with tree() as built:
            code, output = run_main(evborders.main, ["--root", built.root])
            self.assertEqual(code, evlock.EXIT_CLEAN, output)
            self.assertIn("18 packages with 42 targets (1 test kits), 3 glue files, 5 catalog directories checked, the largest "
                          "package lib/rt/evdecl with 262 code lines", output)
            self.assertIn("2 legacy packages under systems/oldclub, lib/rt/rx not checked; 0 findings", output)

    def test_a_runtime_package_is_checked_and_a_legacy_one_counted(self):
        self.assertEqual(evborders.place_of("lib/rt/evstep").kind, "runtime")
        self.assertEqual(evborders.place_of("lib/rt/evstep/sub").kind, "runtime")
        self.assertEqual(evborders.place_of("lib/rt").kind, "unknown")
        with tree([library_dep("lib/rt/rx/BUCK", '"//lib/io/posix_fs:posix_fs"]', "//systems/demo_tally/system:x")]) \
                as built:
            findings, notes = evborders.run(built.root)
            self.assertEqual(findings, [])
            self.assertIn("2 legacy packages under systems/oldclub, lib/rt/rx not checked", notes[-1])

    def test_a_test_kit_is_a_library_made_only_of_tests_files(self):
        with tree() as built:
            kits = [(target.package, target.name) for package in ("lib/rt/evstep", "lib/rt/evdecl")
                    for target in evborders.parse_buck(built.root, package) if target.kit]
        self.assertEqual(kits, [("lib/rt/evstep", "kit")])
        self.assertEqual(evborders.label_target(":kit", "lib/rt/evstep"), ("lib/rt/evstep", "kit"))
        self.assertEqual(evborders.label_target("//lib/rt/evstep", "lib/x"), ("lib/rt/evstep", "evstep"))
        self.assertIsNone(evborders.label_target("gate//ctest:ctest", "lib/x"))

    def test_a_finding_names_a_system_by_the_name_the_scope_file_gives_it(self):
        with tree([counter_test_dep("//systems/demo_kiosk/desk/desk:desk")]) as built:
            self.assertEqual([finding.detail for finding in evborders.run(built.root)[0]],
                             ["counter_test depends on //systems/demo_kiosk/desk/desk:desk: a module of system 'kiosk'"])

    def test_module_too_large_names_the_package_and_its_count(self):
        with tree(sized(EVSTEP, 2001, "evstep")) as built:
            findings = evborders.run(built.root)[0]
            self.assertEqual([(finding.where, finding.detail.split(",")[0]) for finding in findings],
                             [(EVSTEP, "2001 code lines")])
        with tree(sized(EVSTEP, 2000, "evstep")) as built:
            self.assertEqual(evborders.code_lines(built.root, EVSTEP), 2000)

    def test_a_code_line_is_one_with_text_once_comments_are_blanked(self):
        text = ('/* one\n   two */ int kept;\n// gone\n\n   \nchar quote = \'"\'; /* x "y" */\n'
                'const char *text = "/* not a comment */";\n/* a\n b */\n')
        with tree([("write", f"{EVSTEP}/src/evstep_lines.c", text)]) as built:
            self.assertEqual(evborders.code_lines(built.root, EVSTEP), 3)

    def test_passing_twins_pass(self):
        for position, edits in enumerate(PASSING):
            with self.subTest(case=position), tree(edits) as built:
                self.assertEqual(evborders.run(built.root)[0], [])

    def test_a_module_inside_a_library_is_generic_and_deeper_is_not(self):
        self.assertEqual(evborders.place_of("lib/mod/mcpserve/reply").kind, "generic")
        self.assertEqual(evborders.place_of("lib/mod/signin/fetch").kind, "generic")
        self.assertEqual(evborders.place_of("lib/mod/signin/catalog").kind, "library-catalog")
        self.assertEqual(evborders.place_of("lib/mod/signin/fetch/more").kind, "unknown")

    def test_a_star_matches_exactly_one_path_part(self):
        self.assertTrue(evborders.allowed_by("lib/mod/people/catalog", ["lib/mod/*/catalog"]))
        self.assertTrue(evborders.allowed_by("lib/mod/people/catalog/sub", ["lib/mod/*/catalog"]))
        self.assertFalse(evborders.allowed_by("lib/mod/people/extra/catalog", ["lib/mod/*/catalog"]))
        self.assertFalse(evborders.allowed_by("lib/mod/catalog", ["lib/mod/*/catalog"]))
        self.assertFalse(evborders.allowed_by("lib/formats", ["lib/fmt"]))

    def test_an_application_not_yet_present_is_named_as_not_checked(self):
        with tree([("rmtree", "apps")]) as built:
            code, output = run_main(evborders.main, ["--root", built.root])
            self.assertEqual(code, evlock.EXIT_CLEAN, output)
            self.assertIn("application 'demo': apps/demo not present, not checked", output)


def basename_findings(edits):
    with tree(edits) as built:
        return [finding for finding in evborders.run(built.root)[0] if finding.name == "module-basename-twice"]


HELPER = "systems/demo_tally/counts/format"
HELPER_BUCK = ('load("@gate//rules:c.bzl", "c_library")\n\nc_library(\n    name = "format",\n    srcs = glob(["src/*.c"]),\n'
               '    headers = ["format.h"],\n    deps = ["//lib/base/core:core"],\n    visibility = ["PUBLIC"],\n)\n')
HELPER_FILES = [("write", f"{HELPER}/BUCK", HELPER_BUCK), ("write", f"{HELPER}/format.h", "int format_line(void);\n"),
                ("write", f"{HELPER}/src/format.c", "int format_line(void) {\n    return 1;\n}\n")]
HELPER_LABEL = "//systems/demo_tally/counts/format:format"
DESK_BUCK = "systems/demo_kiosk/desk/desk/BUCK"
DESK_DEPS = 'deps = ["//lib/rt/evcontract:evcontract"],'
APP_DEPS = "exported_deps = [\"//lib/rt/evdecl:evdecl\"],"


OWN_CATALOG = "//systems/demo_tally/counts/catalog:catalog"
COUNTS_HEADER = "systems/demo_tally/counts/catalog/counts_catalog.h"
COUNTS_SOURCE = "systems/demo_tally/counts/catalog/counts_catalog.c"
OTHER_CATALOG_BUCK = 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(name = "catalog", srcs = [], deps = [])\n'


def helper_dep(label):
    return edit(f"{HELPER}/BUCK", 'deps = ["//lib/base/core:core"]', f'deps = ["//lib/base/core:core", "{label}"]')


def helper_source(text):
    return ("write", f"{HELPER}/src/format.c", text)


def in_catalog(text):
    return edit(COUNTS_HEADER, "extern const ev_catalog counts_catalog;", f"extern const ev_catalog counts_catalog;\n{text}")


def helper_findings(edits):
    with tree(HELPER_FILES + edits) as built:
        return evborders.run(built.root)[0]


class Helper(unittest.TestCase):

    def test_a_package_with_a_header_and_no_glue_or_descriptor_is_a_helper(self):
        with tree(HELPER_FILES) as built:
            self.assertEqual(evborders.run(built.root)[0], [])
            self.assertEqual(evborders.place_of(HELPER).kind, "helper")

    def test_a_module_of_its_subsystem_and_its_tests_may_use_a_helper(self):
        edits = [counter_dep(HELPER_LABEL), counter_test_dep(HELPER_LABEL)]
        self.assertEqual(helper_findings(edits), [])

    def test_a_package_with_a_glue_file_is_still_a_module(self):
        edits = [("write", f"{HELPER}/src/format_glue.c", "int format_glue_line(void);\n")]
        findings = helper_findings(edits)
        self.assertEqual(names(findings), {"glue-shape"}, findings)

    def test_a_package_defining_an_ev_module_without_glue_is_still_a_module(self):
        edits = [("write", f"{HELPER}/src/format_module.c", "const ev_module format_module = {0};\n")]
        self.assertIn("glue-shape", names(helper_findings(edits)))

    def test_an_ev_module_in_a_comment_or_a_string_is_no_definition(self):
        edits = [("write", f"{HELPER}/src/format_note.c", '/* an ev_module */\nconst char *format_note = "ev_module";\n')]
        self.assertEqual(helper_findings(edits), [])

    def test_a_module_of_another_subsystem_or_system_using_a_helper_is_helper_used_outside(self):
        for edit_ in (add_dep(DESK_BUCK, DESK_DEPS, HELPER_LABEL), add_dep(APP_BUCK, APP_DEPS, HELPER_LABEL)):
            findings = helper_findings([edit_])
            self.assertIn("helper-used-outside", names(findings), findings)

    def test_a_helper_may_use_the_types_and_constants_of_its_own_subsystems_catalog(self):
        self.assertEqual(helper_findings([helper_dep(OWN_CATALOG), helper_source(
            "counts_added format_added = {.counter = COUNTS_REFUSED_FULL};\n")]), [])

    def test_a_helper_calling_a_function_of_the_catalog_is_helper_uses_catalog_table(self):
        for declared in ("bool counts_valid(uint32_t counter);", "static inline bool counts_valid(uint32_t counter) { return counter > 0; }",
                         "extern bool (*counts_valid)(uint32_t counter);",
                         "__attribute__((warn_unused_result)) bool counts_valid(uint32_t counter);",
                         "__attribute__((format(printf, 1, 2))) extern bool counts_valid(const char *words, ...);"):
            findings = helper_findings([helper_dep(OWN_CATALOG), in_catalog(declared),
                                        helper_source("int format_line(void) {\n    return counts_valid(1);\n}\n")])
            self.assertEqual([(found.name, found.where) for found in findings],
                             [("helper-uses-catalog-table", f"{HELPER}/src/format.c:2")], findings)

    def test_a_helper_naming_a_table_of_the_catalog_is_helper_uses_catalog_table(self):
        for name in ("counts_add_entry", "counts_catalog", "counts_rows", "counts_row"):
            findings = helper_findings([
                helper_dep(OWN_CATALOG), in_catalog("extern const uint32_t counts_rows[4], counts_row;"),
                helper_source(f"const void *format_table(void) {{\n    return &{name};\n}}\n")])
            self.assertEqual(names(findings), {"helper-uses-catalog-table"}, (name, findings))

    def test_a_table_the_helper_declares_itself_from_the_catalogs_source_is_helper_uses_catalog_table(self):
        edits = [edit(COUNTS_SOURCE, "const ev_entry counts_add_entry", "const uint32_t counts_hidden[1] = {1};\n\nconst ev_entry counts_add_entry"),
                 helper_source("extern const uint32_t counts_hidden[1];\n")]
        self.assertEqual(names(helper_findings(edits)), {"helper-uses-catalog-table"})

    def test_a_helper_naming_another_catalogs_table_without_the_dependency_is_helper_uses_catalog_table(self):
        self.assertEqual(names(helper_findings([helper_source("extern const ev_catalog desk_catalog;\n")])),
                         {"helper-uses-catalog-table"})

    def test_an_attribute_is_the_name_of_nothing(self):
        edits = [helper_dep(OWN_CATALOG), in_catalog("__attribute__((warn_unused_result)) bool counts_valid(uint32_t counter);"),
                 ("write", f"{HELPER}/format.h", "#include <stdint.h>\n\n__attribute__((warn_unused_result)) uint32_t format_line(uint32_t counter);\n")]
        self.assertEqual(helper_findings(edits), [])

    def test_a_catalogs_scalar_constant_type_or_static_name_is_no_table(self):
        edits = [helper_dep(OWN_CATALOG),
                 in_catalog("static const uint32_t COUNTS_LOCAL = (1u << 31);\nstruct counts_open;\nstruct counts_held { uint32_t counter; };"),
                 edit(COUNTS_SOURCE, "const ev_entry counts_add_entry", "static int counts_private(void) { return 1; }\n\nconst ev_entry counts_add_entry"),
                 helper_source("struct counts_open;\nstruct counts_held format_held = {.counter = COUNTS_LOCAL};\nint counts_private;\n")]
        self.assertEqual(helper_findings(edits), [])

    def test_a_catalogs_table_named_in_a_comment_or_a_string_is_no_use(self):
        self.assertEqual(helper_findings([helper_dep(OWN_CATALOG), helper_source(
            '/* counts_add_entry\n   counts_catalog */\nconst char *format_note = "counts_catalog";\n')]), [])

    def test_a_module_may_still_name_its_catalogs_tables(self):
        edits = [("write", f"{COUNTER}/src/counter_more.c", "extern const ev_catalog counts_catalog;\n")]
        self.assertEqual(helper_findings(edits), [])

    def test_a_helper_depending_on_anything_else_of_a_system_is_helper_depends_on_module(self):
        other = [("write", "systems/demo_tally/other/catalog/BUCK", OTHER_CATALOG_BUCK)]
        for label, more in (("//systems/demo_tally/counts/counter:counter", []), ("//systems/demo_tally/other/catalog:catalog", other),
                            ("//systems/demo_kiosk/desk/catalog:catalog", []), ("//systems/demo_kiosk/foreign:foreign", []),
                            ("//systems/demo_tally/system:tally", [])):
            findings = helper_findings(more + [helper_dep(label)])
            self.assertIn("helper-depends-on-module", names(findings), (label, findings))
            self.assertEqual([found.name for found in findings if found.where.startswith(HELPER)],
                             ["helper-depends-on-module"], (label, findings))

    def test_a_helper_may_depend_on_a_lib_library_and_its_own_test_may_use_a_catalog(self):
        edits = [("edit", f"{HELPER}/BUCK", "\n)\n", "\n)\n\nc_library(name = \"bench\", srcs = [\"tests/bench.c\"], "
                  "headers = [\"tests/bench.h\"], deps = [\":format\", \"//systems/demo_tally/counts/catalog:catalog\"])\n"),
                 ("write", f"{HELPER}/tests/bench.c", "int bench;\n"), ("write", f"{HELPER}/tests/bench.h", "extern int bench;\n")]
        self.assertEqual(helper_findings(edits), [])


TEXTKIT = "systems/demo_tally/shared/textkit"
TEXTKIT_DEPS = 'deps = ["//lib/base/core:core", "//lib/ds/textfind:textfind"]'
TEXTKIT_BUCK = ('load("@gate//rules:c.bzl", "c_library", "c_test")\n\nc_library(\n    name = "textkit",\n'
                '    srcs = glob(["src/*.c"]),\n    headers = ["textkit.h"],\n    ' + TEXTKIT_DEPS + ',\n'
                '    visibility = ["PUBLIC"],\n)\n\nc_test(\n    name = "textkit_test",\n'
                '    srcs = ["tests/textkit_test.c"],\n    deps = [":textkit", "//lib/rt/evtest:evtest"],\n)\n')
TEXTKIT_FILES = [("write", f"{TEXTKIT}/BUCK", TEXTKIT_BUCK), ("write", f"{TEXTKIT}/textkit.h", "int textkit_find(void);\n"),
                 ("write", f"{TEXTKIT}/src/textkit.c", "int textkit_find(void) {\n    return 1;\n}\n"),
                 ("write", f"{TEXTKIT}/tests/textkit_test.c", "int main(void) {\n    return 0;\n}\n")]
TEXTKIT_LABEL = "//systems/demo_tally/shared/textkit:textkit"
OTHER_HELPER = "systems/demo_tally/other/joiner"
OTHER_HELPER_FILES = [("write", f"{OTHER_HELPER}/BUCK", HELPER_BUCK.replace("format", "joiner").replace(
                          '"//lib/base/core:core"', f'"//lib/base/core:core", "{TEXTKIT_LABEL}"')),
                      ("write", f"{OTHER_HELPER}/joiner.h", "int joiner_line(void);\n"),
                      ("write", f"{OTHER_HELPER}/src/joiner.c", "int joiner_line(void) {\n    return 1;\n}\n")]
USERS = [counter_dep(TEXTKIT_LABEL)] + OTHER_HELPER_FILES


def textkit_dep(label):
    return edit(f"{TEXTKIT}/BUCK", TEXTKIT_DEPS, TEXTKIT_DEPS[:-1] + f', "{label}"]')


def textkit_findings(edits):
    with tree(TEXTKIT_FILES + edits) as built:
        return evborders.run(built.root)[0]


class SharedHelper(unittest.TestCase):

    def test_a_glueless_shared_package_on_pure_libraries_serves_two_subsystems_of_its_system(self):
        with tree(TEXTKIT_FILES + USERS) as built:
            self.assertEqual(evborders.run(built.root)[0], [])
            self.assertEqual(evborders.place_of(TEXTKIT).kind, "shared-helper")
            self.assertEqual(evborders.place_of(OTHER_HELPER).kind, "helper")

    def test_a_dependency_on_a_runtime_or_event_package_keeps_it_a_module_without_glue(self):
        for label, more in (("//lib/rt/evhost:evhost", {"module-reaches-host"}), ("//lib/rt/evdecl:evdecl", set()),
                            ("//lib/mod/roll:roll", {"module-reaches-host"}), ("//lib/mod/roll/catalog:catalog", set()),
                            ("//lib/view/rows:rows", set()), ("//lib/drv/loop:loop", {"module-reaches-host"}),
                            ("//systems/demo_tally/counts/counter:counter", set()),
                            ("//systems/demo_tally/counts/catalog:catalog", set()),
                            ("//systems/demo_tally/foreign:foreign", set())):
            with self.subTest(label=label):
                findings = textkit_findings(USERS + [textkit_dep(label)])
                self.assertEqual(names(findings), {"glue-shape"} | more, findings)
                shape = [finding.detail for finding in findings if finding.name == "glue-shape"]
                self.assertEqual(shape, [f"module has no src/textkit_glue.c, and is no pure shared helper (ruling "
                                         f"BU1a): it depends on {label}"])

    def test_a_catalog_or_a_lock_in_the_package_keeps_it_a_module_without_glue(self):
        for path in (f"{TEXTKIT}/catalog/textkit_catalog.c", f"{TEXTKIT}/textkit.lock", f"{TEXTKIT}/tests/old.lock"):
            with self.subTest(path=path):
                findings = textkit_findings(USERS + [("write", path, "int x;\n")])
                self.assertEqual(names(findings), {"glue-shape"}, findings)
                self.assertIn("it holds a catalog or a .lock file", findings[0].detail)

    def test_a_shared_helper_used_from_another_system_or_the_application_is_shared_helper_used_outside(self):
        for edit_ in (add_dep(DESK_BUCK, DESK_DEPS, TEXTKIT_LABEL), add_dep(APP_BUCK, APP_DEPS, TEXTKIT_LABEL)):
            with self.subTest(edit=edit_[1]):
                findings = textkit_findings([edit_])
                self.assertEqual(names(findings), {"shared-helper-used-outside"}, findings)

    def test_a_shared_helper_may_use_a_pure_shared_helper_of_its_system_and_not_an_impure_one(self):
        textmore = "systems/demo_tally/shared/textmore"
        more = [("write", f"{textmore}/BUCK", STRAY_BUCK.replace("deps = []", f'deps = ["{TEXTKIT_LABEL}"]')),
                ("write", f"{textmore}/stray.c", "int textmore;\n")]
        self.assertEqual(textkit_findings(more), [])
        findings = textkit_findings(more + [textkit_dep("//lib/rt/evdecl:evdecl")])
        self.assertEqual(sorted(finding.where for finding in findings),
                         [TEXTKIT, textmore], findings)
        self.assertEqual(names(findings), {"glue-shape"})

    def test_a_shared_package_neither_module_with_glue_nor_pure_helper_is_glue_shape(self):
        findings = textkit_findings([("write", f"{TEXTKIT}/src/textkit_glue_2.c", "#include <stddef.h>\n")])
        self.assertIn("glue-shape", names(findings), findings)
        self.assertIn("it has a glue file in src/", " ".join(finding.detail for finding in findings))
        descriptor = "const ev_module textkit_module = {0};\n"
        findings = textkit_findings([("write", f"{TEXTKIT}/src/textkit_module.c", descriptor)])
        self.assertIn("glue-shape", names(findings), findings)


class BasenameTwice(unittest.TestCase):

    def test_two_modules_with_one_name_are_refused(self):
        for package in ("systems/demo_kiosk/desk/counter", "systems/demo_tally/shared/counter",
                        "systems/demo_tally/other/counter", "lib/mod/roll/counter"):
            with self.subTest(package=package):
                findings = basename_findings([("write", f"{package}/BUCK", STRAY_BUCK)])
                self.assertEqual(len(findings), 1, findings)
                self.assertIn(package, findings[0].detail)
                self.assertIn(COUNTER, findings[0].detail)

    def test_a_module_named_like_a_library_is_refused(self):
        for package in ("systems/demo_tally/counts/roll", "systems/demo_kiosk/shared/roll", "lib/mod/probe/roll"):
            with self.subTest(package=package):
                findings = basename_findings([("write", f"{package}/BUCK", STRAY_BUCK)])
                self.assertEqual(len(findings), 1, findings)
                self.assertIn("lib/mod/roll", findings[0].detail)
                self.assertIn(package, findings[0].detail)

    def test_a_catalog_or_system_directory_is_not_a_module(self):
        extra = [("write", f"{package}/BUCK", STRAY_BUCK) for package in
                 ("systems/demo_kiosk/other/catalog", "systems/demo_tally/other/catalog",
                  "systems/demo_tally/foreign", "lib/mod/probe/catalog", "lib/mod/other/catalog")]
        self.assertEqual(basename_findings(extra), [])

    def test_a_legacy_or_foreign_application_package_is_not_counted(self):
        extra = [("write", "systems/oldclub/base/counter/BUCK", STRAY_BUCK),
                 ("write", "systems/stray/part/counter/BUCK", STRAY_BUCK)]
        self.assertEqual(basename_findings(extra), [])

    def test_the_demo_passes(self):
        with tree() as built:
            findings = evborders.run(built.root)[0]
            self.assertNotIn("module-basename-twice", names(findings))
            self.assertEqual(findings, [])


MEMBER_TEXT = """#include <stddef.h>
#include <string.h>

#include "lib/mod/roll/src/roll_glue.h"

static void roll_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    roll_on_started(view, head, &event, out);
}

static const ev_entry *const roll_slots[] = {&roll_present_entry};

static const ev_emit roll_started_emits[] = {
    {.kind = ROLL_SLOT_PRESENT, .most = 1, .entry = &roll_present_entry},
};

static const ev_handler roll_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = roll_thunk_started, .emits = roll_started_emits, .emit_count = 1},
};

static const ev_selector roll_selectors[] = {
    {.name = "roll.label", .offset = offsetof(roll_state, label), .bytes = sizeof(roll_label)},
};

static const ev_read roll_reads[] = {
    {.selector = "roll.label", .bytes = sizeof(roll_label)},
};

const ev_module roll_NUMBER_module = {
    .name = "roll.call",
    .handlers = roll_handlers,
    .handler_count = sizeof roll_handlers / sizeof roll_handlers[0],
    .reads = roll_reads,
    .read_count = sizeof roll_reads / sizeof roll_reads[0],
    .selectors = roll_selectors,
    .selector_count = sizeof roll_selectors / sizeof roll_selectors[0],
    .slots = roll_slots,
    .slot_count = sizeof roll_slots / sizeof roll_slots[0],
    .state_bytes = sizeof(roll_state),
};
"""
ROLL_MEMBER_TWO = "lib/mod/roll/src/roll_glue_2.c"
SLOT_ENUM = "enum { ROLL_SLOT_OTHER = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2 };\n"
ACCESSOR = ("const roll_label *roll_read_other(const ev_view *view) {\n"
            "    return ev_view_state(view, 0, sizeof(roll_label));\n}\n")
EMIT_FUNCTION = ("bool roll_emit_other(ev_out *out, const roll_present *event) {\n"
                 "    unsigned char *payload = ev_reserve(out, ROLL_SLOT_PRESENT, sizeof *event);\n"
                 "    if (payload == NULL) return false;\n    memcpy(payload, event, sizeof *event);\n"
                 "    ev_commit(out);\n    return true;\n}\n")
DECLARATIONS = ("const ev_module {0}_extra_module = {{0}};", "static const ev_handler {0}_extra_handlers[] = {{{{0}}}};",
                "static const ev_fold {0}_extra_folds[] = {{{{0}}}};", "static const ev_selector {0}_extra_selectors[] = {{{{0}}}};",
                "static const ev_read {0}_extra_reads[] = {{{{0}}}};", "static const ev_emit {0}_extra_emits[] = {{{{0}}}};",
                "static const ev_entry *const {0}_extra_slots[] = {{NULL}};")
POOL = "systems/demo_tally/shared/pool"


def member(number, replacements=()):
    text = MEMBER_TEXT.replace("NUMBER", str(number))
    for old, new in replacements:
        assert text.count(old) == 1, old
        text = text.replace(old, new)
    return ("write", f"lib/mod/roll/src/roll_glue_{number}.c", text)


def family(*numbers):
    return [member(number) for number in numbers]


def found(edits):
    with tree(edits) as built:
        return evborders.run(built.root)[0]


def pool():
    return [("write", f"{POOL}/BUCK", STRAY_BUCK), ("write", f"{POOL}/src/pool_glue.c", "#include <stddef.h>\n")]


def extra_source(package, name, text):
    return [("write", f"{package}/src/{name}_extra.c", f"#include <stddef.h>\n\n{text}\n")]


class Family(unittest.TestCase):

    def only(self, finding, edits):
        findings = found(edits)
        self.assertEqual(names(findings), {finding}, findings)

    def test_a_numbered_family_is_checked_like_the_first_glue(self):
        self.assertEqual(found(family(2, 3)), [])
        with tree(family(2, 3)) as built:
            self.assertIn("5 glue files", run_main(evborders.main, ["--root", built.root])[1])

    def test_a_member_thunk_of_the_wrong_type_is_thunk_entry_mismatch(self):
        self.only("thunk-entry-mismatch", [family(2)[0], member(3, [("    ev_started event;", "    roll_present event;")])])

    def test_a_member_descriptor_named_like_the_first_is_glue_shape(self):
        self.only("glue-shape", [member(2, [("roll_2_module", "roll_module")])])

    def test_a_member_descriptor_with_another_number_is_glue_shape(self):
        self.only("glue-shape", [member(2, [("roll_2_module", "roll_3_module")])])

    def test_an_accessor_emit_function_or_slot_enum_in_a_member_is_glue_shape(self):
        for extra, raw in ((SLOT_ENUM, set()), (ACCESSOR, {"raw-contract-call"}), (EMIT_FUNCTION, {"raw-contract-call"})):
            with self.subTest(extra=extra[:30]):
                findings = found([("write", ROLL_MEMBER_TWO, member(2)[2] + "\n" + extra)])
                self.assertEqual(names(findings), {"glue-shape"} | raw, findings)

    def test_a_member_read_row_that_disagrees_with_an_accessor_is_glue_read_mismatch(self):
        row = (".bytes = sizeof(roll_label)},\n};\n\nconst ev_module", ".bytes = sizeof(roll_state)},\n};\n\nconst ev_module")
        self.only("glue-read-mismatch", [member(2, [row])])

    def test_a_member_without_the_emit_row_of_a_reserved_kind_is_glue_emit_undeclared(self):
        self.only("glue-emit-undeclared", [member(2, [(".kind = ROLL_SLOT_PRESENT", ".kind = EV_KIND_STARTED")])])

    def test_a_member_without_the_null_emit_row_is_glue_emit_undeclared(self):
        self.only("glue-emit-undeclared", open_slot() + family(2))
        self.assertEqual(found(open_slot() + [member(2, [(ROLL_EMIT_LINE, ROLL_EMIT_LINE + "\n    {.kind = ROLL_SLOT_PRESENT, "
                                                                           ".most = 1, .entry = NULL},")])]), [])

    def test_an_absolute_kind_in_a_generic_member_is_generic_absolute_kind(self):
        row = (ROLL_EMIT_LINE, ROLL_EMIT_LINE + "\n    {.kind = 4099, .most = 1, .entry = &roll_present_entry},")
        self.only("generic-absolute-kind", [member(2, [row])])

    def test_a_gap_a_leading_zero_member_one_or_seventeen_is_glue_shape(self):
        cases = [family(3), family(2, 4), [member(2), ("write", "lib/mod/roll/src/roll_glue_02.c", "")],
                 [("write", "lib/mod/roll/src/roll_glue_1.c", "")], [("write", "lib/mod/roll/src/roll_glue_17.c", "")],
                 [("write", "lib/mod/roll/src/roll_glue_x.c", "")]]
        for position, edits in enumerate(cases):
            with self.subTest(case=position):
                self.only("glue-shape", edits)

    def test_a_family_of_sixteen_members_is_the_largest(self):
        self.assertEqual(found(family(*range(2, 17))), [])

    def test_a_family_without_the_first_glue_is_glue_shape(self):
        self.only("glue-shape", [("remove", ROLL_GLUE)] + family(2))


class NamedReadRow(unittest.TestCase):
    """An accessor may name its read row, and a name proves as much about the row as its number."""

    def refused(self, finding, detail, edits):
        findings = found(edits)
        self.assertEqual(names(findings), {finding}, findings)
        self.assertIn(detail, " ".join(one.detail for one in findings))

    def test_the_accessors_own_name_passes_from_each_own_header(self):
        for path in (COUNTER_GLUE_HEADER, COUNTER_HEADER, COUNTS_HEADER):
            for text in (READ_ENUM, f"enum {{\n    COUNTER_READ_FIRST = 7, /* one */\n    {READ_NAME} = 0,\n}};\n"):
                with self.subTest(path=path, text=text):
                    self.assertEqual(found(named_read(in_header(path, text))), [])

    def test_the_second_row_is_found_by_its_name(self):
        rows = edit(COUNTER_GLUE, READ_TABLE, READ_TABLE.replace("totals", "state") + READ_TABLE)
        self.assertEqual(found(named_read(rows, in_header(COUNTER_GLUE_HEADER, READ_ENUM.replace("0", "1")))), [])
        self.refused("glue-read-mismatch", f"read row {READ_NAME} does not say sizeof(counter_totals)",
                     named_read(rows, in_header(COUNTER_GLUE_HEADER, READ_ENUM)))

    def test_a_name_with_another_value_is_refused(self):
        for value in ("1", "7"):
            with self.subTest(value=value):
                self.refused("glue-read-mismatch", f"read row {READ_NAME} does not say",
                             named_read(in_header(COUNTER_GLUE_HEADER, READ_ENUM.replace("0", value))))

    def test_a_wrong_name_is_refused_also_with_the_right_value(self):
        for name in ("COUNTER_READ_OTHER", "COUNTER_FIRST", "ROLL_READ_TOTALS", "counter_read_totals", "0u"):
            with self.subTest(name=name):
                self.refused("glue-read-mismatch", f"'{name}' is neither a row number nor {READ_NAME}",
                             named_read(in_header(COUNTER_GLUE_HEADER, READ_ENUM.replace(READ_NAME, name)), name=name))

    def test_a_name_no_header_defines_is_refused(self):
        self.refused("glue-read-mismatch", "stands 0 times", named_read())
        self.refused("glue-read-mismatch", "stands 0 times", named_read(in_header(COUNTER_GLUE_HEADER, f"/* {READ_ENUM} */")))
        self.refused("glue-read-mismatch", "stands 0 times",
                     named_read(("write", f"{COUNTER}/src/counter_unseen.h", READ_ENUM)))

    def test_a_name_of_a_header_that_is_not_the_modules_own_is_refused(self):
        self.refused("glue-read-mismatch", "no plainly numbered enumerator of an own header or catalog",
                     named_read(in_header("lib/rt/evcontract/evcontract.h", READ_ENUM)))

    def test_a_name_that_is_no_plainly_numbered_enumerator_is_refused(self):
        for text in (f"enum {{ {READ_NAME} }};", f"enum {{ {READ_NAME} = 1 - 1 }};", f"enum {{ {READ_NAME} = COUNTS_SCOPE }};",
                     f"enum {{ {READ_NAME} = 0u }};", f"enum {{ {READ_NAME} = 00 }};", f"#define {READ_NAME} 0",
                     f"static const uint32_t {READ_NAME} = 0;", f"extern uint32_t {READ_NAME};"):
            with self.subTest(text=text):
                self.refused("glue-read-mismatch", "no plainly numbered enumerator",
                             named_read(in_header(COUNTER_GLUE_HEADER, text)))

    def test_a_name_with_a_second_meaning_is_refused(self):
        for path, text in ((COUNTER_HEADER, f"#define {READ_NAME} 1"), (COUNTER_HEADER, READ_ENUM.replace("0", "1")),
                           ("lib/rt/evcontract/evcontract.h", f"#define {READ_NAME} 1"),
                           (COUNTS_HEADER, f"#undef {READ_NAME}")):
            with self.subTest(path=path, text=text):
                self.refused("glue-read-mismatch", "stands 2 times",
                             named_read(in_header(COUNTER_GLUE_HEADER, READ_ENUM), in_header(path, text)))
        both = f"#ifdef COUNTER_LATE\n{READ_ENUM}#else\n{READ_ENUM.replace('0', '1')}#endif\n"
        self.refused("glue-read-mismatch", "stands 2 times", named_read(in_header(COUNTER_GLUE_HEADER, both)))

    def test_a_name_is_refused_while_two_rows_hold_the_same_type(self):
        rows = edit(COUNTER_GLUE, READ_TABLE, READ_TABLE + READ_TABLE.replace("counts.totals", "counts.later"))
        self.refused("glue-read-mismatch", "one of several read rows of counter_totals",
                     named_read(rows, in_header(COUNTER_GLUE_HEADER, READ_ENUM)))
        self.assertEqual(found([rows]), [])

    def test_an_expression_is_glue_shape(self):
        for name in (f"{READ_NAME} + 0", f"({READ_NAME})", f"(uint32_t){READ_NAME}", "1 - 1", "sizeof(char) - 1", "-0"):
            with self.subTest(name=name):
                self.refused("glue-shape", "not a glue item of section 5.2",
                             named_read(in_header(COUNTER_GLUE_HEADER, READ_ENUM), name=name))

    def test_a_member_whose_row_disagrees_with_the_name_is_refused(self):
        enum = in_header("lib/mod/roll/src/roll_glue.h", "enum { ROLL_READ_LABEL = 0 };\n")
        named = [edit(ROLL_GLUE, "ev_view_state(view, 0,", "ev_view_state(view, ROLL_READ_LABEL,"), enum]
        row = (".bytes = sizeof(roll_label)},\n};\n\nconst ev_module", ".bytes = sizeof(roll_state)},\n};\n\nconst ev_module")
        self.assertEqual(found(named + family(2)), [])
        self.refused("glue-read-mismatch", "read row ROLL_READ_LABEL does not say", named + [member(2, [row])])


class DeclarationOutsideGlue(unittest.TestCase):

    def places(self):
        return [(COUNTER, "counter", []), (POOL, "pool", pool()), ("lib/mod/roll", "roll", [])]

    def test_a_descriptor_or_table_outside_glue_is_reported(self):
        for package, word, base in self.places():
            for text in DECLARATIONS:
                with self.subTest(package=package, text=text[:30]):
                    findings = found(base + extra_source(package, word, text.format(word)))
                    self.assertEqual([finding.name for finding in findings], ["declaration-outside-glue"], findings)
                    self.assertEqual(findings[0].where.split(":")[0], f"{package}/src/{word}_extra.c")

    def test_the_passing_twin_of_each_place_has_no_finding(self):
        for _, _, base in self.places():
            self.assertEqual(found(base), [])

    def test_an_extern_declaration_is_not_reported(self):
        texts = ["extern const ev_module counter_extra_module;", "extern const ev_entry *const counter_slots[];",
                 "const ev_module *counter_pointer(void);", "static const ev_handler *counter_row;"]
        for text in texts:
            with self.subTest(text=text):
                self.assertEqual(found(extra_source(COUNTER, "counter", text)), [])
                self.assertEqual(found([("write", f"{COUNTER}/counter_extra.h", text + "\n")]), [])

    def test_a_declaration_in_a_header_of_a_module_is_reported(self):
        findings = found([("write", f"{COUNTER}/counter_extra.h", DECLARATIONS[0].format("counter") + "\n")])
        self.assertEqual(names(findings), {"declaration-outside-glue"})

    def test_tests_catalogs_system_declarations_and_apps_are_not_reported(self):
        text = DECLARATIONS[0].format("other") + "\n" + DECLARATIONS[6].format("other") + "\n"
        places = [f"{COUNTER}/tests/other_test.c", "systems/demo_tally/counts/catalog/other.c",
                  "systems/demo_tally/system/other.c", "apps/demo/app/other.c", "lib/mod/roll/catalog/other.c",
                  "lib/mod/roll/tests/other_test.c"]
        for path in places:
            with self.subTest(path=path):
                self.assertEqual(found([("write", path, text)]), [])


class FailsClosed(unittest.TestCase):

    def test_a_package_source_that_is_not_utf8_is_an_error(self):
        with tree() as built:
            with open(built.path(f"{EVSTEP}/evstep.h"), "wb") as handle:
                handle.write(b"int evstep_\xe9;\n")
            code, output = run_main(evborders.main, ["--root", built.root])
            self.assertEqual(code, evlock.EXIT_ERROR, output)
            self.assertIn("not UTF-8 text", output)

    def test_inputs_it_cannot_read_or_understand_are_errors(self):
        for position, edits in enumerate(INPUT_ERRORS):
            with self.subTest(case=position), tree(edits) as built:
                code, output = run_main(evborders.main, ["--root", built.root])
                self.assertEqual(code, evlock.EXIT_ERROR, output)
                self.assertIn("evborders: error:", output)


if __name__ == "__main__":
    unittest.main()
