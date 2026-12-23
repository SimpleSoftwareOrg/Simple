#include "systems/posting/editorial/posting_when/posting_when.h"

void posting_when_put_held(posting_view_buf *buf, uint32_t approved, uint32_t total) {
    posting_view_buf_cstr(buf, "held for the week's batch: ");
    posting_view_buf_u64(buf, approved);
    posting_view_buf_cstr(buf, " of ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_cstr(buf, " approved");
}

void posting_when_put_plan(posting_view_buf *buf, const posting_when_plan *plan) {
    if (plan->kind == POSTING_WHEN_PLAN_HELD) {
        posting_when_put_held(buf, plan->approved, plan->total);
        posting_view_buf_cstr(buf, ", goes out at the latest on ");
        posting_when_put_time(buf, &plan->leaves);
    } else if (plan->kind == POSTING_WHEN_PLAN_TIME) {
        posting_view_buf_cstr(buf, "planned for ");
        posting_when_put_time(buf, &plan->leaves);
    } else {
        posting_view_buf_cstr(buf, "not planned: the week's batch is over and no free time is left before the start; to send"
                                   " it now, call schedule with at \"now\"");
    }
}

void posting_when_put_proposed(posting_view_buf *buf, const posting_when_plan *plan) {
    if (plan->kind == POSTING_WHEN_PLAN_NO_TIME) {
        posting_view_buf_cstr(buf, "no free time is left before the start; after the approval, call schedule with at \"now\"");
        return;
    }
    if (plan->has_whole_week != 0) {
        posting_when_put_time(buf, &plan->whole_week);
        posting_view_buf_cstr(buf, ", when the drafts of the whole week are approved; when only this one is approved, ");
    }
    if (plan->kind == POSTING_WHEN_PLAN_HELD) posting_view_buf_cstr(buf, "with the week's batch, at the latest on ");
    posting_when_put_time(buf, &plan->leaves);
    if (plan->has_whole_week != 0) return;
    posting_view_buf_cstr(buf, plan->kind == POSTING_WHEN_PLAN_RHYTHM ? ", when it is approved and then scheduled"
                                                                      : ", when it is approved");
}

static void put_stamp(posting_view_buf *buf, const posting_when_moment *moment) {
    posting_view_buf_day(buf, moment->year, moment->month, moment->day);
    posting_view_buf_raw(buf, " ", 1u);
    posting_view_buf_digits(buf, moment->hour, 2u);
    posting_view_buf_raw(buf, ":", 1u);
    posting_view_buf_digits(buf, moment->minute, 2u);
}

void posting_when_put_row(posting_view_buf *buf, const posting_when_plan *plan) {
    if (plan->kind == POSTING_WHEN_PLAN_NO_TIME) {
        posting_view_buf_cstr(buf, "no free time is left before the start");
        return;
    }
    if (plan->has_whole_week != 0) {
        put_stamp(buf, &plan->whole_week);
        posting_view_buf_cstr(buf, " with the whole week, ");
    }
    if (plan->kind == POSTING_WHEN_PLAN_HELD) posting_view_buf_cstr(buf, "at the latest ");
    put_stamp(buf, &plan->leaves);
}
