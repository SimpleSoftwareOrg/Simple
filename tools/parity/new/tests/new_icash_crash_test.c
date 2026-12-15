#include "ctest/ctest.h"
#include "tools/parity/new/tests/icashfake.h"
#include "tools/parity/new/tests/newkit.h"

enum { BEFORE = 18, CLOSE = 12, STRIDE = 8, PARTS = 4, FEWEST = 7, FAR = 400, LATE_S = 240 };

typedef struct crash_row {
    icashfake_story story;
    uint32_t least;
    uint32_t most;
    uint32_t reach;
} crash_row;

static const crash_row item_add = {{ICASHFAKE_ITEM_ADD, ICASHFAKE_ANSWERED, NULL, 0, false, false}, 1, 1, FAR};
static const crash_row item_add_landed = {{ICASHFAKE_ITEM_ADD, ICASHFAKE_LANDED_UNANSWERED, NULL, 0, false, false}, 1, 1, FAR};
static const crash_row item_add_lost = {{ICASHFAKE_ITEM_ADD, ICASHFAKE_LOST_UNANSWERED, NULL, 0, false, false}, 2, 2, FAR};
static const crash_row group_add = {{ICASHFAKE_GROUP_ADD, ICASHFAKE_ANSWERED, NULL, 0, false, false}, 1, 1, FAR};
static const crash_row group_add_landed = {{ICASHFAKE_GROUP_ADD, ICASHFAKE_LANDED_UNANSWERED, NULL, 0, false, false}, 1, 1, FAR};
static const crash_row group_add_lost = {{ICASHFAKE_GROUP_ADD, ICASHFAKE_LOST_UNANSWERED, NULL, 0, false, false}, 2, 2, FAR};
static const crash_row item_add_late = {{ICASHFAKE_ITEM_ADD, ICASHFAKE_LANDED_UNANSWERED, NULL, LATE_S, false, false}, 1, 1, FAR};
static const crash_row group_add_late = {{ICASHFAKE_GROUP_ADD, ICASHFAKE_LANDED_UNANSWERED, NULL, LATE_S, false, false}, 1, 1, FAR};
static const crash_row item_add_twice = {{ICASHFAKE_ITEM_ADD, ICASHFAKE_LOST_TWICE, NULL, 0, false, false}, 1, 2, FAR};
static const crash_row group_add_twice = {{ICASHFAKE_GROUP_ADD, ICASHFAKE_LOST_TWICE, NULL, 0, false, false}, 1, 2, FAR};
static const crash_row item_update = {{ICASHFAKE_ITEM_UPDATE, ICASHFAKE_ANSWERED, NULL, 0, false, false}, 1, 2, FAR};
static const crash_row item_update_lost = {{ICASHFAKE_ITEM_UPDATE, ICASHFAKE_LOST_UNANSWERED, NULL, 0, false, false}, 2, 3, FAR};
static const crash_row group_update = {{ICASHFAKE_GROUP_UPDATE, ICASHFAKE_ANSWERED, NULL, 0, false, false}, 1, 2, FAR};
static const crash_row group_update_lost = {{ICASHFAKE_GROUP_UPDATE, ICASHFAKE_LOST_UNANSWERED, NULL, 0, false, false}, 2, 3, FAR};
static const crash_row at_login = {{ICASHFAKE_ITEM_UPDATE, ICASHFAKE_ANSWERED, "login", 0, false, false}, 1, 2, CLOSE};
static const crash_row at_listing = {{ICASHFAKE_ITEM_UPDATE, ICASHFAKE_ANSWERED, "get-sale-items", 0, false, false}, 1, 2, CLOSE};

static bool is_add(const crash_row *row) {
    return row->story.change == ICASHFAKE_ITEM_ADD || row->story.change == ICASHFAKE_GROUP_ADD;
}

static void check_sent(ctest_t *test, const crash_row *row, uint32_t sent) {
    CHECK(test, sent >= row->least && sent <= row->most);
    CHECK(test, icashfake_shown_once());
    CHECK(test, !is_add(row) || icashfake_listed_between_sends());
}

static bool loses(const crash_row *row) {
    return row->story.first == ICASHFAKE_LOST_UNANSWERED || row->story.first == ICASHFAKE_LOST_TWICE;
}

static void check_stopped(ctest_t *test, const crash_row *row, uint32_t sent) {
    CHECK(test, is_add(row) && loses(row) && sent >= 1 && sent <= 2);
    CHECK(test, !icashfake_shown_once() && icashfake_listed_between_sends());
}

static void check_end(ctest_t *test, const crash_row *row, bool died_stopping) {
    uint32_t sent;
    CHECK_EQ_U64(test, newkit_runner()->crash.repeats, 0);
    CHECK_EQ_U64(test, newkit_runner()->crash.open_calls, 0);
    if (died_stopping || !icashfake_reads_answered()) CHECK_EQ_I64(test, icashfake_start_again(), PARITY_NEW_OK);
    sent = icashfake_sent();
    CHECK(test, icashfake_reads_answered());
    if (icashfake_stopped()) {
        check_stopped(test, row, sent);
        return;
    }
    CHECK(test, icashfake_nothing_waits());
    if (sent == 0 && !icashfake_change_answered()) {
        CHECK(test, !icashfake_shown_once());
        return;
    }
    check_sent(test, row, sent);
}

static uint64_t first_point(ctest_t *test, const crash_row *row) {
    uint64_t served;
    CHECK_EQ_I64(test, icashfake_run(&row->story, 0), PARITY_NEW_OK);
    CHECK_EQ_U64(test, newkit_runner()->crash.crashes, 0);
    CHECK(test, icashfake_change_answered() && icashfake_reads_answered());
    check_end(test, row, false);
    served = newkit_runner()->crash.served_at;
    CHECK(test, served > BEFORE);
    return served > BEFORE ? served - BEFORE : 1;
}

static uint64_t next_point(uint64_t point, uint64_t first) {
    uint64_t step = point < first + BEFORE + CLOSE ? PARTS : (uint64_t)PARTS * STRIDE;
    return point + step;
}

static void sweep(ctest_t *test, const crash_row *row, uint64_t part) {
    uint64_t first = first_point(test, row);
    uint32_t judged = 0;
    for (uint64_t point = first + part; point < first + BEFORE + row->reach; point = next_point(point, first)) {
        parity_new_rc result = icashfake_run(&row->story, point);
        if (result == PARITY_NEW_OK && newkit_runner()->crash.crashes == 0) break;
        CHECK(test, result == PARITY_NEW_OK ? newkit_runner()->crash.crashes == 1 : result == PARITY_NEW_E_HOST);
        check_end(test, row, result == PARITY_NEW_E_HOST);
        judged++;
    }
    CHECK(test, judged >= FEWEST);
}

static void t_item_add_first(ctest_t *test) { sweep(test, &item_add, 0); }
static void t_item_add_second(ctest_t *test) { sweep(test, &item_add, 1); }
static void t_item_add_third(ctest_t *test) { sweep(test, &item_add, 2); }
static void t_item_add_last(ctest_t *test) { sweep(test, &item_add, 3); }
static void t_item_add_landed_first(ctest_t *test) { sweep(test, &item_add_landed, 0); }
static void t_item_add_landed_second(ctest_t *test) { sweep(test, &item_add_landed, 1); }
static void t_item_add_landed_third(ctest_t *test) { sweep(test, &item_add_landed, 2); }
static void t_item_add_landed_last(ctest_t *test) { sweep(test, &item_add_landed, 3); }
static void t_item_add_lost_first(ctest_t *test) { sweep(test, &item_add_lost, 0); }
static void t_item_add_lost_second(ctest_t *test) { sweep(test, &item_add_lost, 1); }
static void t_item_add_lost_third(ctest_t *test) { sweep(test, &item_add_lost, 2); }
static void t_item_add_lost_last(ctest_t *test) { sweep(test, &item_add_lost, 3); }
static void t_group_add_first(ctest_t *test) { sweep(test, &group_add, 0); }
static void t_group_add_second(ctest_t *test) { sweep(test, &group_add, 1); }
static void t_group_add_third(ctest_t *test) { sweep(test, &group_add, 2); }
static void t_group_add_last(ctest_t *test) { sweep(test, &group_add, 3); }
static void t_group_add_landed_first(ctest_t *test) { sweep(test, &group_add_landed, 0); }
static void t_group_add_landed_second(ctest_t *test) { sweep(test, &group_add_landed, 1); }
static void t_group_add_landed_third(ctest_t *test) { sweep(test, &group_add_landed, 2); }
static void t_group_add_landed_last(ctest_t *test) { sweep(test, &group_add_landed, 3); }
static void t_group_add_lost_first(ctest_t *test) { sweep(test, &group_add_lost, 0); }
static void t_group_add_lost_second(ctest_t *test) { sweep(test, &group_add_lost, 1); }
static void t_group_add_lost_third(ctest_t *test) { sweep(test, &group_add_lost, 2); }
static void t_group_add_lost_last(ctest_t *test) { sweep(test, &group_add_lost, 3); }
static void t_item_add_late_first(ctest_t *test) { sweep(test, &item_add_late, 0); }
static void t_item_add_late_second(ctest_t *test) { sweep(test, &item_add_late, 1); }
static void t_item_add_late_third(ctest_t *test) { sweep(test, &item_add_late, 2); }
static void t_item_add_late_last(ctest_t *test) { sweep(test, &item_add_late, 3); }
static void t_group_add_late_first(ctest_t *test) { sweep(test, &group_add_late, 0); }
static void t_group_add_late_second(ctest_t *test) { sweep(test, &group_add_late, 1); }
static void t_group_add_late_third(ctest_t *test) { sweep(test, &group_add_late, 2); }
static void t_group_add_late_last(ctest_t *test) { sweep(test, &group_add_late, 3); }
static void t_item_add_twice_first(ctest_t *test) { sweep(test, &item_add_twice, 0); }
static void t_item_add_twice_second(ctest_t *test) { sweep(test, &item_add_twice, 1); }
static void t_item_add_twice_third(ctest_t *test) { sweep(test, &item_add_twice, 2); }
static void t_item_add_twice_last(ctest_t *test) { sweep(test, &item_add_twice, 3); }
static void t_group_add_twice_first(ctest_t *test) { sweep(test, &group_add_twice, 0); }
static void t_group_add_twice_second(ctest_t *test) { sweep(test, &group_add_twice, 1); }
static void t_group_add_twice_third(ctest_t *test) { sweep(test, &group_add_twice, 2); }
static void t_group_add_twice_last(ctest_t *test) { sweep(test, &group_add_twice, 3); }
static void t_item_update_first(ctest_t *test) { sweep(test, &item_update, 0); }
static void t_item_update_second(ctest_t *test) { sweep(test, &item_update, 1); }
static void t_item_update_third(ctest_t *test) { sweep(test, &item_update, 2); }
static void t_item_update_last(ctest_t *test) { sweep(test, &item_update, 3); }
static void t_item_update_lost_first(ctest_t *test) { sweep(test, &item_update_lost, 0); }
static void t_item_update_lost_second(ctest_t *test) { sweep(test, &item_update_lost, 1); }
static void t_item_update_lost_third(ctest_t *test) { sweep(test, &item_update_lost, 2); }
static void t_item_update_lost_last(ctest_t *test) { sweep(test, &item_update_lost, 3); }
static void t_group_update_first(ctest_t *test) { sweep(test, &group_update, 0); }
static void t_group_update_second(ctest_t *test) { sweep(test, &group_update, 1); }
static void t_group_update_third(ctest_t *test) { sweep(test, &group_update, 2); }
static void t_group_update_last(ctest_t *test) { sweep(test, &group_update, 3); }
static void t_group_update_lost_first(ctest_t *test) { sweep(test, &group_update_lost, 0); }
static void t_group_update_lost_second(ctest_t *test) { sweep(test, &group_update_lost, 1); }
static void t_group_update_lost_third(ctest_t *test) { sweep(test, &group_update_lost, 2); }
static void t_group_update_lost_last(ctest_t *test) { sweep(test, &group_update_lost, 3); }
static void t_at_login_first(ctest_t *test) { sweep(test, &at_login, 0); }
static void t_at_login_second(ctest_t *test) { sweep(test, &at_login, 1); }
static void t_at_login_third(ctest_t *test) { sweep(test, &at_login, 2); }
static void t_at_login_last(ctest_t *test) { sweep(test, &at_login, 3); }
static void t_at_listing_first(ctest_t *test) { sweep(test, &at_listing, 0); }
static void t_at_listing_second(ctest_t *test) { sweep(test, &at_listing, 1); }
static void t_at_listing_third(ctest_t *test) { sweep(test, &at_listing, 2); }
static void t_at_listing_last(ctest_t *test) { sweep(test, &at_listing, 3); }

CTEST_SUITE("new_icash_crash",
            {"item_add_first", t_item_add_first}, {"item_add_second", t_item_add_second}, {"item_add_third", t_item_add_third},
            {"item_add_last", t_item_add_last}, {"item_add_landed_first", t_item_add_landed_first}, {"item_add_landed_second", t_item_add_landed_second},
            {"item_add_landed_third", t_item_add_landed_third}, {"item_add_landed_last", t_item_add_landed_last},
            {"item_add_lost_first", t_item_add_lost_first}, {"item_add_lost_second", t_item_add_lost_second}, {"item_add_lost_third", t_item_add_lost_third},
            {"item_add_lost_last", t_item_add_lost_last}, {"group_add_first", t_group_add_first}, {"group_add_second", t_group_add_second},
            {"group_add_third", t_group_add_third}, {"group_add_last", t_group_add_last}, {"group_add_landed_first", t_group_add_landed_first},
            {"group_add_landed_second", t_group_add_landed_second}, {"group_add_landed_third", t_group_add_landed_third},
            {"group_add_landed_last", t_group_add_landed_last}, {"group_add_lost_first", t_group_add_lost_first},
            {"group_add_lost_second", t_group_add_lost_second}, {"group_add_lost_third", t_group_add_lost_third},
            {"group_add_lost_last", t_group_add_lost_last}, {"item_add_late_first", t_item_add_late_first}, {"item_add_late_second", t_item_add_late_second},
            {"item_add_late_third", t_item_add_late_third}, {"item_add_late_last", t_item_add_late_last}, {"group_add_late_first", t_group_add_late_first},
            {"group_add_late_second", t_group_add_late_second}, {"group_add_late_third", t_group_add_late_third},
            {"group_add_late_last", t_group_add_late_last}, {"item_add_twice_first", t_item_add_twice_first},
            {"item_add_twice_second", t_item_add_twice_second}, {"item_add_twice_third", t_item_add_twice_third},
            {"item_add_twice_last", t_item_add_twice_last}, {"group_add_twice_first", t_group_add_twice_first},
            {"group_add_twice_second", t_group_add_twice_second}, {"group_add_twice_third", t_group_add_twice_third},
            {"group_add_twice_last", t_group_add_twice_last}, {"item_update_first", t_item_update_first}, {"item_update_second", t_item_update_second},
            {"item_update_third", t_item_update_third}, {"item_update_last", t_item_update_last}, {"item_update_lost_first", t_item_update_lost_first},
            {"item_update_lost_second", t_item_update_lost_second}, {"item_update_lost_third", t_item_update_lost_third},
            {"item_update_lost_last", t_item_update_lost_last}, {"group_update_first", t_group_update_first}, {"group_update_second", t_group_update_second},
            {"group_update_third", t_group_update_third}, {"group_update_last", t_group_update_last}, {"group_update_lost_first", t_group_update_lost_first},
            {"group_update_lost_second", t_group_update_lost_second}, {"group_update_lost_third", t_group_update_lost_third},
            {"group_update_lost_last", t_group_update_lost_last}, {"at_login_first", t_at_login_first}, {"at_login_second", t_at_login_second},
            {"at_login_third", t_at_login_third}, {"at_login_last", t_at_login_last}, {"at_listing_first", t_at_listing_first},
            {"at_listing_second", t_at_listing_second}, {"at_listing_third", t_at_listing_third}, {"at_listing_last", t_at_listing_last})
