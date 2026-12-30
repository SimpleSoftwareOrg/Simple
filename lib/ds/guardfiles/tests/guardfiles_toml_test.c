#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/guardfiles/guardfiles.h"
#include "lib/ds/guardfiles/tests/guardfiles_kit.h"

#define WAY                                                              \
    "toml_lists\tt.may=open t.must=shut t.note=free top=open pair.may=open pair.x.*=free " \
    "whole.*=shut whole.may=open early.may=open early.*=shut loose.*=free"

static void same(ctest_t *test, const char *before, const char *after, guardfiles_answer answer) {
    CHECK_EQ_U64(test, guardfiles_kit_one(WAY, guardfiles_kit_file(before), guardfiles_kit_file(after)), answer);
}

static void t_an_entry_more_or_less_follows_the_direction(ctest_t *test) {
    same(test, "[t]\nmay = [\"a\"]\n", "[t]\nmay = [\"a\", \"b\"]\n", GUARDFILES_LOOSER);
    same(test, "[t]\nmay = [\"a\", \"b\"]\n", "[t]\nmay = [\"b\"]\n", GUARDFILES_STRICTER);
    same(test, "[t]\nmust = [\"a\"]\n", "[t]\nmust = [\"a\", \"b\"]\n", GUARDFILES_STRICTER);
    same(test, "[t]\nmust = [\"a\", \"b\"]\n", "[t]\nmust = [\"b\"]\n", GUARDFILES_LOOSER);
    same(test, "[t]\nmust = [\"a\"]\n", "[t]\nmust = [\"b\"]\n", GUARDFILES_LOOSER);
    same(test, "[t]\nnote = [\"a\"]\n", "[t]\nnote = 5\n", GUARDFILES_EQUAL);
    same(test, "top = [\"a\"]\n", "top = [\"a\", 'b']\n", GUARDFILES_LOOSER);
}

static void t_a_whole_table_has_a_direction(ctest_t *test) {
    same(test, "[whole]\nx = [\"a\"]\n", "[whole]\nx = []\n", GUARDFILES_LOOSER);
    same(test, "[whole]\nmay = [\"a\"]\n", "[whole]\nmay = []\n", GUARDFILES_STRICTER);
    same(test, "[early]\nmay = [\"a\"]\nx = []\n", "[early]\nmay = []\nx = [\"a\"]\n", GUARDFILES_STRICTER);
    same(test, "[loose]\nx = 1\n", "[loose]\nx = [{ a = \"b\" }]\ny = 2\n", GUARDFILES_EQUAL);
    same(test, "[loose]\nx = 1\n", "[loose]\nx = 1\n[loose.deep]\ny = 2\n", GUARDFILES_NOT_KNOWN);
    same(test, "", "[[loose]]\nx = 1\n[[loose]]\nx = 1\n", GUARDFILES_EQUAL);
}

static void t_an_entry_moved_to_another_line_is_equal(ctest_t *test) {
    const char *before = "[t]\nmay = [\"a\", \"b\", \"c\"] # why\nmust = [\"d\"]\n";
    same(test, before, "[t]\nmust=['d'  ]\nmay = [\n  # why\n  \"c\", # one\n\n  \"a\",\n  \"b\",\n]\n", GUARDFILES_LOOSER);
    same(test, before, "[t]\nmust=[\"d\"  ]\nmay = [\n  # why\n  \"c\", # one\n\n  \"a\",\n  \"b\",\n]\n", GUARDFILES_EQUAL);
    same(test, "a = 1\n[t]\nmay = [\"a\"]\n[whole]\nx = [\"a\"]\n", "a = 1 # c\n[whole]\nx = [\"a\"]\n[t]\nmay = [\"a\"]\n", GUARDFILES_EQUAL);
}

static void t_an_entry_moved_to_another_key_is_not_equal(ctest_t *test) {
    same(test, "[t]\nmust = [\"a\", \"b\"]\nmay = []\n", "[t]\nmust = [\"b\"]\nmay = [\"a\"]\n", GUARDFILES_LOOSER);
    same(test, "[t]\nmay = [\"a\"]\n[whole]\nmay = []\n", "[t]\nmay = []\n[whole]\nmay = [\"a\"]\n", GUARDFILES_LOOSER);
    same(test, "[[pair]]\nmay = [\"a\"]\n[[pair]]\nmay = []\n", "[[pair]]\nmay = []\n[[pair]]\nmay = [\"a\"]\n", GUARDFILES_LOOSER);
}

static void t_a_key_without_a_direction_is_not_known(ctest_t *test) {
    same(test, "[t]\nother = [\"a\", \"b\"]\n", "[t]\nother = [\"a\"]\n", GUARDFILES_NOT_KNOWN);
    same(test, "[t]\nother = [\"a\", \"b\"]\n", "[t]\nother = [\n\"b\", \"a\"]\n", GUARDFILES_EQUAL);
    same(test, "[t]\n", "[t]\nother = []\n", GUARDFILES_NOT_KNOWN);
    same(test, "[t]\nother = []\n", "[t]\n", GUARDFILES_NOT_KNOWN);
    same(test, "[u]\nmay = [\"a\"]\n", "[u]\nmay = []\n", GUARDFILES_NOT_KNOWN);
    same(test, "[tt]\nmay = [\"a\"]\n", "[tt]\nmay = []\n", GUARDFILES_NOT_KNOWN);
    same(test, "[t]\ntop = [\"a\"]\n", "[t]\ntop = []\n", GUARDFILES_NOT_KNOWN);
    same(test, "may = [\"a\"]\n", "may = []\n", GUARDFILES_NOT_KNOWN);
    same(test, "[t]\nmay = [\"a\"]\nother = 1\n", "[t]\nmay = []\nother = 1\n", GUARDFILES_STRICTER);
}

static void t_a_value_that_is_no_list_is_not_known_when_it_changed(ctest_t *test) {
    same(test, "[t]\nmay = 5\n", "[t]\nmay = 5  # c\n", GUARDFILES_EQUAL);
    same(test, "[t]\nmay = 5\n", "[t]\nmay = 4\n", GUARDFILES_NOT_KNOWN);
    same(test, "[t]\nmay = \"a # b\"\n", "[t]\nmay = \"a # c\"\n", GUARDFILES_NOT_KNOWN);
    same(test, "[t]\nmay = [\"a\"]\n", "[t]\nmay = \"a\"\n", GUARDFILES_NOT_KNOWN);
    same(test, "[t]\nmay = [\"a\", 1]\n", "[t]\nmay = [\"a\", 2]\n", GUARDFILES_NOT_KNOWN);
    same(test, "[t]\nmay = [\"a\", [\n\"b\"]] # c\n", "[t]\nmay = [\"a\", [\n\"b\"]]\n", GUARDFILES_EQUAL);
    same(test, "[t]\nmay = [\"a\" # ]\n, 1]\n", "[t]\nmay = [\"a\" # ]\n, 2]\n", GUARDFILES_NOT_KNOWN);
}

static void t_the_place_among_tables_of_one_name_counts(ctest_t *test) {
    const char *first = "[[pair]]\nfile = \"a\"\nallowed = 5\n[[pair]]\nfile = \"b\"\nallowed = 10\n";
    same(test, first, "[[pair]]\nfile = \"a\"\nallowed = 10\n[[pair]]\nfile = \"b\"\nallowed = 5\n", GUARDFILES_NOT_KNOWN);
    same(test, first, "[[pair]]\nallowed = 5\nfile = \"a\"\n[[pair]]\nfile = \"b\"\nallowed = 10\n", GUARDFILES_EQUAL);
    same(test, "", "[[pair]]\n", GUARDFILES_NOT_KNOWN);
}

static void t_toml_it_cannot_read_is_not_known(ctest_t *test) {
    static const char *const bad[] = {
        "[t\n",           "[]\n",           "[[t]\n",         "[t] x\n",          "[t]\n[t]\n",        "[[t]]\n[t]\n",
        "[t]\n[[t]]\n",   "[[t]]\n[t.x]\n", "[\"t\"]\n",      "[ t ]\n",          "x\n",               "= 1\n",
        "x =\n",          "x = # 1\n",      "\"x\" = 1\n",    "t.x = 1\n",        "x = 1\nx = 1\n",    "x = [\"a\"] 1\n",
        "x = [\"a\"\n",   "x = \"a\n",      "x = \"a\\\"\n",  "x = \"\"\"a\"\"\"\n", "x = ['''a''']\n", "x = ]\n",
        "x = {\n",        "x = [\"a\" \"b\"\n", "x = [\"a\"]]\n"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        same(test, bad[index], bad[index], GUARDFILES_NOT_KNOWN);
        same(test, "", bad[index], GUARDFILES_NOT_KNOWN);
    }
    same(test, "x = \"a\\\\\"\ny = [\"\", '', \"\\\"\"]\n", "x = \"a\\\\\"\ny = [\"\", '', \"\\\"\"]\n", GUARDFILES_EQUAL);
}

CTEST_SUITE("guardfiles_toml",
            {"an_entry_more_or_less_follows_the_direction", t_an_entry_more_or_less_follows_the_direction},
            {"a_whole_table_has_a_direction", t_a_whole_table_has_a_direction},
            {"an_entry_moved_to_another_line_is_equal", t_an_entry_moved_to_another_line_is_equal},
            {"an_entry_moved_to_another_key_is_not_equal", t_an_entry_moved_to_another_key_is_not_equal},
            {"a_key_without_a_direction_is_not_known", t_a_key_without_a_direction_is_not_known},
            {"a_value_that_is_no_list_is_not_known_when_it_changed", t_a_value_that_is_no_list_is_not_known_when_it_changed},
            {"the_place_among_tables_of_one_name_counts", t_the_place_among_tables_of_one_name_counts},
            {"toml_it_cannot_read_is_not_known", t_toml_it_cannot_read_is_not_known})
