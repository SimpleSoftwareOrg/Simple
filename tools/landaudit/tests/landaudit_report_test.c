#include <string.h>

#include "ctest/ctest.h"
#include "tools/landaudit/tests/landaudit_kit.h"

static landaudit_state g_state;
static landaudit_kit_capture g_capture;

static void t_report_ends_with_clean_days_and_has_compare(ctest_t *test) {
    landaudit_out out = {&g_capture, landaudit_kit_writer};
    landaudit_reset(&g_state);
    memset(&g_capture, 0, sizeof g_capture);
    uint64_t day_zero = 1769904000u;
    landaudit_kit_commit_spec cspec = {1u, 1u, 1u, day_zero + 50u, 1u, 1u, 0u};
    landaudit_kit_record_spec rspec = {1u, day_zero, day_zero + 50u, day_zero + 90u, 1u, 1u, 0u, LANDAUDIT_UNDO_NONE,
                                       false, 0u};
    landaudit_kit_add_commit(&g_state, &cspec);
    landaudit_kit_add_record(&g_state, &rspec);
    g_state.has_old_times = true;
    g_state.old_times[LANDAUDIT_METRIC_LANDED][0] = 100u;
    g_state.old_count[LANDAUDIT_METRIC_LANDED] = 1u;
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK(test, landaudit_write_report(&g_state, &out));
    core_str_t text = {g_capture.bytes, g_capture.used};
    CHECK(test, landaudit_kit_has_text(text, "time\t2026-02-01\toffered_to_landed\t50\t50\t1\n"));
    CHECK(test, landaudit_kit_has_text(text, "compare\toffered_to_landed\t50\t50\t100\t100\t0.50\tmet\n"));
    CHECK(test, landaudit_kit_has_text(text, "compare\toffered_to_good\t90\t90\t-\t-\t-\tunknown\n"));
    CHECK(test, landaudit_kit_has_text(text, "day\t2026-02-01\t1\t0\n"));
    const char *last = "clean_days\t1\n";
    size_t last_len = strlen(last);
    CHECK(test, text.len >= last_len);
    CHECK_EQ_MEM(test, text.ptr + text.len - last_len, last_len, last, last_len);
}

static void t_report_propagates_write_failure(ctest_t *test) {
    landaudit_out out = {&g_capture, landaudit_kit_writer};
    landaudit_reset(&g_state);
    memset(&g_capture, 0, sizeof g_capture);
    landaudit_kit_commit_spec cspec = {1u, 1u, 1u, 1769904000u, 1u, 1u, 0u};
    landaudit_kit_add_commit(&g_state, &cspec);
    g_capture.fail_on_write = true;
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK(test, !landaudit_write_report(&g_state, &out));
    CHECK(test, !landaudit_write_branch_list(&g_state, &out));
}

static void t_report_propagates_failure_of_the_last_lines(ctest_t *test) {
    landaudit_out out = {&g_capture, landaudit_kit_writer};
    landaudit_reset(&g_state);
    memset(&g_capture, 0, sizeof g_capture);
    landaudit_kit_commit_spec commit = {1u, 1u, 1u, 1769904000u, 1u, 1u, 0u};
    landaudit_kit_record_spec rec = {1u, 0u, 1769904000u, 0u, 1u, 1u, 0u, LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_commit(&g_state, &commit);
    landaudit_kit_add_record(&g_state, &rec);
    CHECK(test, landaudit_kit_compare(&g_state));
    size_t last_line = strlen("clean_days\t1\n");
    g_capture.used = LANDAUDIT_KIT_OUT_BYTES - last_line;
    CHECK(test, !landaudit_write_report(&g_state, &out));

    landaudit_reset(&g_state);
    CHECK(test, landaudit_kit_compare(&g_state));
    g_capture.used = LANDAUDIT_KIT_OUT_BYTES - last_line;
    CHECK(test, landaudit_write_report(&g_state, &out));
    CHECK(test, !landaudit_write_report(&g_state, &out));
}

static void t_time_row_emitted_when_record_day_differs_from_commit_day(ctest_t *test) {
    landaudit_out out = {&g_capture, landaudit_kit_writer};
    landaudit_reset(&g_state);
    memset(&g_capture, 0, sizeof g_capture);
    uint64_t jan_end = 1769903999u;
    uint64_t feb_start = 1769904000u;
    landaudit_kit_commit_spec cspec = {1u, 1u, 1u, jan_end, 1u, 1u, 0u};
    landaudit_kit_record_spec rspec = {1u, feb_start, feb_start + 10u, feb_start + 20u, 1u, 1u, 0u,
                                       LANDAUDIT_UNDO_NONE, false, 0u};
    landaudit_kit_add_commit(&g_state, &cspec);
    landaudit_kit_add_record(&g_state, &rspec);
    g_state.has_old_times = true;
    g_state.old_times[LANDAUDIT_METRIC_LANDED][0] = 20u;
    g_state.old_count[LANDAUDIT_METRIC_LANDED] = 1u;
    g_state.old_times[LANDAUDIT_METRIC_GOOD][0] = 40u;
    g_state.old_count[LANDAUDIT_METRIC_GOOD] = 1u;
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK(test, landaudit_write_report(&g_state, &out));
    core_str_t text = {g_capture.bytes, g_capture.used};
    CHECK(test, landaudit_kit_has_text(text, "time\t2026-02-01\toffered_to_landed\t10\t10\t1\n"));
    CHECK(test, landaudit_kit_has_text(text, "time\t2026-02-01\toffered_to_good\t20\t20\t1\n"));
    CHECK(test, landaudit_kit_has_text(text, "compare\toffered_to_landed\t10\t10\t20\t20\t0.50\tmet\n"));
    CHECK(test, landaudit_kit_has_text(text, "compare\toffered_to_good\t20\t20\t40\t40\t0.50\tmet\n"));
    CHECK(test, landaudit_kit_has_text(text, "day\t2026-01-31\t1\t0\n"));
    CHECK(test, !landaudit_kit_has_text(text, "day\t2026-02-01\t"));
    CHECK(test, landaudit_kit_has_text(text, "clean_days\t1\n"));
}

static void t_branch_list_marks_undo_as_plain(ctest_t *test) {
    landaudit_out out = {&g_capture, landaudit_kit_writer};
    landaudit_reset(&g_state);
    memset(&g_capture, 0, sizeof g_capture);
    uint64_t day_zero = 1769904000u;
    landaudit_kit_commit_spec normal = {1u, 1u, 1u, day_zero + 10u, 1u, 1u, 0u};
    landaudit_kit_commit_spec undoing = {2u, 1u, 1u, day_zero + 20u, 2u, 2u, 1u};
    landaudit_kit_add_commit(&g_state, &normal);
    landaudit_kit_add_commit(&g_state, &undoing);
    CHECK(test, landaudit_group_commits(&g_state));
    CHECK(test, landaudit_write_branch_list(&g_state, &out));
    core_str_t text = {g_capture.bytes, g_capture.used};
    CHECK(test, landaudit_kit_has_text(text, "\t0\tnone\t-\n"));
    CHECK(test, landaudit_kit_has_text(text, "\t1\tplain\t-\n"));
}

static void add_timed_landing(uint32_t landing, uint64_t offered_s, uint64_t landed_s) {
    landaudit_kit_commit_spec commit = {landing, 1u, 1u, landed_s, landing, landing, 0u};
    landaudit_kit_record_spec rec = {landing, offered_s, landed_s, 0u, landing, landing, 0u, LANDAUDIT_UNDO_NONE,
                                     false, 0u};
    landaudit_kit_add_commit(&g_state, &commit);
    landaudit_kit_add_record(&g_state, &rec);
}

static void t_times_stand_by_day_and_only_with_samples(ctest_t *test) {
    landaudit_out out = {&g_capture, landaudit_kit_writer};
    landaudit_reset(&g_state);
    memset(&g_capture, 0, sizeof g_capture);
    uint64_t day_zero = 1769904000u;
    add_timed_landing(1u, day_zero, day_zero + 10u);
    add_timed_landing(2u, day_zero + 86400u, day_zero + 86430u);
    add_timed_landing(3u, 0u, day_zero + 172800u);
    landaudit_kit_record_spec again = {2u, day_zero + 86400u, day_zero + 86430u, 0u, 2u, 2u, 0u, LANDAUDIT_UNDO_NONE,
                                       false, 0u};
    landaudit_kit_add_record(&g_state, &again);
    CHECK(test, landaudit_kit_compare(&g_state));
    CHECK(test, landaudit_write_report(&g_state, &out));
    core_str_t text = {g_capture.bytes, g_capture.used};
    CHECK(test, landaudit_kit_has_text(text, "time\t2026-02-01\toffered_to_landed\t10\t10\t1\n"));
    CHECK(test, landaudit_kit_has_text(text, "time\t2026-02-02\toffered_to_landed\t30\t30\t1\n"));
    CHECK(test, !landaudit_kit_has_text(text, "time\t2026-02-03"));
    CHECK(test, !landaudit_kit_has_text(text, "offered_to_good"));
    CHECK(test, !landaudit_kit_has_text(text, "compare"));
}

CTEST_SUITE("landaudit_report",
            {"report_ends_with_clean_days_and_has_compare", t_report_ends_with_clean_days_and_has_compare},
            {"report_propagates_write_failure", t_report_propagates_write_failure},
            {"report_propagates_failure_of_the_last_lines", t_report_propagates_failure_of_the_last_lines},
            {"time_row_emitted_when_record_day_differs_from_commit_day",
             t_time_row_emitted_when_record_day_differs_from_commit_day},
            {"times_stand_by_day_and_only_with_samples", t_times_stand_by_day_and_only_with_samples},
            {"branch_list_marks_undo_as_plain", t_branch_list_marks_undo_as_plain})
