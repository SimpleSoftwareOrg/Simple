#include <stdbool.h>
#include <stdint.h>

#include "tools/e2e/app/tests/icashsweep.h"
#include "tools/e2e/app/tests/newkit.h"

enum { ICASHSWEEP_BEFORE = 18, ICASHSWEEP_STRIDE = 8, ICASHSWEEP_RUN = 4, ICASHSWEEP_FEWEST = 2 };

static bool icashsweep_is_add(const icashsweep_row *row) {
    return row->story.change == ICASHFAKE_ITEM_ADD || row->story.change == ICASHFAKE_GROUP_ADD;
}

static void icashsweep_check_sent(ctest_t *test, const icashsweep_row *row, uint32_t sent) {
    CHECK(test, sent >= row->least && sent <= row->most);
    CHECK(test, icashfake_shown_once());
    CHECK(test, !icashsweep_is_add(row) || icashfake_listed_between_sends());
}

static bool icashsweep_loses(const icashsweep_row *row) {
    return row->story.first == ICASHFAKE_LOST_UNANSWERED || row->story.first == ICASHFAKE_LOST_TWICE;
}

static void icashsweep_check_stopped(ctest_t *test, const icashsweep_row *row, uint32_t sent) {
    CHECK(test, icashsweep_is_add(row) && icashsweep_loses(row) && sent >= 1 && sent <= 2);
    CHECK(test, !icashfake_shown_once() && icashfake_listed_between_sends());
}

static void icashsweep_check_end(ctest_t *test, const icashsweep_row *row, bool died_stopping) {
    uint32_t sent;
    CHECK_EQ_U64(test, newkit_runner()->crash.repeats, 0);
    CHECK_EQ_U64(test, newkit_runner()->crash.open_calls, 0);
    if (died_stopping || !icashfake_reads_answered()) CHECK_EQ_I64(test, icashfake_start_again(), E2E_OK);
    sent = icashfake_sent();
    CHECK(test, icashfake_reads_answered());
    if (icashfake_stopped()) {
        icashsweep_check_stopped(test, row, sent);
        return;
    }
    CHECK(test, icashfake_nothing_waits());
    if (sent == 0 && !icashfake_change_answered()) {
        CHECK(test, !icashfake_shown_once());
        return;
    }
    icashsweep_check_sent(test, row, sent);
}

static uint64_t icashsweep_first_point(ctest_t *test, const icashsweep_row *row) {
    uint64_t served;
    CHECK_EQ_I64(test, icashfake_run(&row->story, 0), E2E_OK);
    CHECK_EQ_U64(test, newkit_runner()->crash.crashes, 0);
    CHECK(test, icashfake_change_answered() && icashfake_reads_answered());
    icashsweep_check_end(test, row, false);
    served = newkit_runner()->crash.served_at;
    CHECK(test, served > ICASHSWEEP_BEFORE);
    return served > ICASHSWEEP_BEFORE ? served - ICASHSWEEP_BEFORE : 1;
}

static uint64_t icashsweep_next_offset(uint64_t offset) {
    uint64_t dense = ICASHSWEEP_BEFORE + ICASHSWEEP_CLOSE;
    uint64_t period = (uint64_t)ICASHSWEEP_RUN * ICASHSWEEP_STRIDE;
    if (offset < dense + ICASHSWEEP_RUN - 1u) return offset + 1u;
    if ((offset - dense) % period < ICASHSWEEP_RUN - 1u) return offset + 1u;
    return offset + period - (ICASHSWEEP_RUN - 1u);
}

static bool icashsweep_judge_point(ctest_t *test, const icashsweep_row *row, uint64_t point) {
    e2e_rc result = icashfake_run(&row->story, point);
    if (result == E2E_OK && newkit_runner()->crash.crashes == 0) return false;
    CHECK(test, result == E2E_OK ? newkit_runner()->crash.crashes == 1 : result == E2E_E_HOST);
    icashsweep_check_end(test, row, result == E2E_E_HOST);
    return true;
}

void icashsweep_run(ctest_t *test, const icashsweep_row *row, uint32_t slice) {
    uint64_t first = icashsweep_first_point(test, row);
    uint32_t judged = 0;
    uint32_t ordinal = 0;
    for (uint64_t offset = 0; offset < ICASHSWEEP_BEFORE + row->reach; offset = icashsweep_next_offset(offset)) {
        if (ordinal++ % ICASHSWEEP_SLICES != slice) continue;
        if (!icashsweep_judge_point(test, row, first + offset)) break;
        judged++;
    }
    CHECK(test, judged >= ICASHSWEEP_FEWEST);
}
