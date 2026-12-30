#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/verbook/tests/verbook_kit.h"
#include "lib/ds/verbook/verbook.h"

#define ZEROS "00000000000000000000000000000000000000000000000000000000000000"
#define ROW_1 "earlier 01" ZEROS " 1 1797336020\n"
#define ROW_2 "current 02" ZEROS " 2 1797336050\n"
#define HEAD "verbook 1\nlast 2\nhold 0 0\nfreeze\n"
#define HELD "verbook 1\nlast 2\nhold 2 1797336060\nfreeze\n"
#define HELD_AT(numbers) "verbook 1\nlast 3\nhold " numbers "\nfreeze\n"
#define LEFT_2 "taken-back 02" ZEROS " 2 0\n"
#define BACK_1 "current 01" ZEROS " 1 0\n"

static verbook g_other;
static char g_text[VERBOOK_TEXT_MOST];
static char g_again[VERBOOK_TEXT_MOST];

static bool reads(const char *text) {
    return verbook_read(core_str_from_cstr(text), &g_other);
}

static const char *write_text(ctest_t *test, const verbook *book) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, g_text, sizeof g_text));
    CHECK(test, verbook_write(book, &into));
    return core_buf_cstr(&into);
}

static void comes_back(ctest_t *test, const verbook *book) {
    CHECK(test, reads(write_text(test, book)));
    CHECK(test, memcmp(book, &g_other, sizeof g_other) == 0);
}

static void t_the_text_is_exactly_this(ctest_t *test) {
    CHECK_EQ_STR(test, write_text(test, verbook_kit_begin()), "verbook 1\nlast 0\nhold 0 0\nfreeze\nend\n");
    CHECK_EQ_STR(test, write_text(test, verbook_kit_run(2)), HEAD ROW_1 ROW_2 "end\n");
}

static void t_every_kind_of_row_comes_back(ctest_t *test) {
    verbook *book = verbook_kit_run(2);
    verbook_order order;
    for (uint32_t version = 3; version <= 9; version++) {
        (void)verbook_kit_take(version, version);
        (void)verbook_kit_start();
        (void)verbook_kit_back(0);
        comes_back(test, book);
    }
    (void)verbook_kit_bar(200);
    (void)verbook_kit_bar(8);
    for (verbook_freezer freezer = VERBOOK_BY_PERSON; freezer <= VERBOOK_BY_UNSTEADY_TEST; freezer++) {
        (void)verbook_freeze(book, freezer, VERBOOK_KIT_PERSON);
        comes_back(test, book);
        (void)verbook_thaw(book, freezer, VERBOOK_KIT_PERSON);
    }
    order = verbook_kit_order(1, UINT64_MAX);
    order.in_spite_of_person = UINT64_MAX;
    order.in_spite_of_reason = core_str_from_cstr("a repair, asked for by phone");
    CHECK_EQ_U64(test, verbook_take_order(book, &verbook_kit_setup, &order, verbook_kit_now()), VERBOOK_DONE);
    for (verbook_state state = VERBOOK_WAITING; state <= VERBOOK_BARRED; state++) CHECK(test, verbook_first(book, state) != NULL);
    comes_back(test, book);
    CHECK_EQ_U64(test, verbook_lift_hold(book, VERBOOK_KIT_PERSON), VERBOOK_DONE);
    comes_back(test, book);
}

static void t_the_longest_text_fits_exactly(ctest_t *test) {
    verbook *book = verbook_kit_begin();
    core_buf_t into;
    for (uint32_t place = 0; place < VERBOOK_ROWS; place++) {
        verbook_row *row = &book->rows[place];
        row->state = VERBOOK_REMEMBERED;
        row->number = UINT64_MAX;
        row->arrived_s = UINT64_MAX;
        row->in_spite_of_person = UINT64_MAX;
        memset(row->in_spite_of_reason, 'a', VERBOOK_REASON - 1);
    }
    book->count = VERBOOK_ROWS;
    book->last = UINT64_MAX;
    book->hold = (verbook_hold){UINT64_MAX, UINT64_MAX};
    book->freezers = 7;
    CHECK_EQ_U64(test, strlen(write_text(test, book)), VERBOOK_TEXT_MOST - 1);
    CHECK(test, core_buf_init(&into, g_again, sizeof g_again - 1u));
    CHECK(test, !verbook_write(book, &into));
}

static void t_a_text_that_was_cut_is_not_read(ctest_t *test) {
    verbook *book = verbook_kit_run(3);
    size_t len;
    (void)verbook_kit_bar(3);
    len = strlen(write_text(test, book));
    for (size_t cut = 0; cut < len; cut++) {
        g_other.count = 1;
        CHECK(test, !verbook_read((core_str_t){g_text, cut}, &g_other));
        CHECK_EQ_U64(test, g_other.count, 0);
    }
}

static void check_all(ctest_t *test, const char *const *texts, uint32_t count, bool wanted) {
    for (uint32_t index = 0; index < count; index++) CHECK_EQ_STR(test, reads(texts[index]) == wanted ? "" : texts[index], "");
}

static void t_another_spelling_is_not_read(ctest_t *test) {
    static const char *const good[] = {
        HEAD ROW_1 ROW_2 "end\n",
        HEAD ROW_1 "current 02" ZEROS " 2 0 7 a word\nend\n",
    };
    static const char *const bad[] = {
        "verbook 2\nlast 2\nhold 0 0\nfreeze\n" ROW_1 ROW_2 "end\n",
        "verbook 1\nlast 02\nhold 0 0\nfreeze\n" ROW_1 ROW_2 "end\n",
        "verbook 1\nlast 2\nhold 0 0\nfreeze factory person\n" ROW_1 ROW_2 "end\n",
        HEAD ROW_1 ROW_2 "end\n\n",
        HEAD "earlier A1" ZEROS " 1 0\n" ROW_2 "end\n",
        HEAD "earlier g1" ZEROS " 1 0\n" ROW_2 "end\n",
        HEAD "former 01" ZEROS " 1 0\n" ROW_2 "end\n",
        HEAD ROW_1 "current 02" ZEROS " 2 0 0 a word\nend\n",
        HEAD ROW_1 "current 02" ZEROS " 2 0 7 \nend\n",
        HEAD ROW_1 "current 02" ZEROS " 2 0 7\nend\n",
        HEAD ROW_1 "current 02" ZEROS " 2 18446744073709551616\nend\n",
    };
    check_all(test, good, sizeof good / sizeof good[0], true);
    check_all(test, bad, sizeof bad / sizeof bad[0], false);
}

static void t_a_table_that_cannot_be_is_not_read(ctest_t *test) {
    static const char *const good[] = {
        HELD BACK_1 "taken-back 02" ZEROS " 2 0\nend\n",
        HELD BACK_1 "remembered 02" ZEROS " 2 0\nend\n",
    };
    static const char *const bad[] = {
        HEAD BACK_1 ROW_2 "end\n",
        HEAD ROW_1 "end\n",
        HEAD "current 01" ZEROS " 0 0\nend\n",
        HEAD "current 01" ZEROS " 3 0\nend\n",
        HEAD "barred 01" ZEROS " 3 0\nend\n",
        HEAD BACK_1 "earlier 02" ZEROS " 2 0\nend\n",
        HEAD BACK_1 "barred 01" ZEROS " 0 0\nend\n",
        HEAD BACK_1 "taken-back 02" ZEROS " 1 0\nend\n",
        HEAD BACK_1 "remembered 02" ZEROS " 2 0\nend\n",
        HEAD "barred 02" ZEROS " 0 0 7 a word\nend\n",
        "verbook 1\nlast 2\nhold 0 5\nfreeze\n" BACK_1 "end\n",
        "verbook 1\nlast 2\nhold 3 1797336060\nfreeze\n" BACK_1 LEFT_2 "end\n",
        HELD "barred 01" ZEROS " 2 0\nend\n",
    };
    check_all(test, good, sizeof good / sizeof good[0], true);
    check_all(test, bad, sizeof bad / sizeof bad[0], false);
}

static void t_a_hold_that_cannot_be_is_not_read(ctest_t *test) {
    static const char *const good[] = {
        HELD BACK_1 "barred 02" ZEROS " 2 0\nend\n",
        HELD_AT("2 18446744073709551615") BACK_1 LEFT_2 "end\n",
        HELD_AT("2 1797336060") LEFT_2 "current 03" ZEROS " 3 0\nend\n",
        HELD_AT("3 1797336060") BACK_1 LEFT_2 "waiting 02" ZEROS " 3 0\nend\n",
        "verbook 1\nlast 3\nhold 0 0\nfreeze\n" BACK_1 LEFT_2 "waiting 02" ZEROS " 3 0\nend\n",
    };
    static const char *const bad[] = {
        HELD BACK_1 "end\n",
        HELD BACK_1 "barred 02" ZEROS " 0 0\nend\n",
        HELD "current 02" ZEROS " 2 0\nbarred 03" ZEROS " 0 0\nend\n",
        HELD "current 02" ZEROS " 2 0\ntaken-back 01" ZEROS " 1 0\nend\n",
        HELD_AT("3 1797336060") ROW_2 "taken-back 01" ZEROS " 1 0\nend\n",
        HELD_AT("2 1797336060") BACK_1 "barred 03" ZEROS " 3 0\nend\n",
        HELD_AT("2 1797336060") BACK_1 LEFT_2 "taken-back 03" ZEROS " 3 0\nend\n",
        HELD_AT("2 1797336060") BACK_1 LEFT_2 "remembered 03" ZEROS " 3 0\nend\n",
        HELD_AT("2 1797336060") BACK_1 LEFT_2 "waiting 02" ZEROS " 3 0\nend\n",
        HELD_AT("2 1797336060") "waiting 02" ZEROS " 3 0\n" BACK_1 LEFT_2 "end\n",
        HELD_AT("2 0") BACK_1 LEFT_2 "end\n",
    };
    check_all(test, good, sizeof good / sizeof good[0], true);
    check_all(test, bad, sizeof bad / sizeof bad[0], false);
}

static void t_a_waiting_row_that_cannot_be_is_not_read(ctest_t *test) {
    static const char *const good[] = {
        HEAD BACK_1 "waiting 02" ZEROS " 2 0\nend\n",
        HEAD "waiting 02" ZEROS " 2 0\nend\n",
        "verbook 1\nlast 3\nhold 0 0\nfreeze\n" ROW_1 ROW_2 "waiting 01" ZEROS " 3 0\nend\n",
        "verbook 1\nlast 3\nhold 0 0\nfreeze\nwaiting 01" ZEROS " 3 0\n" ROW_1 ROW_2 "end\n",
    };
    static const char *const bad[] = {
        HEAD "waiting 02" ZEROS " 1 0\nend\n",
        HEAD BACK_1 "waiting 01" ZEROS " 2 0\nend\n",
        HEAD "barred 02" ZEROS " 0 0\nwaiting 02" ZEROS " 2 0\nend\n",
        HEAD "waiting 01" ZEROS " 2 0\n" BACK_1 "end\n",
        HEAD "waiting 02" ZEROS " 2 0\nbarred 02" ZEROS " 0 0\nend\n",
        HEAD "waiting 01" ZEROS " 2 0\nwaiting 02" ZEROS " 2 0\nend\n",
        "verbook 1\nlast 0\nhold 0 0\nfreeze\nwaiting 02" ZEROS " 0 0\nend\n",
    };
    check_all(test, good, sizeof good / sizeof good[0], true);
    check_all(test, bad, sizeof bad / sizeof bad[0], false);
}

static void t_the_order_of_the_rows_does_not_matter(ctest_t *test) {
    verbook_digest second = verbook_kit_digest(2);
    CHECK(test, reads("verbook 1\nlast 3\nhold 0 0\nfreeze\nwaiting 01" ZEROS " 3 0\n" ROW_1 ROW_2 "end\n"));
    CHECK_EQ_U64(test, verbook_bar(&g_other, &second, VERBOOK_KIT_NOW), VERBOOK_DONE);
    CHECK_EQ_STR(test, write_text(test, &g_other),
                 "verbook 1\nlast 3\nhold 3 1797336000\nfreeze\ncurrent 01" ZEROS " 1 1797336020\nbarred 02" ZEROS
                 " 2 1797336050\nend\n");
}

static void put_rows(core_buf_t *into, const char *state, uint32_t count) {
    for (uint32_t row = 1; row <= count; row++) {
        core_buf_put_str(into, core_str_from_cstr(state));
        core_buf_put_u64(into, 100u + row);
        core_buf_put_str(into, core_str_from_cstr("0" ZEROS));
        core_buf_truncate(into, core_buf_len(into) - 2u);
        core_buf_put_str(into, core_str_from_cstr(" "));
        core_buf_put_u64(into, row);
        core_buf_put_str(into, core_str_from_cstr(" 0\n"));
    }
}

static bool reads_rows(const char *state, uint32_t count) {
    core_buf_t into;
    if (!core_buf_init(&into, g_text, sizeof g_text)) return false;
    core_buf_put_str(&into, core_str_from_cstr("verbook 1\nlast 200\nhold 0 0\nfreeze\ncurrent 01" ZEROS " 200 0\n"));
    put_rows(&into, state, count);
    core_buf_put_str(&into, core_str_from_cstr("end\n"));
    return verbook_read(core_buf_str(&into), &g_other);
}

static void t_a_table_with_too_many_rows_is_not_read(ctest_t *test) {
    CHECK(test, reads_rows("earlier ", VERBOOK_LAST));
    CHECK(test, !reads_rows("earlier ", VERBOOK_LAST + 1));
    CHECK(test, reads_rows("barred ", VERBOOK_ROWS - 1));
    CHECK(test, !reads_rows("barred ", VERBOOK_ROWS));
}

CTEST_SUITE("verbook_text",
            {"the_text_is_exactly_this", t_the_text_is_exactly_this},
            {"every_kind_of_row_comes_back", t_every_kind_of_row_comes_back},
            {"the_longest_text_fits_exactly", t_the_longest_text_fits_exactly},
            {"a_text_that_was_cut_is_not_read", t_a_text_that_was_cut_is_not_read},
            {"another_spelling_is_not_read", t_another_spelling_is_not_read},
            {"a_table_that_cannot_be_is_not_read", t_a_table_that_cannot_be_is_not_read},
            {"a_hold_that_cannot_be_is_not_read", t_a_hold_that_cannot_be_is_not_read},
            {"a_waiting_row_that_cannot_be_is_not_read", t_a_waiting_row_that_cannot_be_is_not_read},
            {"the_order_of_the_rows_does_not_matter", t_the_order_of_the_rows_does_not_matter},
            {"a_table_with_too_many_rows_is_not_read", t_a_table_with_too_many_rows_is_not_read})
