#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_plan.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

static void put_outlook(posting_view_buf *buf, const rules_state *rules, const week_batch_outlook *outlook) {
    posting_when_plan plan = posting_view_plan_of(rules, outlook);
    posting_when_put_plan(buf, &plan);
}

static week_batch_outlook outlook_of(const posting_view_ctx *ctx, const uint8_t *post_id, uint32_t approved) {
    week_batch_query query = {.posts = ctx->facts.posts, .rules = ctx->facts.rules, .batch = ctx->facts.week_batch,
                              .content = ctx->facts.content, .post_id = post_id};
    week_batch_approvals approvals = {.post_ids = ctx->scratch->approved_ids, .room = &ctx->scratch->plan_room,
                                      .now_us = ctx->now_us, .count = approved};
    week_batch_outlook outlook;
    week_batch_outlook_of(&query, &approvals, &outlook);
    return outlook;
}

static bool goes_out_as_a_post(const posting_content_state *content, const uint8_t *post_id) {
    posting_content_approval found;
    if (posting_content_open_match(content, post_id) != NULL) return false;
    return posting_content_approval_of(content, post_id, &found) && found.edits_live == 0 && found.older_live == 0;
}

static bool is_left_to_a_person(const posting_view_facts *facts, const uint8_t *post_id) {
    const posts_entry *entry = posts_find(facts->posts, post_id);
    if (entry == NULL || !rules_week_batch_enabled(facts->rules, entry->channel)) return false;
    return posting_content_is_planned_by_hand(facts->content, post_id) && goes_out_as_a_post(facts->content, post_id);
}

void posting_view_say_approved(posting_view_buf *buf, const posting_view_ctx *ctx, uint32_t own, uint32_t approved) {
    const uint8_t *post_id = ctx->scratch->approved_ids[own];
    week_batch_outlook outlook = outlook_of(ctx, post_id, approved);
    if (is_left_to_a_person(&ctx->facts, post_id)) posting_view_buf_cstr(buf, "; the week's batch does not plan this post: call schedule");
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

posting_when_plan posting_view_proposal_of(const posting_view_ctx *ctx, const posts_entry *entry) {
    const posting_view_facts *facts = &ctx->facts;
    posting_view_plan_facts asked = {.rules = facts->rules, .posts = facts->posts, .pubs = facts->pubs, .content = facts->content,
                                        .schedule = facts->schedule, .week_batch = facts->week_batch,
                                        .room = &ctx->scratch->plan_room, .week_ids = ctx->scratch->approved_ids, .now_us = ctx->now_us};
    return posting_view_plan_for(&asked, entry);
}

void posting_view_say_proposed(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry) {
    posting_when_plan plan = posting_view_proposal_of(ctx, entry);
    if (plan.kind == POSTING_WHEN_PLAN_NONE) return;
    posting_view_buf_cstr(buf, "proposed: ");
    posting_when_put_proposed(buf, &plan);
    posting_view_buf_raw(buf, "\n", 1u);
}

bool posting_view_is_near(const posting_view_ctx *ctx, const posts_entry *entry) {
    posting_when_plan plan = posting_view_proposal_of(ctx, entry);
    int64_t leaves_utc = plan.kind == POSTING_WHEN_PLAN_NONE ? entry->event_start_utc : plan.leaves.utc;
    if (plan.has_whole_week != 0) leaves_utc = plan.whole_week.utc;
    return plan.kind == POSTING_WHEN_PLAN_NO_TIME ||
           leaves_utc - ctx->facts.now_utc <= (int64_t)posting_missed_limit(ctx->facts.alerts->missed_limit_s);
}
