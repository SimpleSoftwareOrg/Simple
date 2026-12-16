#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

static const int64_t december_five_20_00_utc = 1796500800;
static const int64_t july_four_18_30_utc = 1783189800;

static const char *const others =
    "access: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
    "website: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"
    "viva: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n";

static char expected[2048];

static bool status_is(const char *pos_line) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_STATUS, SYNC_OUTCOME_STATUS, 0);
    view_bench_reply reply = {.is_error = false, .text = expected};
    strcpy(expected, "4 outside systems.\n");
    strcat(expected, pos_line);
    strcat(expected, others);
    if (view_bench_publish_status() != EVTEST_OK) return false;
    return sync_view_bench_reply_is(&answered, "", &reply);
}

static void t_receipts_voided_as_gone_are_shown_with_the_last_time(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_status()->gone.count = 6;
    view_bench_status()->gone.last_s = december_five_20_00_utc;
    CHECK(test, status_is("pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                          "receipts voided as gone from iCash: 6 (last 2026-12-05 22:00); idle.\n"));
}

static void t_receipts_voided_as_gone_follow_the_skipped_records(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_status()->adapters[OUTSIDE_STATUS_ICASH].skipped = 2;
    view_bench_status()->gone.count = 1;
    view_bench_status()->gone.last_s = july_four_18_30_utc;
    CHECK(test, status_is("pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                          "skipped records 2; receipts voided as gone from iCash: 1 (last 2026-07-04 21:30); idle.\n"));
}

static void t_a_cut_listing_is_said_to_be_incomplete(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_status()->list.cut[OUTSIDE_STATUS_LIST_ITEMS] = 1;
    CHECK(test, status_is("pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                          "the product list is incomplete; idle.\n"));
    view_bench_status()->list.cut[OUTSIDE_STATUS_LIST_GROUPS] = 1;
    CHECK(test, status_is("pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                          "the product list is incomplete; the category list is incomplete; idle.\n"));
    memset(view_bench_status()->list.cut, 0, sizeof view_bench_status()->list.cut);
    view_bench_status()->list.cut[OUTSIDE_STATUS_LIST_COMPLETED] = 1;
    view_bench_status()->list.cut[OUTSIDE_STATUS_LIST_DELETED] = 1;
    view_bench_status()->list.cut[OUTSIDE_STATUS_LIST_OPEN] = 1;
    CHECK(test, status_is("pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                          "the list of completed receipts is incomplete; the list of deleted receipts is incomplete; "
                          "the list of open receipts is incomplete; idle.\n"));
}

static void t_no_receipts_voided_as_gone_shows_nothing(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_status()->gone.last_s = december_five_20_00_utc;
    CHECK(test, status_is("pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n"));
}

static void t_a_gone_count_without_a_time_shows_no_time(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_status()->gone.count = 3;
    CHECK(test, status_is("pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                          "receipts voided as gone from iCash: 3; idle.\n"));
}

static void t_refused_voids_are_shown_after_the_voided_receipts(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_status()->gone.count = 3;
    view_bench_status()->gone.refused = 2;
    CHECK(test, status_is("pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                          "receipts voided as gone from iCash: 3; void refused: 2; idle.\n"));
    CHECK(test, sync_view_bench_open());
    view_bench_status()->gone.refused = 1;
    CHECK(test, status_is("pos: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                          "void refused: 1; idle.\n"));
}

CTEST_SUITE("sync_view_gone",
            {"receipts_voided_as_gone_are_shown_with_the_last_time",
             t_receipts_voided_as_gone_are_shown_with_the_last_time},
            {"a_cut_listing_is_said_to_be_incomplete", t_a_cut_listing_is_said_to_be_incomplete},
            {"receipts_voided_as_gone_follow_the_skipped_records", t_receipts_voided_as_gone_follow_the_skipped_records},
            {"no_receipts_voided_as_gone_shows_nothing", t_no_receipts_voided_as_gone_shows_nothing},
            {"a_gone_count_without_a_time_shows_no_time", t_a_gone_count_without_a_time_shows_no_time},
            {"refused_voids_are_shown_after_the_voided_receipts", t_refused_voids_are_shown_after_the_voided_receipts})
