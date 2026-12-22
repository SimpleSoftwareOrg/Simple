#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_when/posting_when.h"

static void put_moment(posting_view_buf *buf, const rules_state *rules, int64_t utc) {
    posting_when_moment moment = {.utc = utc};
    rules_local_time local;
    if (rules->zone_set == 1u && rules_utc_to_local(&rules->zone, utc, &local)) {
        moment = (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day,
                                       .hour = local.hour, .minute = local.minute, .weekday = local.weekday, .is_local = 1u};
    }
    posting_when_put_time(buf, &moment);
}

static void put_outlook(posting_view_buf *buf, const rules_state *rules, const week_batch_outlook *outlook) {
    if (outlook->kind == WEEK_BATCH_OUTLOOK_NO_TIME) {
        posting_view_buf_cstr(buf, "not planned: the week's batch is over and no free time is left before the start; to send"
                                   " it now, call schedule with at \"now\"");
    } else if (outlook->kind == WEEK_BATCH_OUTLOOK_HELD) {
        posting_view_append_held_reason(buf, &outlook->counts);
        posting_view_buf_cstr(buf, ", goes out at the latest on ");
        put_moment(buf, rules, outlook->latest_utc);
    } else {
        posting_view_buf_cstr(buf, "planned for ");
        put_moment(buf, rules, outlook->due_utc);
    }
}

static week_batch_outlook outlook_of(const posting_view_ctx *ctx, const uint8_t *post_id, uint32_t approved) {
    week_batch_query query = {.posts = ctx->facts.posts, .rules = ctx->facts.rules, .batch = ctx->facts.week_batch,
                              .post_id = post_id};
    week_batch_approvals approvals = {.post_ids = ctx->scratch->approved_ids, .room = &ctx->scratch->plan_room,
                                      .now_us = ctx->now_us, .count = approved};
    week_batch_outlook outlook;
    week_batch_outlook_of(&query, &approvals, &outlook);
    return outlook;
}

void posting_view_say_approved(posting_view_buf *buf, const posting_view_ctx *ctx, uint32_t own, uint32_t approved) {
    week_batch_outlook outlook = outlook_of(ctx, ctx->scratch->approved_ids[own], approved);
    if (outlook.kind == WEEK_BATCH_OUTLOOK_NONE) return;
    posting_view_buf_cstr(buf, "; ");
    put_outlook(buf, ctx->facts.rules, &outlook);
}

bool posting_view_say_scheduled(posting_view_buf *buf, const posting_view_ctx *ctx) {
    week_batch_outlook outlook = outlook_of(ctx, ctx->answer->post_id, 0u);
    if (outlook.kind != WEEK_BATCH_OUTLOOK_HELD) return false;
    if (ctx->answer->period_to_utc == 0) {
        posting_view_buf_cstr(buf, "It leaves the week's batch; the other approved posts of that week still wait.\n");
        return false;
    }
    posting_view_buf_cstr(buf, "Nothing changed: this post stays ");
    put_outlook(buf, ctx->facts.rules, &outlook);
    posting_view_buf_cstr(buf, ". To send this post on its own, call schedule with at \"YYYY-MM-DD HH:MM\" or \"now\".\n");
    return true;
}
