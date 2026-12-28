#include "apps/club/app/tests/club_trial_kit.h"
#include "ctest/ctest.h"

static char pairs_export[CLUB_TRIAL_EXPORT_MAX];

static const uint32_t pairs_exp_faults[7] = {
    CLUB_TRIAL_FAULT_TEXT,
    CLUB_TRIAL_FAULT_PIC_MISSING,
    CLUB_TRIAL_FAULT_PIC_ORDER,
    CLUB_TRIAL_FAULT_HOUR_LATE,
    CLUB_TRIAL_FAULT_TOL_OVER,
    CLUB_TRIAL_FAULT_WEEKLY_MISSING,
    CLUB_TRIAL_FAULT_UNKNOWN};

static const uint32_t pairs_log_faults[5] = {
    CLUB_TRIAL_FAULT_NOT_PLANNED,
    CLUB_TRIAL_FAULT_UNAPPROVED,
    CLUB_TRIAL_FAULT_WITHDRAWN,
    CLUB_TRIAL_FAULT_MOVED,
    CLUB_TRIAL_FAULT_WEEKLY_OTHER};

typedef struct pairs_expect {
    uint32_t text_cnt;
    uint32_t time_cnt;
    uint32_t img_cnt;
    uint32_t np_cnt;
    uint32_t miss_cnt;
    uint32_t extra_cnt;
} pairs_expect;

static void pairs_add_export_fault(pairs_expect *want, uint32_t fault) {
    if (fault == CLUB_TRIAL_FAULT_TEXT) {
        want->text_cnt += 1u;
    } else if (fault == CLUB_TRIAL_FAULT_PIC_MISSING || fault == CLUB_TRIAL_FAULT_PIC_ORDER) {
        want->img_cnt += 1u;
    } else if (fault == CLUB_TRIAL_FAULT_HOUR_LATE || fault == CLUB_TRIAL_FAULT_TOL_OVER) {
        want->time_cnt += 1u;
    } else if (fault == CLUB_TRIAL_FAULT_UNKNOWN) {
        want->miss_cnt += 1u;
    } else if (fault == CLUB_TRIAL_FAULT_WEEKLY_MISSING) {
        want->extra_cnt += 1u;
    }
}

static void pairs_add_fault(pairs_expect *want, uint32_t fault) {
    pairs_add_export_fault(want, fault);
    if (fault == CLUB_TRIAL_FAULT_NOT_PLANNED || fault == CLUB_TRIAL_FAULT_UNAPPROVED) {
        want->np_cnt += 1u;
    } else if (fault == CLUB_TRIAL_FAULT_WITHDRAWN || fault == CLUB_TRIAL_FAULT_MOVED) {
        want->miss_cnt += 1u;
    } else if (fault == CLUB_TRIAL_FAULT_WEEKLY_OTHER) {
        want->miss_cnt += 1u;
        want->extra_cnt += 1u;
    }
}

static void pairs_note_held_week(pairs_expect *want, uint32_t first, uint32_t second) {
    const uint32_t other = first == CLUB_TRIAL_FAULT_MOVED ? second : first;
    if (first != CLUB_TRIAL_FAULT_MOVED && second != CLUB_TRIAL_FAULT_MOVED) return;
    if (other == CLUB_TRIAL_FAULT_WEEKLY_MISSING || other == CLUB_TRIAL_FAULT_WEEKLY_OTHER) want->extra_cnt -= 1u;
    else want->miss_cnt += 1u;
}

static void pairs_check_counts(ctest_t *test, const postshadow_app_reply *reply, uint32_t first, uint32_t second) {
    pairs_expect want = {0};
    pairs_add_fault(&want, first);
    pairs_add_fault(&want, second);
    pairs_note_held_week(&want, first, second);
    CHECK_EQ_I64(test, reply->exit_code, 1);
    CHECK_EQ_U64(test, reply->report->total.text_differs, want.text_cnt);
    CHECK_EQ_U64(test, reply->report->total.time_differs, want.time_cnt);
    CHECK_EQ_U64(test, reply->report->total.images_differs, want.img_cnt);
    CHECK_EQ_U64(test, reply->report->total.not_planned, want.np_cnt);
    CHECK_EQ_U64(test, reply->report->total.missing, want.miss_cnt);
    CHECK_EQ_U64(test, reply->report->total.extra, want.extra_cnt);
}

static postshadow_app_reply pairs_run_export(const club_trial_week_def *week) {
    size_t len = club_trial_export_render(pairs_export, sizeof pairs_export);
    return club_trial_compare(week->week_arg, "10=1", pairs_export, len);
}

static void pairs_run_one_exp_pair(ctest_t *test, uint32_t first, uint32_t second) {
    const club_trial_week_def *week = club_trial_jan_week();
    postshadow_app_reply reply;
    club_trial_export_reset(week);
    club_trial_export_mutate(first);
    club_trial_export_mutate(second);
    reply = pairs_run_export(week);
    pairs_check_counts(test, &reply, first, second);
}

static void club_trial_pairs_export_export(ctest_t *test) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan = {.week = week};
    CHECK(test, club_trial_build(&plan));
    for (uint32_t left = 0u; left < 7u; left++) {
        for (uint32_t right = left + 1u; right < 7u; right++) {
            pairs_run_one_exp_pair(test, pairs_exp_faults[left], pairs_exp_faults[right]);
        }
    }
}

static void pairs_check_same_post(ctest_t *test, uint32_t row, uint32_t first, uint32_t second) {
    const club_trial_week_def *week = club_trial_jan_week();
    postshadow_app_reply reply;
    club_trial_export_reset(week);
    club_trial_export_mutate_on(first, row);
    club_trial_export_mutate_on(second, row);
    reply = pairs_run_export(week);
    pairs_check_counts(test, &reply, first, second);
    CHECK_EQ_U64(test, reply.report->non_matching, 1u);
}

static void club_trial_pairs_same_post(ctest_t *test) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan clean = {.week = week};
    club_trial_plan unplanned = {.week = week, .row_fault = {CLUB_TRIAL_FAULT_NOT_PLANNED, 0u,
                                                               CLUB_TRIAL_FAULT_NOT_PLANNED, CLUB_TRIAL_FAULT_NOT_PLANNED, 0u}};
    postshadow_app_reply reply;
    CHECK(test, club_trial_build(&clean));
    pairs_check_same_post(test, 2u, CLUB_TRIAL_FAULT_TEXT, CLUB_TRIAL_FAULT_PIC_MISSING);
    pairs_check_same_post(test, 3u, CLUB_TRIAL_FAULT_TEXT, CLUB_TRIAL_FAULT_PIC_ORDER);
    pairs_check_same_post(test, 0u, CLUB_TRIAL_FAULT_TEXT, CLUB_TRIAL_FAULT_HOUR_LATE);
    pairs_check_same_post(test, 2u, CLUB_TRIAL_FAULT_PIC_MISSING, CLUB_TRIAL_FAULT_HOUR_LATE);
    pairs_check_same_post(test, 3u, CLUB_TRIAL_FAULT_PIC_ORDER, CLUB_TRIAL_FAULT_HOUR_LATE);
    CHECK(test, club_trial_build(&unplanned));
    club_trial_export_reset(week);
    club_trial_export_mutate_on(CLUB_TRIAL_FAULT_TEXT, 0u);
    reply = pairs_run_export(week);
    CHECK_EQ_U64(test, reply.report->total.text_differs, 1u);
    CHECK_EQ_U64(test, reply.report->total.not_planned, 3u);
    CHECK(test, club_trial_has_text(reply.stdout_text, "text_differs,not_planned"));
    club_trial_export_reset(week);
    club_trial_export_mutate_on(CLUB_TRIAL_FAULT_PIC_MISSING, 2u);
    reply = pairs_run_export(week);
    CHECK_EQ_U64(test, reply.report->total.images_differs, 1u);
    CHECK(test, club_trial_has_text(reply.stdout_text, "images_differ,not_planned"));
    club_trial_export_reset(week);
    club_trial_export_mutate_on(CLUB_TRIAL_FAULT_PIC_ORDER, 3u);
    reply = pairs_run_export(week);
    CHECK_EQ_U64(test, reply.report->total.images_differs, 1u);
    CHECK(test, club_trial_has_text(reply.stdout_text, "images_differ,not_planned"));
}

static uint32_t pairs_row_for_log(uint32_t fault) {
    if (fault == CLUB_TRIAL_FAULT_NOT_PLANNED) {
        return 0u;
    }
    if (fault == CLUB_TRIAL_FAULT_UNAPPROVED) {
        return 1u;
    }
    if (fault == CLUB_TRIAL_FAULT_WITHDRAWN) {
        return 2u;
    }
    if (fault == CLUB_TRIAL_FAULT_MOVED) {
        return 4u;
    }
    return 5u;
}

static void pairs_set_plan_fault(club_trial_plan *plan, uint32_t fault) {
    if (fault == CLUB_TRIAL_FAULT_WEEKLY_OTHER) {
        plan->weekly_channel = CLUB_TRIAL_VIBER;
    } else {
        plan->row_fault[pairs_row_for_log(fault)] = fault;
    }
}

static uint32_t pairs_alt_exp_row(uint32_t fault) {
    if (fault == CLUB_TRIAL_FAULT_TEXT) {
        return 1u;
    }
    if (fault == CLUB_TRIAL_FAULT_PIC_MISSING) {
        return 3u;
    }
    if (fault == CLUB_TRIAL_FAULT_HOUR_LATE || fault == CLUB_TRIAL_FAULT_TOL_OVER) {
        return 3u;
    }
    return 0u;
}

static bool pairs_handle_busy_exp(uint32_t exp_fault, uint32_t busy_row) {
    if (busy_row == 0u && exp_fault == CLUB_TRIAL_FAULT_TEXT) {
        club_trial_export_mutate_on(exp_fault, pairs_alt_exp_row(exp_fault));
        return true;
    }
    if (busy_row == 2u && exp_fault == CLUB_TRIAL_FAULT_PIC_MISSING) {
        club_trial_export_mutate_on(exp_fault, pairs_alt_exp_row(exp_fault));
        return true;
    }
    if (busy_row == 1u && exp_fault == CLUB_TRIAL_FAULT_HOUR_LATE) {
        club_trial_export_mutate_on(exp_fault, pairs_alt_exp_row(exp_fault));
        return true;
    }
    if (busy_row == 4u && exp_fault == CLUB_TRIAL_FAULT_TOL_OVER) {
        club_trial_export_set_time(3u, "2027-01-14T10:15:01Z");
        return true;
    }
    return false;
}

static void pairs_apply_exp_avoiding(uint32_t exp_fault, uint32_t busy_row) {
    if (exp_fault == CLUB_TRIAL_FAULT_WEEKLY_MISSING || exp_fault == CLUB_TRIAL_FAULT_UNKNOWN) {
        club_trial_export_mutate(exp_fault);
        return;
    }
    if (!pairs_handle_busy_exp(exp_fault, busy_row)) {
        club_trial_export_mutate(exp_fault);
    }
}

static void pairs_check_log_with_exports(ctest_t *test, uint32_t log_fault) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan = {.week = week};
    uint32_t busy_row = pairs_row_for_log(log_fault);
    pairs_set_plan_fault(&plan, log_fault);
    CHECK(test, club_trial_build(&plan));
    for (uint32_t idx = 0u; idx < 7u; idx++) {
        uint32_t exp_fault = pairs_exp_faults[idx];
        postshadow_app_reply reply;
        if (log_fault == CLUB_TRIAL_FAULT_WEEKLY_OTHER && exp_fault == CLUB_TRIAL_FAULT_WEEKLY_MISSING) {
            continue;
        }
        club_trial_export_reset(week);
        pairs_apply_exp_avoiding(exp_fault, busy_row);
        reply = pairs_run_export(week);
        pairs_check_counts(test, &reply, log_fault, exp_fault);
    }
}

static void club_trial_pairs_log_not_planned(ctest_t *test) {
    pairs_check_log_with_exports(test, CLUB_TRIAL_FAULT_NOT_PLANNED);
}

static void club_trial_pairs_log_unapproved(ctest_t *test) {
    pairs_check_log_with_exports(test, CLUB_TRIAL_FAULT_UNAPPROVED);
}

static void club_trial_pairs_log_withdrawn(ctest_t *test) {
    pairs_check_log_with_exports(test, CLUB_TRIAL_FAULT_WITHDRAWN);
}

static void club_trial_pairs_log_moved(ctest_t *test) {
    pairs_check_log_with_exports(test, CLUB_TRIAL_FAULT_MOVED);
}

static void club_trial_pairs_log_weekly_other(ctest_t *test) {
    pairs_check_log_with_exports(test, CLUB_TRIAL_FAULT_WEEKLY_OTHER);
}

static void pairs_check_log_pair(ctest_t *test, uint32_t first, uint32_t second) {
    const club_trial_week_def *week = club_trial_jan_week();
    club_trial_plan plan = {.week = week};
    postshadow_app_reply reply;
    pairs_set_plan_fault(&plan, first);
    pairs_set_plan_fault(&plan, second);
    CHECK(test, club_trial_build(&plan));
    club_trial_export_reset(week);
    reply = pairs_run_export(week);
    pairs_check_counts(test, &reply, first, second);
}

static void club_trial_pairs_log_log_first(ctest_t *test) {
    pairs_check_log_pair(test, pairs_log_faults[0], pairs_log_faults[1]);
    pairs_check_log_pair(test, pairs_log_faults[0], pairs_log_faults[2]);
    pairs_check_log_pair(test, pairs_log_faults[0], pairs_log_faults[3]);
    pairs_check_log_pair(test, pairs_log_faults[0], pairs_log_faults[4]);
    pairs_check_log_pair(test, pairs_log_faults[1], pairs_log_faults[2]);
}

static void club_trial_pairs_log_log_second(ctest_t *test) {
    pairs_check_log_pair(test, pairs_log_faults[1], pairs_log_faults[3]);
    pairs_check_log_pair(test, pairs_log_faults[1], pairs_log_faults[4]);
    pairs_check_log_pair(test, pairs_log_faults[2], pairs_log_faults[3]);
    pairs_check_log_pair(test, pairs_log_faults[2], pairs_log_faults[4]);
    pairs_check_log_pair(test, pairs_log_faults[3], pairs_log_faults[4]);
}

CTEST_SUITE("club_trial_pairs",
            {"export_export", club_trial_pairs_export_export},
            {"same_post", club_trial_pairs_same_post},
            {"log_not_planned", club_trial_pairs_log_not_planned},
            {"log_unapproved", club_trial_pairs_log_unapproved},
            {"log_withdrawn", club_trial_pairs_log_withdrawn},
            {"log_moved", club_trial_pairs_log_moved},
            {"log_weekly_other", club_trial_pairs_log_weekly_other},
            {"log_log_first", club_trial_pairs_log_log_first},
            {"log_log_second", club_trial_pairs_log_log_second})
