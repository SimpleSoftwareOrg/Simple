#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/hide/hide.h"
#include "systems/factory_work/run/hide/src/hide_internal.h"

enum { ROOM = 1024, STARS_AT = 4, ROW_BYTES = 262144, READS_PER_BYTE = 5 };

typedef struct hide_case {
    const char *line;
    const char *want;
} hide_case;

static const hide_case hidden[] = {
    {"key sk-abcdefghijklmnop end", "key ******************* end"},
    {"ghp_0123456789abcdef", "********************"},
    {"x-access-token:ghs_0123456789abcdef@host", "x-access-token:********************@host"},
    {"OPENCODE_API_KEY=short.val", "OPENCODE_API_KEY=*********"},
    {"id Abcdefghijklmnopqrstuvwxyz012345", "id ********************************"},
    {"open /srv/factory/work/runs/7: denied", "open ************************: denied"},
    {"src=/srv/factory,dst=/work/repo", "src=************,dst=/work/repo"},
    {"file:///home/someone/x", "file:*****************"},
    {"line\\n/home/someone/x", "line\\n***************"},
    {"cc -I/home/someone/inc -o out", "cc -I***************** -o out"},
    {"-I/srv/x", "-I******"},
    {"/root/.ssh/id", "*************"},
    {"\\n/srv/x", "\\n******"},
    {"TOKEN='abc123456'", "TOKEN='*********'"},
    {"PASSWORD=\"abc123456\" x", "PASSWORD=\"*********\" x"},
    {"SECRET= abc123456", "SECRET= *********"},
    {"KEY= 'abc'", "KEY= '***'"},
    {"{\"token\": \"abc123\"}", "{\"token\": \"******\"}"},
    {"{\"apiKey\":\"abc123abc123abc1\"}", "{\"apiKey\":\"****************\"}"},
    {"{\"token\":\"a\"}", "{\"token\":\"*\"}"},
    {"'Password' : 'abc'", "'Password' : '***'"},
    {"TOKEN='(abc123456'", "TOKEN='**********'"},
    {"PASSWORD=\"ab;cd 123456\"", "PASSWORD=\"************\""},
    {"{\"token\": \"(abc123456\"}", "{\"token\": \"**********\"}"},
    {"TOKEN=\\\"abc123456\\\"", "TOKEN=\\\"*********\\\""},
    {"-d \"{\\\"token\\\": \\\"abc123456\\\"}\"", "-d \"{\\\"token\\\": \\\"*********\\\"}\""},
    {"see //home/somebody/x", "see *****************"},
    {"**/home/somebody/x", "******************"},
    {"\xE2\x80\x9C/home/somebody/x", "\xE2\x80\x9C****************"},
    {"\x01" "a\x1F" "b\x7F" "c ", " a b c "},
};

static const char *const shown[] = {
    "M 3 1 systems/home/data/README.md",
    "/work/repo/lib/base.c:12: error: expected ';'",
    "bash /tmp/home/run.sh > /dev/null",
    "https://github.com/SimpleSoftwareOrg/jui/pull/812",
    "buck2 test //lib/fmt/jw:jw_test",
    "commit 0123456789abcdef0123456789abcdef01234567",
    "t_a_long_test_name_that_is_not_a_key_at_all_ok",
    "28 /31 and / alone, 3 +4 -1",
    "na\xc3\xafve sk-short",
    "//lib/fmt/jw:jw_test and //systems/factory_work/run/hide:hide",
    "git ls-files 'src/**/foo.c' **/node_modules",
    "{\"name\": \"value\", \"keys\": \"a\"}",
    "http://home/page and // a comment",
    "//run the tests, //data is read here",
    "{\"key\": \"Tab\"}, {\"key\": \"Home\"}",
    "add(\"TOKEN=\", value) and \"KEY=\" + name",
    "{\"key\": \"ArrowRight\"}, {\"rowKey\": \"id\"}, {\"key\":\"abc123abc123abc\"}",
};

static bool gives(const char *line, const char *want) {
    static char room[ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, room, sizeof room)) return false;
    hide_put_line(&text, core_str_from_cstr(line));
    return core_str_eq(core_buf_str(&text), core_str_from_cstr(want));
}

static void t_keys_and_machine_paths_become_stars(ctest_t *test) {
    for (size_t index = 0; index < sizeof hidden / sizeof hidden[0]; index++) {
        CHECK_EQ_U64(test, strlen(hidden[index].line), strlen(hidden[index].want));
        CHECK(test, gives(hidden[index].line, hidden[index].want));
    }
}

static void t_ordinary_lines_stay_as_they_are(ctest_t *test) {
    for (size_t index = 0; index < sizeof shown / sizeof shown[0]; index++) {
        CHECK(test, gives(shown[index], shown[index]));
    }
}

static char slashes[ROW_BYTES];
static char marked[ROW_BYTES + 1];

static size_t mark_slashes(ctest_t *test, size_t length) {
    core_buf_t text;
    size_t reads = 0;
    CHECK(test, core_buf_init(&text, marked, sizeof marked));
    hide_put_line_counted(&text, (core_str_t){.ptr = slashes, .len = length}, &reads);
    CHECK_EQ_U64(test, core_buf_len(&text), length);
    return reads;
}

static void t_a_long_row_of_slashes_is_marked_at_once(ctest_t *test) {
    size_t half_reads;
    size_t full_reads;
    memset(slashes, '/', sizeof slashes);
    half_reads = mark_slashes(test, sizeof slashes / 2u);
    full_reads = mark_slashes(test, sizeof slashes);
    CHECK(test, full_reads <= (size_t)READS_PER_BYTE * sizeof slashes);
    CHECK(test, full_reads <= 2u * half_reads + READS_PER_BYTE);
}

static void t_a_place_outside_the_line_hides_nothing(ctest_t *test) {
    core_str_t line = core_str_from_cstr("key sk-abcdefghijklmnop");
    CHECK_EQ_U64(test, hide_bytes(line, STARS_AT), 19);
    CHECK_EQ_U64(test, hide_bytes(line, line.len), 0);
    CHECK_EQ_U64(test, hide_bytes((core_str_t){.ptr = NULL, .len = 0}, 0), 0);
}

CTEST_SUITE("hide",
            {"keys_and_machine_paths_become_stars", t_keys_and_machine_paths_become_stars},
            {"ordinary_lines_stay_as_they_are", t_ordinary_lines_stay_as_they_are},
            {"a_long_row_of_slashes_is_marked_at_once", t_a_long_row_of_slashes_is_marked_at_once},
            {"a_place_outside_the_line_hides_nothing", t_a_place_outside_the_line_hides_nothing})
