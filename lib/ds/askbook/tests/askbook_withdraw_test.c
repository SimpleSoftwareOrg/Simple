#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/tests/askbook_kit.h"

enum { FIRST = 1, SECOND, THIRD, FOURTH, OTHER_ITEM = KIT_ITEM + 1 };

static askbook g_book;
static askbook g_before;
static askbook_fact g_fact;

static void begin(void) {
    memset(&g_book, 0, sizeof g_book);
}

static askbook_how how(uint64_t seq) {
    return kit_settled(&g_book, seq)->how;
}

static void ask_about(uint64_t seq, askbook_kind kind, askbook_key item) {
    askbook_question question = askbook_kit_question(seq, kind);
    question.item = item;
    (void)askbook_kit_ask(&g_book, &question);
}

static askbook_rc withdraw(uint64_t seq, uint64_t asker) {
    askbook_fact fact = {.kind = ASKBOOK_WITHDRAWN, .asker = asker, .time_s = KIT_START_S};
    fact.ask = kit_key(seq);
    return askbook_apply(&g_book, &fact);
}

static void t_a_closed_item_withdraws_its_asks(ctest_t *test) {
    begin();
    ask_about(FIRST, ASKBOOK_CHOOSE, kit_key(KIT_ITEM));
    ask_about(SECOND, ASKBOOK_MONEY, kit_key(KIT_ITEM));
    ask_about(THIRD, ASKBOOK_CHOOSE, kit_key(OTHER_ITEM));
    ask_about(FOURTH, ASKBOOK_APPROVE, kit_key(KIT_ITEM));
    CHECK_EQ_U64(test, kit_say(&g_book, FOURTH, ASKBOOK_YES), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_close_item(&g_book, KIT_ITEM), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, how(FIRST), ASKBOOK_BY_WITHDRAWAL);
    CHECK_EQ_U64(test, how(SECOND), ASKBOOK_BY_WITHDRAWAL);
    CHECK_EQ_U64(test, how(THIRD), ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, how(FOURTH), ASKBOOK_BY_PERSON);
    CHECK_EQ_U64(test, g_book.open, 1);
    CHECK_EQ_U64(test, kit_close_item(&g_book, KIT_ITEM), ASKBOOK_NOTHING_OPEN);
}

static void t_what_is_withdrawn_stays_withdrawn(ctest_t *test) {
    g_fact = kit_word(FIRST, ASKBOOK_SEND_BACK);
    begin();
    ask_about(FIRST, ASKBOOK_CHOOSE, kit_key(KIT_ITEM));
    (void)kit_close_item(&g_book, KIT_ITEM);
    memcpy(&g_before, &g_book, sizeof g_before);
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_ALREADY_SETTLED);
    g_fact.kind = ASKBOOK_OVERRULED;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_ALREADY_SETTLED);
    g_fact = kit_take_back(FIRST, KIT_PERSON);
    g_fact.owner = true;
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_NOT_ANSWERED);
    CHECK_EQ_U64(test, withdraw(FIRST, KIT_ASKER), ASKBOOK_ALREADY_SETTLED);
    CHECK_EQ_MEM(test, &g_book, sizeof g_book, &g_before, sizeof g_before);
}

static void t_an_ask_without_an_item_is_closed_by_its_asker_alone(ctest_t *test) {
    begin();
    g_fact = (askbook_fact){.kind = ASKBOOK_ITEM_CLOSED};
    ask_about(FIRST, ASKBOOK_MONEY, (askbook_key){0});
    CHECK_EQ_U64(test, askbook_apply(&g_book, &g_fact), ASKBOOK_NOTHING_OPEN);
    CHECK_EQ_U64(test, kit_close_item(&g_book, KIT_ITEM), ASKBOOK_NOTHING_OPEN);
    CHECK_EQ_U64(test, withdraw(FIRST, KIT_ASKER + 1), ASKBOOK_MAY_NOT);
    CHECK_EQ_U64(test, withdraw(SECOND, KIT_ASKER), ASKBOOK_NO_SUCH_ASK);
    CHECK_EQ_U64(test, how(FIRST), ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, withdraw(FIRST, KIT_ASKER), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, how(FIRST), ASKBOOK_BY_WITHDRAWAL);
    CHECK_EQ_U64(test, g_book.open, 0);
}

static void t_a_stopped_version_withdraws_its_ask(ctest_t *test) {
    begin();
    ask_about(FIRST, ASKBOOK_LIVE_ONLY_FOR_YOU, kit_key(KIT_ITEM));
    ask_about(SECOND, ASKBOOK_VERSION_FOR_ALL, (askbook_key){0});
    ask_about(THIRD, ASKBOOK_APPROVE, kit_key(OTHER_ITEM));
    ask_about(FOURTH, ASKBOOK_CHOOSE, kit_key(KIT_ITEM));
    CHECK_EQ_U64(test, kit_stop_version(&g_book, KIT_NEWER), ASKBOOK_NOTHING_OPEN);
    CHECK_EQ_U64(test, kit_stop_version(&g_book, KIT_PAPER), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, how(FIRST), ASKBOOK_BY_WITHDRAWAL);
    CHECK_EQ_U64(test, how(SECOND), ASKBOOK_BY_WITHDRAWAL);
    CHECK_EQ_U64(test, how(THIRD), ASKBOOK_BY_WITHDRAWAL);
    CHECK_EQ_U64(test, how(FOURTH), ASKBOOK_STANDS_OPEN);
}

static void t_an_older_version_that_stops_withdraws_nothing(ctest_t *test) {
    begin();
    ask_about(FIRST, ASKBOOK_LIVE_ONLY_FOR_YOU, kit_key(KIT_ITEM));
    CHECK_EQ_U64(test, kit_newer(&g_book, FIRST, KIT_NEWER), ASKBOOK_APPLIED);
    CHECK_EQ_U64(test, kit_stop_version(&g_book, KIT_PAPER), ASKBOOK_NOTHING_OPEN);
    CHECK_EQ_U64(test, how(FIRST), ASKBOOK_STANDS_OPEN);
    CHECK_EQ_U64(test, kit_stop_version(&g_book, KIT_NEWER), ASKBOOK_APPLIED);
}

CTEST_SUITE("askbook_withdraw",
            {"a_closed_item_withdraws_its_asks", t_a_closed_item_withdraws_its_asks},
            {"what_is_withdrawn_stays_withdrawn", t_what_is_withdrawn_stays_withdrawn},
            {"an_ask_without_an_item_is_closed_by_its_asker_alone", t_an_ask_without_an_item_is_closed_by_its_asker_alone},
            {"a_stopped_version_withdraws_its_ask", t_a_stopped_version_withdraws_its_ask},
            {"an_older_version_that_stops_withdraws_nothing", t_an_older_version_that_stops_withdraws_nothing})
