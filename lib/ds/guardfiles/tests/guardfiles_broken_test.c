#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/guardfiles.h"
#include "lib/ds/guardfiles/tests/guardfiles_kit.h"

#define FILE_OF(text) ((guardfiles_file){(text), sizeof(text) - 1, true})
#define HUGE_NUMBER "18446744073709551616"
#define LARGEST_NUMBER "18446744073709551615"

static char g_big[GUARDFILES_FILE_BYTES + 2];

static void never_equal(ctest_t *test, const char *way, guardfiles_file file) {
    const guardfiles_file good = FILE_OF("");
    CHECK_EQ_U64(test, guardfiles_kit_one(way, file, file), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, guardfiles_kit_one(way, good, file), GUARDFILES_NOT_KNOWN);
    CHECK_EQ_U64(test, guardfiles_kit_one(way, file, good), GUARDFILES_NOT_KNOWN);
}

static void t_what_it_cannot_read_is_not_known(ctest_t *test) {
    static const char *const ways[] = {"lines_open", "lines_shut", "numbers_max", "numbers_min", "toml_lists x.*=free"};
    for (size_t index = 0; index < sizeof ways / sizeof ways[0]; index++) {
        never_equal(test, ways[index], FILE_OF("one = 1\ntwo = 2"));
        never_equal(test, ways[index], FILE_OF("one = 1\n#\0\n"));
        never_equal(test, ways[index], FILE_OF("one = 1\n# \r\n"));
        never_equal(test, ways[index], FILE_OF("one = 1\n# \177\n"));
        never_equal(test, ways[index], FILE_OF("one = 1\n# \377\n"));
        never_equal(test, ways[index], FILE_OF("one = 1\n# \342\200\250two\n"));
        CHECK_EQ_U64(test, guardfiles_kit_one(ways[index], FILE_OF("one = 1\n# \303\274\n"), FILE_OF("one = 1\n")), GUARDFILES_EQUAL);
    }
}

static void t_a_number_too_large_is_not_known(ctest_t *test) {
    never_equal(test, "lines_open", FILE_OF("one " HUGE_NUMBER "\n"));
    never_equal(test, "lines_open numbers=1", FILE_OF(HUGE_NUMBER "\tone\n"));
    never_equal(test, "numbers_max", FILE_OF("one = " HUGE_NUMBER "\n"));
    CHECK_EQ_U64(test, guardfiles_kit_one("lines_open", FILE_OF("a 1\n"), FILE_OF("a " LARGEST_NUMBER "\n")), GUARDFILES_LOOSER);
    CHECK_EQ_U64(test, guardfiles_kit_one("numbers_max", FILE_OF("a=" LARGEST_NUMBER "\n"), FILE_OF("a=0\n")), GUARDFILES_STRICTER);
}

static void t_a_column_that_is_no_number_is_not_known(ctest_t *test) {
    never_equal(test, "lines_open numbers=1", FILE_OF("one\t1\n"));
    never_equal(test, "lines_open numbers=1", FILE_OF("\t1\n"));
    never_equal(test, "lines_open numbers=1", FILE_OF("-1\tone\n"));
    never_equal(test, "lines_open numbers=1,3", FILE_OF("1\tone\n"));
}

static void t_a_limit_that_is_no_number_is_not_known(ctest_t *test) {
    never_equal(test, "numbers_max", FILE_OF("one\n"));
    never_equal(test, "numbers_max", FILE_OF("one = \n"));
    never_equal(test, "numbers_max", FILE_OF(" = 1\n"));
    never_equal(test, "numbers_max", FILE_OF("one = 1.5\n"));
    never_equal(test, "numbers_max", FILE_OF("one = 1 # why\n"));
    never_equal(test, "numbers_max", FILE_OF("one = 1\ntwo = 2\none = 3\n"));
}

static void fill(const char *piece, uint32_t size) {
    uint32_t length = guardfiles_kit_file(piece).size;
    for (uint32_t index = 0; index < size; index++) g_big[index] = piece[index % length];
}

static void t_a_file_holds_one_mebibyte(ctest_t *test) {
    guardfiles_file whole = {g_big, GUARDFILES_FILE_BYTES, true};
    fill("x", GUARDFILES_FILE_BYTES + 1);
    g_big[GUARDFILES_FILE_BYTES - 1] = '\n';
    CHECK_EQ_U64(test, guardfiles_kit_one("lines_open", whole, whole), GUARDFILES_EQUAL);
    g_big[GUARDFILES_FILE_BYTES - 1] = 'x';
    g_big[GUARDFILES_FILE_BYTES] = '\n';
    whole.size++;
    never_equal(test, "lines_open", whole);
}

static void t_a_file_holds_65536_rows(ctest_t *test) {
    guardfiles_file rows = {g_big, 2 * GUARDFILES_ROWS, true};
    fill("x\n", sizeof g_big);
    CHECK_EQ_U64(test, guardfiles_kit_one("lines_open", rows, rows), GUARDFILES_EQUAL);
    CHECK_EQ_U64(test, guardfiles_kit_one("lines_open", FILE_OF("x\n"), rows), GUARDFILES_LOOSER);
    rows.size += 2;
    never_equal(test, "lines_open", rows);
}

static guardfiles_file tables(uint64_t count) {
    core_buf_t text;
    (void)core_buf_init(&text, g_big, sizeof g_big);
    for (uint64_t index = 0; index < count; index++) {
        core_buf_put_str(&text, core_str_from_cstr("[t"));
        core_buf_put_u64(&text, index);
        core_buf_put_str(&text, core_str_from_cstr("]\n"));
    }
    return guardfiles_kit_file(core_buf_cstr(&text));
}

static void t_a_file_holds_1023_named_tables(ctest_t *test) {
    CHECK_EQ_U64(test, guardfiles_kit_one("toml_lists", FILE_OF(""), tables(GUARDFILES_TABLES - 1)), GUARDFILES_EQUAL);
    never_equal(test, "toml_lists", tables(GUARDFILES_TABLES));
}

static void t_a_name_holds_256_bytes(ctest_t *test) {
    guardfiles_file file = {g_big, GUARDFILES_NAME_BYTES + 3, true};
    fill("x", GUARDFILES_NAME_BYTES);
    memcpy(g_big + GUARDFILES_NAME_BYTES, "=1\n", 3);
    CHECK_EQ_U64(test, guardfiles_kit_one("toml_lists", file, file), GUARDFILES_EQUAL);
    fill("x", GUARDFILES_NAME_BYTES + 1);
    memcpy(g_big + GUARDFILES_NAME_BYTES + 1, "=1\n", 3);
    file.size++;
    never_equal(test, "toml_lists *=free", file);
    g_big[0] = '[';
    memcpy(g_big + GUARDFILES_NAME_BYTES + 1, "]\n", 2);
    file.size--;
    CHECK_EQ_U64(test, guardfiles_kit_one("toml_lists", file, file), GUARDFILES_EQUAL);
    fill("x", GUARDFILES_NAME_BYTES + 2);
    g_big[0] = '[';
    memcpy(g_big + GUARDFILES_NAME_BYTES + 2, "]\n", 2);
    file.size++;
    never_equal(test, "toml_lists *=free", file);
}

CTEST_SUITE("guardfiles_broken",
            {"what_it_cannot_read_is_not_known", t_what_it_cannot_read_is_not_known},
            {"a_number_too_large_is_not_known", t_a_number_too_large_is_not_known},
            {"a_column_that_is_no_number_is_not_known", t_a_column_that_is_no_number_is_not_known},
            {"a_limit_that_is_no_number_is_not_known", t_a_limit_that_is_no_number_is_not_known},
            {"a_file_holds_one_mebibyte", t_a_file_holds_one_mebibyte},
            {"a_file_holds_65536_rows", t_a_file_holds_65536_rows},
            {"a_file_holds_1023_named_tables", t_a_file_holds_1023_named_tables},
            {"a_name_holds_256_bytes", t_a_name_holds_256_bytes})
