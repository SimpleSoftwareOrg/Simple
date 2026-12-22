#include <stdbool.h>
#include <stdint.h>

#include "tools/e2e/app/tests/newkit.h"
#include "tools/e2e/app/tests/websweep.h"

enum { WEBSWEEP_BEFORE = 24, WEBSWEEP_REACH = 24, WEBSWEEP_FEWEST = 10 };

static void websweep_check_nothing_changed(ctest_t *test) {
    CHECK(test, !sitefake_change_answered());
    CHECK(test, sitefake_unchanged());
}

static void websweep_check_changed_once(ctest_t *test, const sitefake_story *story) {
    uint32_t most = story->first == SITEFAKE_LOST_UNANSWERED ? 2u : 1u;
    CHECK_EQ_U64(test, sitefake_landed(), 1);
    CHECK(test, sitefake_sent() <= most);
    CHECK(test, sitefake_holds_change());
    CHECK(test, sitefake_shown());
}

static void websweep_check_end(ctest_t *test, const sitefake_story *story, bool died_stopping) {
    CHECK_EQ_U64(test, newkit_runner()->crash.open_calls, 0);
    if (died_stopping || !sitefake_reads_answered()) CHECK_EQ_I64(test, sitefake_start_again(), E2E_OK);
    CHECK(test, sitefake_reads_answered());
    CHECK(test, sitefake_nothing_waits());
    if (sitefake_sent() == 0 && !sitefake_shown()) websweep_check_nothing_changed(test);
    else websweep_check_changed_once(test, story);
}

static uint64_t websweep_first_point(ctest_t *test, const sitefake_story *story) {
    uint64_t served;
    CHECK_EQ_I64(test, sitefake_run(story, 0), E2E_OK);
    CHECK_EQ_U64(test, newkit_runner()->crash.crashes, 0);
    CHECK(test, sitefake_change_answered());
    websweep_check_end(test, story, false);
    served = newkit_runner()->crash.served_at;
    CHECK(test, served > WEBSWEEP_BEFORE);
    return served > WEBSWEEP_BEFORE ? served - WEBSWEEP_BEFORE : 1;
}

void websweep_run(ctest_t *test, const sitefake_story *story, uint64_t part) {
    uint64_t first = websweep_first_point(test, story);
    uint32_t judged = 0;
    for (uint64_t point = first + part; point < first + WEBSWEEP_BEFORE + WEBSWEEP_REACH; point += WEBSWEEP_PARTS) {
        e2e_rc result = sitefake_run(story, point);
        if (result == E2E_OK && newkit_runner()->crash.crashes == 0) break;
        CHECK(test, result == E2E_OK ? newkit_runner()->crash.crashes == 1 : result == E2E_E_HOST);
        websweep_check_end(test, story, result == E2E_E_HOST);
        judged++;
    }
    CHECK(test, judged >= WEBSWEEP_FEWEST);
}
