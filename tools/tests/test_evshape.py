"""Tests of tools/evshape.py: it reaches what is reachable and says what it cannot read; every kind of change of the boundary changes the
file; this repository's file is current."""

import contextlib
import io
import os
import sys
import tempfile
import unittest
from unittest import mock

from fixturetree import REPOSITORY
import evshape

READER = "lib/drv/rootsample/src/rootsample.c"
BASE = {
    evshape.START_HEADER: """#ifndef ROOT_H
#define ROOT_H
#include <stdint.h>
#include "lib/page.h"
#include "lib/codes.h"
struct root_memory;
struct root_crew;
struct root_wiring;
struct root_wish;
typedef struct root_binding { uint16_t system; uint16_t kind; uint8_t driver; uint8_t rows; uint8_t key[KEY_BYTES]; } root_binding; /* struct unseen { int one; }; */
typedef bool (*root_check_fn)(void *context, const root_problem *problem);
typedef struct root_config {
    const root_binding *bindings;
    root_check_fn check;
    const page *pages[PAGES];
    void (*told)(const struct root_memory *memory, struct root_crew *crew, struct root_wiring *wiring, const struct root_wish *wish);
} root_config;
static inline int32_t root_sum(int32_t left, int32_t right) { return left + right; }
int32_t root_main(const root_config *config);
#endif
""",
    "lib/page.h": """typedef enum { PAGE_PLAIN = 0, PAGE_WIDE } page_form;
typedef struct root_problem { char *text; } root_problem;
typedef struct store secrets;
struct store { uint32_t first; uint32_t second; };
typedef struct page { page_form form; page_file *files; secrets *held; } page;
typedef struct page_file { const char *name; const char *type; } page_file;
typedef struct far_away { uint8_t byte; } far_away;
""",
    "lib/codes.h": "enum { DRIVER_CLOCK = 1, DRIVER_BLOBS };\nenum { KEY_BYTES = 2 * HALF };\nenum { HALF = 4 };\nenum { UNUSED = 9 };\n",
    "lib/keys.h": "typedef struct keys { uint32_t age; uint32_t seen; } keys;\n",
    READER: """#include "lib/keys.h"
const keys *keys_of(void *memory) { return root_state_named(memory, "sample.keys", sizeof(keys)); }
""",
}
CODES = {"root_binding.driver": "DRIVER_CLOCK", "root_binding.rows": None}


class Shape(unittest.TestCase):

    def setUp(self):
        patch = mock.patch.object(evshape, "CODES", CODES)
        patch.start()
        self.addCleanup(patch.stop)

    def run_on(self, command, edits=(), files=None):
        with tempfile.TemporaryDirectory() as root:
            for path, text in (BASE if files is None else files).items():
                for where, old, new in edits:
                    if where == path:
                        self.assertIn(old, text)
                        text = text.replace(old, new)
                os.makedirs(os.path.dirname(os.path.join(root, path)), exist_ok=True)
                with open(os.path.join(root, path), "w", encoding="utf-8") as file:
                    file.write(text)
            os.makedirs(os.path.join(root, os.path.dirname(evshape.SHAPE_FILE)), exist_ok=True)
            out, err = io.StringIO(), io.StringIO()
            before, sys.argv = sys.argv, ["evshape.py", "--root", root, command]
            try:
                with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                    code = evshape.main()
            finally:
                sys.argv = before
            written = ""
            if command == "write" and code == 0:
                with open(os.path.join(root, evshape.SHAPE_FILE), encoding="utf-8") as file:
                    written = file.read()
            return code, out.getvalue() + err.getvalue(), written

    def test_all_that_can_be_reached_is_in_the_list_and_nothing_else(self):
        code, text, _ = self.run_on("list")
        self.assertEqual(code, 0, text)
        names = [line.split(":")[0] for line in text.splitlines() if not line.startswith("values")]
        self.assertEqual(names, ["struct keys", "struct page", "struct page_file", "enum page_form", "struct root_binding", "function root_check_fn", "struct root_config",
                                 "struct root_problem", "alias secrets", "struct store"])

    def test_each_change_of_the_boundary_changes_the_file(self):
        _, _, before = self.run_on("write")
        header, page = evshape.START_HEADER, "lib/page.h"
        self.assertIn("sizeof(struct store)", before)
        for edit in ((page, "const char *name; const char *type;", "const char *type; const char *name;"), (page, "PAGE_PLAIN = 0, PAGE_WIDE", "PAGE_WIDE = 0, PAGE_PLAIN"),
                     (page, "uint32_t first; uint32_t second;", "uint32_t second; uint32_t first;"), (header, "(void *context, const root_problem", "(const root_problem"),
                     (header, "uint16_t system; uint16_t kind;", "uint16_t system; uint32_t kind;"),
                     ("lib/codes.h", "DRIVER_CLOCK = 1, DRIVER_BLOBS", "DRIVER_BLOBS = 1, DRIVER_CLOCK"), ("lib/codes.h", "HALF = 4", "HALF = 5"),
                     ("lib/keys.h", "uint32_t age; uint32_t seen;", "uint32_t seen; uint32_t age;")):
            with self.subTest(edit=edit):
                code, text, after = self.run_on("write", [edit])
                self.assertEqual(code, 0, text)
                self.assertNotEqual(after, before)

    def test_what_is_out_of_reach_or_a_comment_changes_nothing(self):
        before = self.run_on("write")[2]
        for edit in (("lib/page.h", "uint8_t byte;", "uint16_t byte;"), (evshape.START_HEADER, "struct unseen", "struct seen"), ("lib/page.h", "page_form form; ", "page_form  form;\n"), ("lib/codes.h", "UNUSED = 9", "UNUSED = 8")):
            with self.subTest(edit=edit):
                self.assertEqual(self.run_on("write", [edit])[2], before)

    def test_a_type_that_no_header_declares_is_an_error(self):
        code, text, _ = self.run_on("check", [("lib/page.h", "page_file *files;", "page_folder *files;")])
        self.assertEqual(code, 2)
        self.assertIn("page names page_folder, and no header of the boundary declares it", text)

    def test_a_byte_has_to_say_which_enum_it_holds(self):
        for edit, wanted in (((evshape.START_HEADER, "uint8_t rows;", "uint8_t rows; uint8_t state;"), "root_binding.state is a uint8_t: say in CODES"),
                             ((evshape.START_HEADER, "uint8_t rows; ", ""), "root_binding.rows is in CODES, and the boundary has no such uint8_t"),
                             (("lib/codes.h", "DRIVER_CLOCK = 1", "DRIVER_TIME = 1"), "root_binding.driver holds DRIVER_CLOCK, and no header")):
            with self.subTest(edit=edit):
                code, text, _ = self.run_on("check", [edit])
                self.assertEqual(code, 2)
                self.assertIn(wanted, text)

    def test_a_state_that_is_read_by_name_cannot_hide(self):
        for edit, wanted in (((READER, "sizeof(keys)", "size"), "root_state_named with size"),
                             ((READER, "root_state_named(", "evhost_state("), "evhost_state reads a state by name")):
            with self.subTest(edit=edit):
                code, text, _ = self.run_on("check", [edit])
                self.assertEqual(code, 2)
                self.assertIn(wanted, text)

    def test_a_name_that_is_only_handed_back_has_to_be_named_and_undeclared(self):
        for edit in ((evshape.START_HEADER, "struct root_crew *crew, ", ""), (evshape.START_HEADER, "struct root_crew;", "struct root_crew { uint32_t size; };")):
            with self.subTest(edit=edit):
                code, text, _ = self.run_on("check", [edit])
                self.assertEqual(code, 2)
                self.assertIn("root_crew is in the list of what is only handed back", text)

    def test_a_file_that_is_missing_or_old_is_red(self):
        self.assertEqual(self.run_on("check")[0], 2)
        files = dict(BASE)
        files[evshape.SHAPE_FILE] = self.run_on("write")[2]
        self.assertEqual(self.run_on("check", files=files)[0], 0)
        code, text, _ = self.run_on("check", [("lib/page.h", "uint32_t first;", "uint64_t first;")], files)
        self.assertEqual(code, 1)
        self.assertIn("tools/evshape.py write", text)

    def test_a_file_of_an_application_cannot_read_what_only_the_program_knows(self):
        _, _, written = self.run_on("write")
        files = {**BASE, evshape.SHAPE_FILE: written, evshape.HOST_ONLY: "struct root_memory { int loop; };\n",
                 "lib/drv/rootpages/rootpages.h": f'#include "{evshape.HOST_ONLY}"\n',
                 "apps/one/BUCK": 'c_library(name = "part", srcs = ["part.c"])\nc_library(name = "other", srcs = ["other.c"])\n'
                                  'c_shared(name = "file", deps = [":part"], symbol = "one", max_bytes = 1)\n',
                 "apps/one/other.c": f'#include "{evshape.HOST_ONLY}"\n', "apps/one/part.h": "", "apps/one/part.c": '#include "apps/one/part.h"\n'}
        self.assertEqual(self.run_on("check", files=files)[0], 0)
        files["apps/one/part.h"] = '#include "lib/drv/rootpages/rootpages.h"\n'
        code, text, _ = self.run_on("check", files=files)
        self.assertEqual(code, 1)
        self.assertIn("host-only apps/one/part.c:1: a file of an application reads lib/drv/rootsetup/rootsetup.h by "
                      "apps/one/part.h -> lib/drv/rootpages/rootpages.h", text)

    def test_a_tree_without_a_boundary_has_nothing_to_check(self):
        code, text, _ = self.run_on("check", files={"lib/other.h": "\n"})
        self.assertEqual((code, text), (0, "evshape: no application is loaded from a file here; nothing checked\n"))

    def test_the_file_of_this_repository_is_current_and_holds_what_only_other_programs_use(self):
        mock.patch.stopall()
        rows, sized, _, _ = evshape.shape(REPOSITORY)
        with open(os.path.join(REPOSITORY, evshape.SHAPE_FILE), encoding="utf-8") as file:
            self.assertEqual(file.read(), evshape.header(REPOSITORY))
        self.assertTrue(any("ROOT_DRIVER_HTTPS" in row for row in rows))
        names = {name for name, _ in sized}
        self.assertLessEqual({"pageserve_file", "keybook_rule", "pageserve_ask", "pageserve_press", "keyserve_view", "keyserve_news", "blobs_wanted",
                              "ev_head", "root_config", "signin_store", "signin_pace", "endpoints_state", "declare_table"}, names)
        self.assertGreater(len(rows), len(names))


if __name__ == "__main__":
    unittest.main()
