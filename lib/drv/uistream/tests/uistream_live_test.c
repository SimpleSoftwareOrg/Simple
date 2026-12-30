#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/uistream/tests/uistreamkit.h"

enum { SMALL_UNIT = 8, BIG_UNIT = 20000, SETTLE_MS = 1000, TEN_SECONDS = 10000, MOST_IN_TEN = 41, LEAST_IN_TEN = 30 };

static bool settled_client(void) {
    (void)uistreamkit_client(10, NULL);
    return uistreamkit_go(SETTLE_MS);
}

static bool count_record(void *context, const rawfile_record *record) {
    uint32_t *count = context;
    (void)record;
    (*count)++;
    return true;
}

static uint32_t records_of_run(bool moving) {
    uint32_t count = 0;
    if (!uistreamkit_start(SMALL_UNIT)) return 0;
    uistreamkit_watch(true, true);
    uistreamkit.moving = moving;
    if (!settled_client() || !uistreamkit_go(TEN_SECONDS)) return 0;
    if (hostsim_stop(&uikit_sim) != ROOT_EXIT_OK) return 0;
    return hostsim_records(&uikit_sim, count_record, &count) == RAWFILE_OK ? count : 0;
}

static void t_a_live_redraw_stores_nothing(ctest_t *test) {
    uint32_t quiet = records_of_run(false);
    uint32_t draws = uistreamkit.draws;
    uint64_t delivered = uistreamkit_delivered(1);
    CHECK(test, quiet > 0);
    CHECK_EQ_U64(test, records_of_run(true), quiet);
    CHECK(test, uistreamkit.draws >= draws + LEAST_IN_TEN);
    CHECK(test, uistreamkit_delivered(1) >= delivered + LEAST_IN_TEN * SMALL_UNIT);
    CHECK_EQ_U64(test, uikit_kinds_in_file(STREAM_UI_ACTION), 0);
}

static void t_live_figures_draw_at_most_four_times_a_second(ctest_t *test) {
    uint32_t before;
    uint32_t asks;
    CHECK(test, uistreamkit_start(SMALL_UNIT));
    uistreamkit_watch(false, true);
    CHECK(test, settled_client());
    before = uistreamkit.draws;
    asks = uistreamkit.moved_asks;
    uistreamkit.moving = true;
    CHECK(test, uistreamkit_go(TEN_SECONDS));
    CHECK(test, uistreamkit.draws - before >= LEAST_IN_TEN && uistreamkit.draws - before <= MOST_IN_TEN);
    for (uint32_t index = before + 1u; index < uistreamkit.draws; index++) {
        CHECK(test, uistreamkit.draw_ms[index] - uistreamkit.draw_ms[index - 1u] >= UISTREAM_LIVE_MS);
    }
    CHECK(test, uistreamkit.moved_asks - asks >= TEN_SECONDS / UISTREAM_POLL_MS / 2);
}

static void t_a_move_said_once_too_early_is_drawn_later_and_once(ctest_t *test) {
    uint32_t before;
    CHECK(test, uistreamkit_start(SMALL_UNIT));
    uistreamkit_watch(false, true);
    CHECK(test, settled_client());
    before = uistreamkit.draws;
    uistreamkit.moved_once = true;
    CHECK(test, uistreamkit_go(UISTREAM_POLL_MS * 2));
    CHECK_EQ_U64(test, uistreamkit.draws, before + 1u);
    uistreamkit.moved_once = true;
    CHECK(test, uistreamkit_go(UISTREAM_POLL_MS * 2));
    CHECK(test, !uistreamkit.moved_once);
    CHECK_EQ_U64(test, uistreamkit.draws, before + 1u);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, uistreamkit.draws, before + 2u);
}

static void t_an_event_is_drawn_at_once_beside_live_figures(ctest_t *test) {
    uint32_t before;
    uint32_t client;
    CHECK(test, uistreamkit_start(SMALL_UNIT));
    uistreamkit_watch(false, true);
    client = uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    uistreamkit.moved_once = true;
    CHECK(test, uistreamkit_go(UISTREAM_POLL_MS * 2));
    before = uistreamkit.draws;
    uistreamkit.moved_once = true;
    CHECK(test, uistreamkit_more(client, 1, "{\"n\":1}\n"));
    CHECK(test, uistreamkit_go(UISTREAM_POLL_MS * 3));
    CHECK_EQ_U64(test, uistreamkit.draws, before + 1u);
    CHECK(test, uistreamkit.draw_ms[before] - uistreamkit.draw_ms[before - 1u] < UISTREAM_LIVE_MS);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, uistreamkit.draws, before + 1u);
}

static void t_a_client_that_does_not_read_becomes_stale_with_redraws(ctest_t *test) {
    const stream_view *view;
    CHECK(test, uistreamkit_start(BIG_UNIT));
    uistreamkit_watch(true, true);
    uistreamkit.moving = true;
    (void)uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_go(5000));
    CHECK_EQ_U64(test, uistream_slot_of(&uikit_driver, 0)->phase, UISTREAM_OPEN);
    CHECK_EQ_U64(test, uistream_slot_of(&uikit_driver, 0)->stale, 1);
    CHECK(test, uistreamkit_go(7000));
    view = uikit_view_of();
    CHECK(test, view != NULL && view->closed == 1);
    if (view == NULL) return;
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_STALLED_WRITE);
    CHECK_EQ_U64(test, view->last_sent, HOSTSIM_UNIX_ANS_BYTES);
}

static void t_a_slow_client_ends_as_stale_with_redraws(ctest_t *test) {
    const stream_view *view;
    uint32_t client;
    CHECK(test, uistreamkit_start(BIG_UNIT));
    uistreamkit_watch(true, true);
    uistreamkit.moving = true;
    client = uistreamkit_client(10, NULL);
    for (uint32_t round = 0; round < 14; round++) {
        CHECK(test, uistreamkit_go(5000));
        (void)hostsim_unix_client_drain(&uikit_unix, client, 512);
    }
    view = uikit_view_of();
    CHECK(test, view != NULL && view->closed == 1);
    if (view == NULL) return;
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_STALE_TIMEOUT);
    CHECK_EQ_U64(test, view->last_sent, uistreamkit_delivered(client));
}

CTEST_SUITE("uistream_live",
            {"a_live_redraw_stores_nothing", t_a_live_redraw_stores_nothing},
            {"live_figures_draw_at_most_four_times_a_second", t_live_figures_draw_at_most_four_times_a_second},
            {"a_move_said_once_too_early_is_drawn_later_and_once", t_a_move_said_once_too_early_is_drawn_later_and_once},
            {"an_event_is_drawn_at_once_beside_live_figures", t_an_event_is_drawn_at_once_beside_live_figures},
            {"a_client_that_does_not_read_becomes_stale_with_redraws",
             t_a_client_that_does_not_read_becomes_stale_with_redraws},
            {"a_slow_client_ends_as_stale_with_redraws", t_a_slow_client_ends_as_stale_with_redraws})
