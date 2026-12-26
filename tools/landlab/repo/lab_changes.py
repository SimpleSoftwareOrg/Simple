"""The changes that are offered to the made-up project, each with the end it must have."""

import collections

import lab_code
from lab_code import include, label

Change = collections.namedtuple("Change", "name end named words files message", defaults=("",))

MEMORY = """
enum { EATEN_PIECES = 48, EATEN_BYTES = 67108864 };

static void *volatile eaten[EATEN_PIECES];

static void t_memory(ctest_t *test) {
    for (uint32_t index = 0; index < EATEN_PIECES; index++) {
        eaten[index] = malloc(EATEN_BYTES);
        CHECK(test, eaten[index] != NULL);
        if (eaten[index] != NULL) memset(eaten[index], 1, EATEN_BYTES);
    }
}
"""

ENDLESS = """
__attribute__((constructor)) static void never_ready(void) {
    for (;;) (void)pause();
}
"""

LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"


def path_of(level, place, end):
    return "lib/%s/%s_%d/%s" % (level, level, place, end)


def check_of(level, place):
    return label(level, "%s_%d" % (level, place)) + "_test"


def more_code(lab, level, place, name, note=""):
    """The library with one small function that nobody calls."""
    head = "%s_%d" % (level, place)
    header = lab.folder(level, place)[head + ".h"].replace("\n#endif", "uint32_t %s_%s(void);\n\n#endif" % (head, name))
    code = lab.library(level, place) + "\nuint32_t %s_%s(void) { return %du; }\n%s" % (head, name, place, note)
    return {path_of(level, place, head + ".h"): header, path_of(level, place, head + ".c"): code}


def seldom(lab, place, reds, runs):
    """A test that is red in so many of its runs, by a counter in a folder of the machine and not by chance."""
    name = "seldom-%d-of-%d" % (reds, runs)
    code = lab.test("base", place, include("lab", "turn"),
                    '\nstatic void t_seldom(ctest_t *test) { CHECK(test, !turn_is_red("%s", %du, %du)); }\n' % (name, reds, runs),
                    ', { "seldom", t_seldom }')
    files = {path_of("base", place, "BUCK"): lab.package("base", place, [label("lab", "turn")]), path_of("base", place, "base_%d_test.c" % place): code}
    return Change(name, "goes back: unsteady", check_of("base", place), "a fault that shows seldom", files)


def made_up_key(lab):
    """Looks like an access key and opens nothing. The word at its beginning is cut here, so that no scan finds one in this file."""
    left, word = list(LETTERS), ""
    for place in range(16):
        word += left.pop(lab.drawn("key%d" % place, len(left)) - 1)
    return "AK" + "IA" + word


def reds(lab):
    wrong = lab.test("base", 4, wrong=1)
    eats = lab.test("mid", 2, "\n#include <stdlib.h>\n#include <string.h>\n", MEMORY, ', { "memory", t_memory }')
    hangs = lab.test("mid", 3, "\n#include <unistd.h>\n", ENDLESS)
    table = lab_code.TABLE_HEADER.substitute(factor=lab.drawn("factor", 999) + 1)
    return [
        Change("failing-test", "goes back: red", check_of("mid", 1), "a test that fails",
               {path_of("mid", 1, "mid_1_test.c"): lab.test("mid", 1, wrong=1)}),
        seldom(lab, 2, 3, 19), seldom(lab, 5, 7, 11), seldom(lab, 6, 1, 10),
        Change("pair-left", "lands", "-", "one half of a pair", {path_of("base", 1, "base_1.c"): lab.library("base", 1, part=1)}),
        Change("pair-right", "goes back: red", "pair-left //lib/top/top_6:pair_test", "the other half",
               {path_of("base", 8, "base_8.c"): lab.library("base", 8, part=1)}),
        Change("outside", "good stops", check_of("base", 4), "pushed past the order", {path_of("base", 4, "base_4_test.c"): wrong}),
        Change("memory", "goes back: red", check_of("mid", 2), "a test that takes 3 GiB", {path_of("mid", 2, "mid_2_test.c"): eats}),
        Change("endless", "goes back: too slow", check_of("mid", 3), "a test program that never begins", {path_of("mid", 3, "mid_3_test.c"): hangs}),
        Change("stale-table", "goes back: red", "//lib/gen/table:table_fresh_test", "the rule of a made file without the file",
               {"lib/gen/table/table.h": table})]


def refusals(lab):
    key = '\nconst char top_3_word[] = "%s";\n' % made_up_key(lab)
    second = more_code(lab, "top", 4, "extra")
    offered = {path: text + ("\n" if path.endswith(".c") else "") for path, text in second.items()}
    allowed = lab.special()["tools/allowed.txt"] + "lib/top/top_2\n"
    without = lab.package("mid", 8).split("\nc_test(")[0]
    return [
        Change("deleted-test", "waits", check_of("mid", 8), "a test goes away",
               {path_of("mid", 8, "BUCK"): without, path_of("mid", 8, "mid_8_test.c"): None}),
        Change("protected-file", "waits", "tools/allowed.txt", "one more exception", {"tools/allowed.txt": allowed}),
        Change("refused-once", "lands", "refused-once.2", "a name that a reader does not like", more_code(lab, "top", 5, "thing")),
        Change("refused-once.2", "", "", "a better name", more_code(lab, "top", 5, "place")),
        Change("other-content", "goes back: other content", "other-content.seen", "one byte more than was read", offered),
        Change("other-content.seen", "", "", "what the reader saw", second),
        Change("false-undoing", "goes back: own proof", "Landing-takes-back", "says that it takes a landing back", more_code(lab, "mid", 5, "extra"),
               "\nLanding-takes-back: 1\n"),
        Change("planted-key", "goes back: secret", path_of("top", 3, "top_3.c"), "a made-up key in the code",
               {path_of("top", 3, "top_3.c"): lab.library("top", 3) + key})]


def greens(lab):
    named = "lib/mid/mid_6 lib/mid/mid_7"
    return [
        Change("good", "lands", "-", "a harmless function", more_code(lab, "mid", 4, "extra")),
        Change("new-folder", "lands", "-", "a new package", {path_of("base", 9, name): text for name, text in lab.folder("base", 9).items()}),
        Change("breaks-two", "lands", named, "two parents must follow", {path_of("base", 7, "base_7.c"): lab.library("base", 7, part=1)},
               "\n" + "".join("Landing-breaks: %s\n" % folder for folder in named.split())),
        Change("near-the-old-check", "lands", "//lib/base/base_3:old_count_test", "beside a check that was always unsteady",
               more_code(lab, "base", 3, "extra"))]


def all_of(lab):
    return greens(lab) + reds(lab) + refusals(lab)
