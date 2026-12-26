#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/tests/diffrows_kit.h"

enum { HEADINGS = 16, NAME_ROOM = 64 };

typedef struct heading_case {
    const char *patch;
    const char *text;
} heading_case;

static const heading_case headings[HEADINGS] = {
    {"diff --git a/lib/one.c b/lib/one.c\nindex 1..2 100644\n--- a/lib/one.c\n+++ b/lib/one.c\n", "lib/one.c"},
    {"diff --git a/one.c b/two.c\nsimilarity index 100%\nrename from one.c\nrename to two.c\n", "renamed: two.c, from one.c"},
    {"diff --git a/one.c b/two.c\nsimilarity index 97%\ncopy from one.c\ncopy to two.c\nindex 1..2 100644\n",
     "copied: two.c, from one.c"},
    {"diff --git a/one.c b/one.c\ndeleted file mode 100644\nindex 1..0\n--- a/one.c\n+++ /dev/null\n", "deleted: one.c"},
    {"diff --git a/one.c b/one.c\nnew file mode 100644\nindex 0..1\n--- /dev/null\n+++ b/one.c\n", "new: one.c"},
    {"diff --git a/run.sh b/run.sh\nold mode 100644\nnew mode 100755\n", "mode 100644 to 100755: run.sh"},
    {"diff --git a/one.png b/one.png\nindex 1..2 100644\nBinary files a/one.png and b/one.png differ\n", "binary: one.png"},
    {"diff --git a/one.png b/one.png\nnew file mode 100644\nindex 0..2\nGIT binary patch\nliteral 3\nKcmZ\n\nliteral 0\nHcmV\n\n",
     "new, binary: one.png"},
    {"diff --git a/one b/two\nold mode 100644\nnew mode 100755\ndissimilarity index 60%\nrename from one\nrename to two\nindex 1..2\n"
     "Binary files a/one and b/two differ\n",
     "renamed, binary, mode 100644 to 100755: two, from one"},
    {"diff --git a/two words b/two words\n--- a/two words\t\n+++ b/two words\t\n", "two words"},
    {"diff --git a/one b/one b/one b/one\nnew file mode 100644\n", "new: one b/one"},
    {"diff --git \"a/\\321\\216.txt\" \"b/\\321\\216.txt\"\nold mode 100755\nnew mode 100644\n", "mode 100755 to 100644: \xD1\x8E.txt"},
    {"diff --git \"a/one\\ntwo\" \"b/one\\ntwo\"\ndeleted file mode 100644\n", "deleted: one\xEF\xBF\xBDtwo"},
    {"diff --git a/plain \"b/\\303\\274\"\nsimilarity index 100%\nrename from plain\nrename to \"\\303\\274\"\n",
     "renamed: \xC3\xBC, from plain"},
    {"diff --git a/a/one.c b/b/one.c\nrename from a/one.c\nrename to b/one.c\n--- a/a/one.c\n+++ b/b/one.c\n",
     "renamed: b/one.c, from a/one.c"},
    {"diff --git i/one.c w/two.c\nsimilarity index 100%\nrename from one.c\nrename to two.c\n", "renamed: two.c, from one.c"},
};

static diffrows g_rows;

static void t_each_change_of_a_file_is_one_readable_row(ctest_t *test) {
    for (size_t index = 0; index < HEADINGS; index++) {
        CHECK_EQ_U64(test, diffrows_kit_index(&g_rows, headings[index].patch).number, 1);
        CHECK_EQ_U64(test, diffrows_kit_line(&g_rows, 0)->kind, DIFFROWS_HEADING);
        CHECK_EQ_STR(test, diffrows_kit_line(&g_rows, 0)->text, headings[index].text);
    }
}

static const char *path_of(uint32_t row, diffrows_side side) {
    static char name[NAME_ROOM];
    core_buf_t path;
    diffrows_target target;
    if (!core_buf_init(&path, name, sizeof name) || !diffrows_place(&g_rows, row, &target)) return "no place";
    target.side = side;
    return diffrows_path(&g_rows, &target, &path) ? core_buf_cstr(&path) : "no path";
}

static void t_a_place_names_the_file_on_its_side(ctest_t *test) {
    CHECK_EQ_U64(test, diffrows_kit_index(&g_rows, headings[1].patch).answer, DIFFROWS_READ);
    CHECK_EQ_STR(test, path_of(0, DIFFROWS_OLD), "one.c");
    CHECK_EQ_STR(test, path_of(0, DIFFROWS_NEW), "two.c");
    CHECK_EQ_STR(test, path_of(0, DIFFROWS_WHOLE_FILE), "two.c");
    CHECK_EQ_STR(test, path_of(1, DIFFROWS_NEW), "no place");
}

static void t_a_quoted_name_is_read_whole(ctest_t *test) {
    diffrows_result result = diffrows_kit_index(&g_rows,
                                                "diff --git \"a/\\a\\b\\t\\n\\v\\f\\r\\\"\\\\\\377\" "
                                                "\"b/\\a\\b\\t\\n\\v\\f\\r\\\"\\\\\\377\"\n");
    CHECK_EQ_U64(test, result.answer, DIFFROWS_READ);
    CHECK_EQ_STR(test, path_of(0, DIFFROWS_OLD), "\a\b\t\n\v\f\r\"\\\xFF");
}

static void t_a_path_needs_its_room(ctest_t *test) {
    char name[NAME_ROOM];
    core_buf_t path;
    diffrows_target target = {.side = DIFFROWS_NEW};
    CHECK_EQ_U64(test, diffrows_kit_index(&g_rows, headings[0].patch).answer, DIFFROWS_READ);
    CHECK(test, core_buf_init(&path, name, sizeof "lib/one.c"));
    CHECK(test, diffrows_path(&g_rows, &target, &path));
    CHECK(test, core_buf_init(&path, name, sizeof "lib/one.c" - 1u));
    CHECK(test, !diffrows_path(&g_rows, &target, &path));
    target.file = 1;
    CHECK(test, core_buf_init(&path, name, sizeof name));
    CHECK(test, !diffrows_path(&g_rows, &target, &path));
}

static void t_each_file_counts_from_its_own_start(ctest_t *test) {
    diffrows_target target = {.file = 1, .side = DIFFROWS_NEW, .line = 1};
    uint32_t row = 0;
    diffrows_result result = diffrows_kit_index(&g_rows,
                                                "diff --git a/one b/one\n@@ -1 +1 @@\n-a\n+b\n"
                                                "diff --git a/two b/two\n@@ -1 +1 @@\n-c\n+d\n");
    CHECK_EQ_U64(test, result.number, 6);
    CHECK(test, diffrows_row(&g_rows, &target, &row));
    CHECK_EQ_U64(test, row, 5);
    target.file = 0;
    CHECK(test, diffrows_row(&g_rows, &target, &row));
    CHECK_EQ_U64(test, row, 2);
    target.line = 2;
    CHECK(test, !diffrows_row(&g_rows, &target, &row));
    target.line = 0;
    CHECK(test, !diffrows_row(&g_rows, &target, &row));
    target = (diffrows_target){.file = 1, .line = 1};
    CHECK(test, !diffrows_row(&g_rows, &target, &row));
    target = (diffrows_target){.file = 2};
    CHECK(test, !diffrows_row(&g_rows, &target, &row));
    CHECK_EQ_U64(test, row, 2);
}

CTEST_SUITE("diffrows_heading",
            {"each_change_of_a_file_is_one_readable_row", t_each_change_of_a_file_is_one_readable_row},
            {"a_place_names_the_file_on_its_side", t_a_place_names_the_file_on_its_side},
            {"a_quoted_name_is_read_whole", t_a_quoted_name_is_read_whole}, {"a_path_needs_its_room", t_a_path_needs_its_room},
            {"each_file_counts_from_its_own_start", t_each_file_counts_from_its_own_start})
