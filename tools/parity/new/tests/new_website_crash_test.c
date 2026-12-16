#include "ctest/ctest.h"
#include "tools/parity/new/tests/newkit.h"
#include "tools/parity/new/tests/sitefake.h"

enum { BEFORE = 24, REACH = 24, PARTS = 2, FEWEST = 20 };

static const sitefake_story book = {SITEFAKE_BOOK, SITEFAKE_ANSWERED, NULL};
static const sitefake_story book_landed = {SITEFAKE_BOOK, SITEFAKE_LANDED_UNANSWERED, NULL};
static const sitefake_story book_lost = {SITEFAKE_BOOK, SITEFAKE_LOST_UNANSWERED, NULL};
static const sitefake_story update = {SITEFAKE_UPDATE, SITEFAKE_ANSWERED, NULL};
static const sitefake_story cancel = {SITEFAKE_CANCEL, SITEFAKE_ANSWERED, NULL};
static const sitefake_story check = {SITEFAKE_UPDATE, SITEFAKE_ANSWERED, "query.select.check"};
static const sitefake_story changed = {SITEFAKE_UPDATE, SITEFAKE_ANSWERED, "query.select.changed"};

static void check_nothing_changed(ctest_t *test) {
    CHECK(test, !sitefake_change_answered());
    CHECK(test, sitefake_unchanged());
}

static void check_changed_once(ctest_t *test, const sitefake_story *story) {
    uint32_t most = story->first == SITEFAKE_LOST_UNANSWERED ? 2u : 1u;
    CHECK_EQ_U64(test, sitefake_landed(), 1);
    CHECK(test, sitefake_sent() <= most);
    CHECK(test, sitefake_holds_change());
    CHECK(test, sitefake_shown());
}

static void check_end(ctest_t *test, const sitefake_story *story, bool died_stopping) {
    CHECK_EQ_U64(test, newkit_runner()->crash.open_calls, 0);
    if (died_stopping || !sitefake_reads_answered()) CHECK_EQ_I64(test, sitefake_start_again(), PARITY_NEW_OK);
    CHECK(test, sitefake_reads_answered());
    CHECK(test, sitefake_nothing_waits());
    if (sitefake_sent() == 0 && !sitefake_shown()) check_nothing_changed(test);
    else check_changed_once(test, story);
}

static uint64_t first_point(ctest_t *test, const sitefake_story *story) {
    uint64_t served;
    CHECK_EQ_I64(test, sitefake_run(story, 0), PARITY_NEW_OK);
    CHECK_EQ_U64(test, newkit_runner()->crash.crashes, 0);
    CHECK(test, sitefake_change_answered());
    check_end(test, story, false);
    served = newkit_runner()->crash.served_at;
    CHECK(test, served > BEFORE);
    return served > BEFORE ? served - BEFORE : 1;
}

static void sweep(ctest_t *test, const sitefake_story *story, uint64_t part) {
    uint64_t first = first_point(test, story);
    uint32_t judged = 0;
    for (uint64_t point = first + part; point < first + BEFORE + REACH; point += PARTS) {
        parity_new_rc result = sitefake_run(story, point);
        if (result == PARITY_NEW_OK && newkit_runner()->crash.crashes == 0) break;
        CHECK(test, result == PARITY_NEW_OK ? newkit_runner()->crash.crashes == 1 : result == PARITY_NEW_E_HOST);
        check_end(test, story, result == PARITY_NEW_E_HOST);
        judged++;
    }
    CHECK(test, judged >= FEWEST);
}

static void t_book_even(ctest_t *test) { sweep(test, &book, 0); }
static void t_book_odd(ctest_t *test) { sweep(test, &book, 1); }
static void t_book_landed_even(ctest_t *test) { sweep(test, &book_landed, 0); }
static void t_book_landed_odd(ctest_t *test) { sweep(test, &book_landed, 1); }
static void t_book_lost_even(ctest_t *test) { sweep(test, &book_lost, 0); }
static void t_book_lost_odd(ctest_t *test) { sweep(test, &book_lost, 1); }
static void t_update_even(ctest_t *test) { sweep(test, &update, 0); }
static void t_update_odd(ctest_t *test) { sweep(test, &update, 1); }
static void t_cancel_even(ctest_t *test) { sweep(test, &cancel, 0); }
static void t_cancel_odd(ctest_t *test) { sweep(test, &cancel, 1); }
static void t_check_even(ctest_t *test) { sweep(test, &check, 0); }
static void t_check_odd(ctest_t *test) { sweep(test, &check, 1); }
static void t_changed_even(ctest_t *test) { sweep(test, &changed, 0); }
static void t_changed_odd(ctest_t *test) { sweep(test, &changed, 1); }

CTEST_SUITE("new_website_crash", {"book_even", t_book_even}, {"book_odd", t_book_odd}, {"book_landed_even", t_book_landed_even},
            {"book_landed_odd", t_book_landed_odd}, {"book_lost_even", t_book_lost_even}, {"book_lost_odd", t_book_lost_odd},
            {"update_even", t_update_even}, {"update_odd", t_update_odd}, {"cancel_even", t_cancel_even}, {"cancel_odd", t_cancel_odd},
            {"check_even", t_check_even}, {"check_odd", t_check_odd}, {"changed_even", t_changed_even}, {"changed_odd", t_changed_odd})
