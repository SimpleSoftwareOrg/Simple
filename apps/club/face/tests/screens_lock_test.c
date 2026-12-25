#include <stdio.h>
#include <string.h>

#include "apps/club/face/tests/lockrules.h"
#include "apps/club/face/screens_held.h"
#include "apps/club/face/screens_lock.h"
#include "ctest/ctest.h"

enum { TEXT_ROOM = 32768 };

static const char *const SAMPLE = "family day 1 20\nfamily bar 21 40\nblock day 1 tonight\nblock bar 21 products\npage day 1 tonight\n";

static char g_text[TEXT_ROOM];

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static facelock_verdict verdict_of(const char *text) {
    return facelock_check(text_of(text));
}

static core_str_t lock_file(void) {
    return (core_str_t){(const char *)face_screens_lock, face_screens_lock_len};
}

static core_str_t held_file(void) {
    return (core_str_t){(const char *)face_screens_held, face_screens_held_len};
}

static void t_the_lock_and_its_held_copy_are_sound(ctest_t *test) {
    CHECK_EQ_I64(test, facelock_check(lock_file()), FACELOCK_OK);
    CHECK_EQ_I64(test, facelock_check(held_file()), FACELOCK_OK);
}

static void t_the_lock_holds_exactly_the_held_lines(ctest_t *test) {
    CHECK_EQ_I64(test, facelock_same(lock_file(), held_file()), FACELOCK_OK);
}

static void t_the_ranges_of_the_families_are_these(ctest_t *test) {
    static const char *const ranges[] = {"family day 1 20\n",       "family bar 21 40\n",    "family money 41 60\n",
                                         "family guests 61 80\n",   "family posting 81 100\n",
                                         "family screens 101 120\n"};
    for (size_t index = 0; index < sizeof ranges / sizeof ranges[0]; index++) {
        CHECK(test, core_str_find(lock_file(), text_of(ranges[index])) != CORE_NPOS);
    }
}

static void t_a_sound_sample_passes_and_is_equal_to_itself(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of(SAMPLE), FACELOCK_OK);
    CHECK_EQ_I64(test, facelock_same(text_of(SAMPLE), text_of(SAMPLE)), FACELOCK_OK);
}

static void t_a_removed_line_is_missing(ctest_t *test) {
    const char *removed = "family day 1 20\nfamily bar 21 40\nblock day 1 tonight\npage day 1 tonight\n";
    CHECK_EQ_I64(test, facelock_same(text_of(removed), text_of(SAMPLE)), FACELOCK_E_MISSING);
}

static void t_a_renumbered_line_is_missing(ctest_t *test) {
    const char *moved = "family day 1 20\nfamily bar 21 40\nblock day 2 tonight\nblock bar 21 products\npage day 1 tonight\n";
    CHECK_EQ_I64(test, verdict_of(moved), FACELOCK_OK);
    CHECK_EQ_I64(test, facelock_same(text_of(moved), text_of(SAMPLE)), FACELOCK_E_MISSING);
}

static void t_the_same_lines_in_another_order_are_red(ctest_t *test) {
    const char *swapped = "family day 1 20\nfamily bar 21 40\nblock bar 21 products\nblock day 1 tonight\npage day 1 tonight\n";
    CHECK_EQ_I64(test, verdict_of(swapped), FACELOCK_OK);
    CHECK_EQ_I64(test, facelock_same(text_of(swapped), text_of(SAMPLE)), FACELOCK_E_ORDER);
    CHECK_EQ_I64(test, FACELOCK_E_ORDER, 10);
}

static void t_a_source_name_may_hold_a_dot(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nsource bar 21 pos.list_products\n"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nsource bar 21 pos.\n"), FACELOCK_E_LINE);
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nsource bar 21 .pos\n"), FACELOCK_E_LINE);
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nsource bar 21 pos..list\n"), FACELOCK_E_LINE);
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nblock bar 21 pos.list\n"), FACELOCK_E_LINE);
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nsource bar 21 abcd.efghijklmnopqrstuvw\n"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nsource bar 21 abcd.efghijklmnopqrstuvwx\n"), FACELOCK_E_LINE);
}

static facelock_verdict verdict_of_entry(const char *kind, const char *name) {
    static char text[128];
    int wrote = snprintf(text, sizeof text, "family day 1 20\n%s day 1 %s\n", kind, name);
    return wrote > 0 ? verdict_of(text) : FACELOCK_E_FULL;
}

static void t_two_underscores_and_a_copy_sign_are_refused(ctest_t *test) {
    static const char *const kinds[] = {"block", "page", "setting", "source"};
    for (size_t index = 0; index < 4; index++) {
        CHECK_EQ_I64(test, verdict_of_entry(kinds[index], "re__stock"), FACELOCK_E_LINE);
    }
    CHECK_EQ_I64(test, verdict_of_entry("block", "restock_2"), FACELOCK_E_RESERVED);
    CHECK_EQ_I64(test, verdict_of_entry("block", "restock_0"), FACELOCK_E_RESERVED);
    CHECK_EQ_I64(test, verdict_of_entry("block", "restock_10"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_of_entry("setting", "rows_2"), FACELOCK_OK);
}

static void t_a_reserved_word_is_no_block_and_no_page(ctest_t *test) {
    static const char *const reserved[] = {"new", "first", "all", "list", "my_shelf", "list_shelf", "all_shelf", "club_shelf"};
    for (size_t index = 0; index < sizeof reserved / sizeof reserved[0]; index++) {
        CHECK_EQ_I64(test, verdict_of_entry("block", reserved[index]), FACELOCK_E_RESERVED);
        CHECK_EQ_I64(test, verdict_of_entry("page", reserved[index]), FACELOCK_E_RESERVED);
        CHECK_EQ_I64(test, verdict_of_entry("setting", reserved[index]), FACELOCK_OK);
    }
    CHECK_EQ_I64(test, verdict_of_entry("block", "menu"), FACELOCK_E_RESERVED);
    CHECK_EQ_I64(test, verdict_of_entry("page", "menu"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_of_entry("source", "pos.list_products"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_of_entry("block", "newer"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_of_entry("block", "lists"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_of_entry("block", "mine"), FACELOCK_OK);
    CHECK_EQ_I64(test, FACELOCK_E_RESERVED, 11);
}

static void t_my_shifts_is_the_one_block_with_a_beginning_of_own_pages(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of_entry("block", "my_shifts"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_of_entry("page", "my_shifts"), FACELOCK_E_RESERVED);
    CHECK_EQ_I64(test, verdict_of_entry("block", "my_shift"), FACELOCK_E_RESERVED);
}

static const char *const BEFORE_MORE = "family day 1 20\nfamily bar 21 40\nblock day 1 tonight\nblock bar 21 products\n";
static const char *const WITH_MORE =
    "family day 1 20\nfamily bar 21 40\nblock day 1 tonight\nblock bar 21 products\nfamily day 121 140\n";

static facelock_verdict verdict_with_more(const char *line) {
    static char text[256];
    int wrote = snprintf(text, sizeof text, "%s%s", WITH_MORE, line);
    return wrote > 0 ? verdict_of(text) : FACELOCK_E_FULL;
}

static void t_a_family_may_get_a_further_range(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_with_more("block day 121 x\n"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_with_more("block day 140 x\n"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_with_more("block day 2 x\n"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_with_more("block day 141 x\n"), FACELOCK_E_RANGE);
    CHECK_EQ_I64(test, verdict_with_more("block day 21 x\n"), FACELOCK_E_RANGE);
    CHECK_EQ_I64(test, facelock_same(text_of(WITH_MORE), text_of(WITH_MORE)), FACELOCK_OK);
    CHECK_EQ_I64(test, facelock_same(text_of(WITH_MORE), text_of(BEFORE_MORE)), FACELOCK_E_EXTRA);
}

static void t_a_further_range_overlaps_nothing(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_with_more("family day 140 160\n"), FACELOCK_E_OVERLAP);
    CHECK_EQ_I64(test, verdict_with_more("family bar 130 150\n"), FACELOCK_E_OVERLAP);
    CHECK_EQ_I64(test, verdict_with_more("family day 21 30\n"), FACELOCK_E_OVERLAP);
    CHECK_EQ_I64(test, verdict_with_more("family knowhow 141 160\nblock knowhow 141 x\n"), FACELOCK_OK);
}

static void t_an_added_line_must_be_held_too(ctest_t *test) {
    const char *grown = "family day 1 20\nfamily bar 21 40\nblock day 1 tonight\nblock bar 21 products\npage day 1 tonight\nblock day 2 links\n";
    CHECK_EQ_I64(test, verdict_of(grown), FACELOCK_OK);
    CHECK_EQ_I64(test, facelock_same(text_of(grown), text_of(SAMPLE)), FACELOCK_E_EXTRA);
}

static void t_a_doubled_number_is_refused_within_a_kind(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of("family day 1 20\nblock day 1 tonight\nblock day 1 links\n"), FACELOCK_E_NUMBER);
    CHECK_EQ_I64(test, verdict_of("family day 1 20\nblock day 1 tonight\npage day 1 nights\n"), FACELOCK_OK);
}

static void t_a_doubled_name_is_refused_within_a_kind(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of("family day 1 20\nsetting day 1 rows\nsetting day 2 rows\n"), FACELOCK_E_NAME);
    CHECK_EQ_I64(test, verdict_of("family day 1 20\nsource day 1 rows\nsetting day 2 rows\n"), FACELOCK_OK);
}

static void t_a_number_outside_its_family_range_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nblock bar 21 products\nblock bar 40 product\n"), FACELOCK_OK);
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nblock bar 20 products\n"), FACELOCK_E_RANGE);
    CHECK_EQ_I64(test, verdict_of("family bar 21 40\nblock bar 41 products\n"), FACELOCK_E_RANGE);
}

static void t_a_family_is_declared_and_ranges_do_not_overlap(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of("block day 1 tonight\n"), FACELOCK_E_FAMILY);
    CHECK_EQ_I64(test, verdict_of("family day 1 20\nfamily day 20 40\n"), FACELOCK_E_OVERLAP);
    CHECK_EQ_I64(test, verdict_of("family day 1 20\nfamily bar 20 40\n"), FACELOCK_E_OVERLAP);
    CHECK_EQ_I64(test, verdict_of("family day 1 20\nfamily bar 21 40\n"), FACELOCK_OK);
}

static void t_a_line_of_the_wrong_shape_is_refused(ctest_t *test) {
    static const char *const bad[] = {
        "family day 1 20",           "family day 1 20\n\n",            "family day  1 20\n",
        "family day 1 20 \n",        "family day 0 20\n",              "family day 01 20\n",
        "family day 20 1\n",         "family day 1 65536\n",           "family Day 1 20\n",
        "family 9day 1 20\n",        "family day 1 2a\n",              "family day 1 20\nrow day 1 tonight\n",
        "family day 1 20\nblock day 1 abcdefghijklmnopqrstuvwxy\n"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_I64(test, verdict_of(bad[index]), FACELOCK_E_LINE);
    }
}

static void t_the_longest_name_and_the_largest_number_pass(ctest_t *test) {
    CHECK_EQ_I64(test, verdict_of("family day 1 65535\nblock day 65535 abcdefghijklmnopqrstuvwx\n"), FACELOCK_OK);
}

static size_t families_text(uint32_t count) {
    size_t used = 0;
    for (uint32_t index = 0; index < count && used < sizeof g_text; index++) {
        int wrote = snprintf(g_text + used, sizeof g_text - used, "family f%u %u %u\n", index, index + 1u, index + 1u);
        used += wrote > 0 ? (size_t)wrote : sizeof g_text;
    }
    return used;
}

static size_t entries_text(uint32_t count) {
    size_t used = (size_t)snprintf(g_text, sizeof g_text, "family day 1 1000\n");
    for (uint32_t index = 1; index <= count && used < sizeof g_text; index++) {
        int wrote = snprintf(g_text + used, sizeof g_text - used, "block day %u b%u\n", index, index);
        used += wrote > 0 ? (size_t)wrote : sizeof g_text;
    }
    return used;
}

static void t_sixteen_families_pass_and_seventeen_are_too_many(ctest_t *test) {
    size_t used = families_text(16u);
    CHECK_EQ_I64(test, facelock_check((core_str_t){g_text, used}), FACELOCK_OK);
    used = families_text(17u);
    CHECK_EQ_I64(test, facelock_check((core_str_t){g_text, used}), FACELOCK_E_FULL);
}

static void t_five_hundred_twelve_entries_pass_and_one_more_is_too_many(ctest_t *test) {
    size_t used = entries_text(512u);
    CHECK(test, used < sizeof g_text);
    CHECK_EQ_I64(test, facelock_check((core_str_t){g_text, used}), FACELOCK_OK);
    used = entries_text(513u);
    CHECK(test, used < sizeof g_text);
    CHECK_EQ_I64(test, facelock_check((core_str_t){g_text, used}), FACELOCK_E_FULL);
}

CTEST_SUITE("face_screens_lock", {"the_lock_and_its_held_copy_are_sound", t_the_lock_and_its_held_copy_are_sound},
            {"the_lock_holds_exactly_the_held_lines", t_the_lock_holds_exactly_the_held_lines},
            {"the_ranges_of_the_families_are_these", t_the_ranges_of_the_families_are_these},
            {"a_sound_sample_passes_and_is_equal_to_itself", t_a_sound_sample_passes_and_is_equal_to_itself},
            {"a_removed_line_is_missing", t_a_removed_line_is_missing},
            {"a_renumbered_line_is_missing", t_a_renumbered_line_is_missing},
            {"an_added_line_must_be_held_too", t_an_added_line_must_be_held_too},
            {"a_family_may_get_a_further_range", t_a_family_may_get_a_further_range},
            {"a_further_range_overlaps_nothing", t_a_further_range_overlaps_nothing},
            {"the_same_lines_in_another_order_are_red", t_the_same_lines_in_another_order_are_red},
            {"a_source_name_may_hold_a_dot", t_a_source_name_may_hold_a_dot},
            {"two_underscores_and_a_copy_sign_are_refused", t_two_underscores_and_a_copy_sign_are_refused},
            {"a_reserved_word_is_no_block_and_no_page", t_a_reserved_word_is_no_block_and_no_page},
            {"my_shifts_is_the_one_block_with_a_beginning_of_own_pages", t_my_shifts_is_the_one_block_with_a_beginning_of_own_pages},
            {"a_doubled_number_is_refused_within_a_kind", t_a_doubled_number_is_refused_within_a_kind},
            {"a_doubled_name_is_refused_within_a_kind", t_a_doubled_name_is_refused_within_a_kind},
            {"a_number_outside_its_family_range_is_refused", t_a_number_outside_its_family_range_is_refused},
            {"a_family_is_declared_and_ranges_do_not_overlap", t_a_family_is_declared_and_ranges_do_not_overlap},
            {"a_line_of_the_wrong_shape_is_refused", t_a_line_of_the_wrong_shape_is_refused},
            {"the_longest_name_and_the_largest_number_pass", t_the_longest_name_and_the_largest_number_pass},
            {"sixteen_families_pass_and_seventeen_are_too_many", t_sixteen_families_pass_and_seventeen_are_too_many},
            {"five_hundred_twelve_entries_pass_and_one_more_is_too_many",
             t_five_hundred_twelve_entries_pass_and_one_more_is_too_many})
