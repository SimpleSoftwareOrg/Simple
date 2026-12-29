#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { UNKNOWN = 99, NUMBER = 14, CAUSE = 7, SHORT = 3 };

static itembook_item g_item;
static itembook_row g_wanted;

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static void open_family(char behind_the_title) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    (void)itembook_kit_open(3, 0);
    g_item = itembook_kit_item(2, 1);
    g_item.number = NUMBER;
    g_item.cause = CAUSE;
    g_item.title_length = SHORT;
    memset(g_item.title, behind_the_title, sizeof g_item.title);
    memset(g_item.title, 'a', SHORT);
    (void)itembook_kit_enter(&g_item);
    (void)itembook_kit_begin_stage(2, 0);
    (void)itembook_kit_wait(2, 3);
}

static void want_words(uint64_t length, char letter) {
    g_wanted.item.words_length = length;
    memset(g_wanted.item.words_hash, letter, sizeof g_wanted.item.words_hash);
}

static void want_title(char letter, uint32_t length) {
    g_wanted.item.title_length = length;
    memset(g_wanted.item.title, 0, sizeof g_wanted.item.title);
    memset(g_wanted.item.title, letter, length);
}

static void is_as_wanted(ctest_t *test) {
    CHECK_EQ_MEM(test, itembook_kit_row(2), sizeof g_wanted, &g_wanted, sizeof g_wanted);
    CHECK_EQ_U64(test, itembook_kit_why(2, 3), KIT_BY_NEED);
}

static void t_new_words_keep_the_number_and_the_stages(ctest_t *test) {
    open_family(0);
    g_wanted = *itembook_kit_row(2);
    CHECK_EQ_U64(test, itembook_kit_name(2, 'b', ITEMBOOK_TITLE_BYTES), ITEMBOOK_APPLIED);
    want_words(ITEMBOOK_TITLE_BYTES + 1, 'b');
    want_title('b', ITEMBOOK_TITLE_BYTES);
    is_as_wanted(test);
    CHECK_EQ_U64(test, itembook_kit_name(2, 'c', 1), ITEMBOOK_APPLIED);
    want_words(2, 'c');
    want_title('c', 1);
    is_as_wanted(test);
    CHECK_EQ_U64(test, itembook_kit_row(2)->item.number, NUMBER);
    CHECK_EQ_U64(test, itembook_kit_stages(2), 1u << KIT_STAGE | 1u);
}

static void t_new_words_without_a_title_keep_the_old_one(ctest_t *test) {
    open_family(0);
    g_wanted = *itembook_kit_row(2);
    CHECK_EQ_U64(test, itembook_kit_name(2, 'b', 0), ITEMBOOK_APPLIED);
    want_words(1, 'b');
    is_as_wanted(test);
}

static void t_a_closed_item_keeps_its_words(ctest_t *test) {
    open_family(0);
    (void)itembook_kit_close(2);
    itembook_kit_remember();
    refused(test, itembook_kit_name(2, 'b', 1), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_name(2, 'b', 0), ITEMBOOK_ITEM_CLOSED);
}

static void t_a_long_title_or_an_unknown_item_changes_nothing(ctest_t *test) {
    open_family(0);
    itembook_kit_remember();
    refused(test, itembook_kit_name(2, 'b', ITEMBOOK_TITLE_BYTES + 1), ITEMBOOK_TITLE_TOO_LONG);
    refused(test, itembook_kit_name(UNKNOWN, 'b', 1), ITEMBOOK_NO_SUCH_ITEM);
}

static void tell_the_story(const itembook *book) {
    g_item.key.seq = 6;
    g_item.cause = 0;
    (void)itembook_kit_enter(&g_item);
    (void)itembook_kit_move(2, 1);
    (void)itembook_kit_end_stage(2, KIT_STAGE);
    (void)itembook_kit_name(2, 'b', SHORT);
    (void)itembook_kit_wait_why(2, 3, 1);
    (void)itembook_kit_open(4, 0);
    (void)itembook_kit_double(3, 4);
    (void)itembook_kit_free_why(2, 4, ITEMBOOK_WHY_DOUBLE);
    (void)itembook_closed(book, &(itembook_close){.item = {.seq = 2}, .time_ms = KIT_TIME, .version = {.number = 1, .kind = 1}, .how = ITEMBOOK_DONE});
    (void)itembook_kit_open(5, 1);
    (void)itembook_kit_wait(5, 4);
}

static void t_the_same_facts_twice_make_the_same_book(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    open_family('x');
    tell_the_story(book);
    itembook_kit_remember();
    open_family('y');
    tell_the_story(book);
    CHECK(test, itembook_kit_unchanged());
    CHECK_EQ_U64(test, itembook_kit_state_pairs(), 1);
    CHECK_EQ_U64(test, itembook_kit_state_ended(), 1);
}

CTEST_SUITE("itembook_words",
            {"new_words_keep_the_number_and_the_stages", t_new_words_keep_the_number_and_the_stages},
            {"new_words_without_a_title_keep_the_old_one", t_new_words_without_a_title_keep_the_old_one},
            {"a_closed_item_keeps_its_words", t_a_closed_item_keeps_its_words},
            {"a_long_title_or_an_unknown_item_changes_nothing", t_a_long_title_or_an_unknown_item_changes_nothing},
            {"the_same_facts_twice_make_the_same_book", t_the_same_facts_twice_make_the_same_book})
