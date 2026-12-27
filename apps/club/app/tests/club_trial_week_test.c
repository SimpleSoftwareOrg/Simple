#include <string.h>

#include "apps/club/app/tests/club_trial_kit.h"
#include "ctest/ctest.h"

static club_trial_snap week_snap;
static char week_export[CLUB_TRIAL_EXPORT_MAX];

static void week_assert_clean_counts(ctest_t *test, const postshadow_channel_counts *counts, uint32_t match_want) {
    CHECK_EQ_U64(test, counts->match, match_want);
    CHECK_EQ_U64(test, counts->text_differs, 0u);
    CHECK_EQ_U64(test, counts->time_differs, 0u);
    CHECK_EQ_U64(test, counts->images_differs, 0u);
    CHECK_EQ_U64(test, counts->not_planned, 0u);
    CHECK_EQ_U64(test, counts->missing, 0u);
    CHECK_EQ_U64(test, counts->extra, 0u);
}

static postshadow_app_reply week_run_export(ctest_t *test, const club_trial_week_def *week, const char *week_arg, const char *map_arg) {
    size_t len = club_trial_export_render(week_export, sizeof week_export);
    postshadow_app_reply reply = club_trial_compare(week_arg, map_arg, week_export, len);
    CHECK(test, club_trial_snap_same(&week_snap));
    (void)week;
    return reply;
}

static void club_trial_week_good_week(ctest_t *test) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan = {.week = week};
    postshadow_app_reply reply;
    CHECK(test, club_trial_build(&plan));
    CHECK(test, club_trial_snap_take(&week_snap));
    club_trial_export_reset(week);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, 0);
    week_assert_clean_counts(test, &reply.report->total, 6u);
    week_assert_clean_counts(test, &reply.report->per_channel[CLUB_TRIAL_TG_PRACTICE - 1u], 4u);
    week_assert_clean_counts(test, &reply.report->per_channel[CLUB_TRIAL_IG - 1u], 2u);
    CHECK(test, club_trial_has_text(reply.stdout_text, "channel_10->telegram"));
    CHECK(test, club_trial_has_text(reply.stdout_text, "instagram"));
    CHECK(test, club_trial_has_text(reply.stdout_text, "compared: 6 pairs"));
}

static void week_check_export_one(ctest_t *test, uint32_t fault, int want_exit, const char *needle) {
    const club_trial_week_def *week = club_trial_jan_week();
    postshadow_app_reply reply;
    club_trial_export_reset(week);
    club_trial_export_mutate(fault);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, want_exit);
    if (want_exit == 2) {
        CHECK(test, club_trial_has_text(reply.stderr_text, needle));
    } else {
        CHECK(test, club_trial_has_text(reply.stdout_text, needle));
    }
}

static void club_trial_week_export_field_faults(ctest_t *test) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan = {.week = week};
    postshadow_app_reply reply;
    CHECK(test, club_trial_build(&plan));
    CHECK(test, club_trial_snap_take(&week_snap));
    week_check_export_one(test, CLUB_TRIAL_FAULT_TEXT, 1, "text_offset=12");
    CHECK_EQ_U64(test, club_trial_compare(week->week_arg, "10=1", week_export, strlen(week_export)).report->total.text_differs, 1u);
    week_check_export_one(test, CLUB_TRIAL_FAULT_PIC_MISSING, 1, "images_differ");
    week_check_export_one(test, CLUB_TRIAL_FAULT_PIC_ORDER, 1, "images_differ");
    week_check_export_one(test, CLUB_TRIAL_FAULT_HOUR_LATE, 1, "sent_later_min=60");
    week_check_export_one(test, CLUB_TRIAL_FAULT_TOL_EXACT, 0, "15 min is the largest");
    week_check_export_one(test, CLUB_TRIAL_FAULT_TOL_OVER, 1, "sent_later_min=16");
    club_trial_export_reset(week);
    club_trial_export_mutate(CLUB_TRIAL_FAULT_PIC_ORDER);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_U64(test, reply.report->total.match, 5u);
    CHECK_EQ_U64(test, reply.report->total.images_differs, 1u);
}

static void club_trial_week_export_shape_faults(ctest_t *test) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan = {.week = week};
    postshadow_app_reply reply;
    CHECK(test, club_trial_build(&plan));
    CHECK(test, club_trial_snap_take(&week_snap));
    week_check_export_one(test, CLUB_TRIAL_FAULT_WEEKLY_MISSING, 1, "extra");
    week_check_export_one(test, CLUB_TRIAL_FAULT_UNKNOWN, 1, "missing");
    week_check_export_one(test, CLUB_TRIAL_FAULT_DUP, 2, "duplicate record");
    week_check_export_one(test, CLUB_TRIAL_FAULT_WEEK_BEFORE, 1, "6 published records lie outside");
    week_check_export_one(test, CLUB_TRIAL_FAULT_EMPTY, 1, "extra");
    club_trial_export_reset(week);
    club_trial_export_mutate(CLUB_TRIAL_FAULT_EMPTY);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_U64(test, reply.report->total.extra, 6u);
    CHECK_EQ_U64(test, reply.report->total.match, 0u);
    reply = week_run_export(test, week, NULL, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, 3);
    CHECK(test, club_trial_has_text(reply.stdout_text, "nothing was compared"));
}

static void club_trial_week_not_planned_and_unapproved(ctest_t *test) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan_np = {.week = week, .log_mask = 1u << CLUB_TRIAL_FAULT_NOT_PLANNED};
    club_trial_plan plan_un = {.week = week, .log_mask = 1u << CLUB_TRIAL_FAULT_UNAPPROVED};
    postshadow_app_reply reply;
    CHECK(test, club_trial_build(&plan_np) && club_trial_snap_take(&week_snap));
    club_trial_export_reset(week);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, 1);
    CHECK_EQ_U64(test, reply.report->total.match, 5u);
    CHECK_EQ_U64(test, reply.report->total.not_planned, 1u);
    CHECK(test, club_trial_has_text(reply.stdout_text, "not_planned"));
    CHECK(test, club_trial_build(&plan_un) && club_trial_snap_take(&week_snap));
    CHECK(test, club_trial_schedule_refused_without_approval(&week->events[0], week->rows[0].due_utc));
    CHECK(test, club_trial_snap_take(&week_snap));
    club_trial_export_reset(week);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, 1);
    CHECK_EQ_U64(test, reply.report->total.match, 5u);
    CHECK_EQ_U64(test, reply.report->total.not_planned, 1u);
}

static void club_trial_week_withdrawn_and_moved(ctest_t *test) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan_wd = {.week = week, .log_mask = 1u << CLUB_TRIAL_FAULT_WITHDRAWN};
    club_trial_plan plan_mv = {.week = week, .log_mask = 1u << CLUB_TRIAL_FAULT_MOVED};
    postshadow_app_reply reply;
    CHECK(test, club_trial_build(&plan_wd) && club_trial_snap_take(&week_snap));
    club_trial_export_reset(week);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, 4);
    CHECK_EQ_U64(test, reply.report->total.match, 5u);
    CHECK_EQ_U64(test, reply.report->total.missing, 1u);
    CHECK_EQ_U64(test, reply.report->sent_but_closed, 1u);
    CHECK(test, club_trial_has_text(reply.stdout_text, "missing,closed_here"));
    CHECK(test, club_trial_build(&plan_mv) && club_trial_snap_take(&week_snap));
    club_trial_export_reset(week);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, 1);
    CHECK_EQ_U64(test, reply.report->total.match, 5u);
    CHECK_EQ_U64(test, reply.report->total.missing, 1u);
    CHECK_EQ_U64(test, reply.report->sent_but_closed, 0u);
    CHECK(test, club_trial_has_text(reply.stdout_text, "missing,closed_here"));
}

static void club_trial_week_weekly_other_channel(ctest_t *test) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan = {.week = week, .log_mask = 1u << CLUB_TRIAL_FAULT_WEEKLY_OTHER};
    postshadow_app_reply reply;
    CHECK(test, club_trial_build(&plan) && club_trial_snap_take(&week_snap));
    club_trial_export_reset(week);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, 1);
    CHECK_EQ_U64(test, reply.report->total.match, 5u);
    CHECK_EQ_U64(test, reply.report->total.missing, 1u);
    CHECK_EQ_U64(test, reply.report->total.extra, 1u);
    CHECK_EQ_U64(test, reply.report->per_channel[CLUB_TRIAL_TG_PRACTICE - 1u].missing, 1u);
    CHECK_EQ_U64(test, reply.report->per_channel[CLUB_TRIAL_VIBER - 1u].extra, 1u);
}

static void club_trial_week_as_replaced_channel(ctest_t *test) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan = {.week = week, .extra_real_channel = true};
    postshadow_app_reply reply;
    CHECK(test, club_trial_build(&plan) && club_trial_snap_take(&week_snap));
    club_trial_export_reset(week);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, 4);
    CHECK_EQ_U64(test, reply.report->total.match, 6u);
    CHECK_EQ_U64(test, reply.report->replaced_planned, 1u);
    CHECK(test, club_trial_has_text(reply.stdout_text, "--as replaces"));
    reply = week_run_export(test, week, week->week_arg, NULL);
    CHECK_EQ_I64(test, reply.exit_code, 1);
    CHECK_EQ_U64(test, reply.report->total.missing, 3u);
    CHECK_EQ_U64(test, reply.report->total.extra, 4u);
}

static void week_check_dst(ctest_t *test, const club_trial_week_def *week, const char *in_iso, const char *out_iso) {
    club_trial_plan plan = {.week = week};
    postshadow_app_reply reply;
    CHECK(test, club_trial_build(&plan) && club_trial_snap_take(&week_snap));
    club_trial_export_reset(week);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_I64(test, reply.exit_code, 0);
    week_assert_clean_counts(test, &reply.report->total, 6u);
    club_trial_export_reset(week);
    club_trial_export_set_time(CLUB_TRIAL_WEEKLY_ROW, in_iso);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_U64(test, reply.report->outside_week, 0u);
    club_trial_export_reset(week);
    club_trial_export_set_time(CLUB_TRIAL_WEEKLY_ROW, out_iso);
    reply = week_run_export(test, week, week->week_arg, "10=1");
    CHECK_EQ_U64(test, reply.report->outside_week, 1u);
    CHECK_EQ_U64(test, reply.report->total.extra, 1u);
}

static void club_trial_week_dst_spring(ctest_t *test) {
    week_check_dst(test, club_trial_mar_week(), "2027-03-28T20:59:59Z", "2027-03-28T21:00:00Z");
}

static void club_trial_week_dst_autumn(ctest_t *test) {
    week_check_dst(test, club_trial_oct_week(), "2027-10-31T21:59:59Z", "2027-10-31T22:00:00Z");
}

CTEST_SUITE("club_trial_week",
            {"good_week", club_trial_week_good_week},
            {"export_field_faults", club_trial_week_export_field_faults},
            {"export_shape_faults", club_trial_week_export_shape_faults},
            {"not_planned_and_unapproved", club_trial_week_not_planned_and_unapproved},
            {"withdrawn_and_moved", club_trial_week_withdrawn_and_moved},
            {"weekly_other_channel", club_trial_week_weekly_other_channel},
            {"as_replaced_channel", club_trial_week_as_replaced_channel},
            {"dst_spring", club_trial_week_dst_spring},
            {"dst_autumn", club_trial_week_dst_autumn})
