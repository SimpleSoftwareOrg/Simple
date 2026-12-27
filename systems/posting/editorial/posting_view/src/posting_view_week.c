#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"
#include "systems/posting/editorial/week_batch/week_batch_leaves.h"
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

void posting_view_say_approved(posting_view_buf *buf, const posting_view_ctx *ctx, uint32_t own, uint32_t approved) {
    week_batch_outlook outlook = outlook_of(ctx, ctx->scratch->approved_ids[own], approved);
    if (outlook.kind == WEEK_BATCH_OUTLOOK_NONE) return;
    posting_view_buf_cstr(buf, "; ");
    put_outlook(buf, ctx->facts.rules, &outlook);
}

void posting_view_say_waiting(posting_view_buf *buf, const posting_view_ctx *ctx) {
    const uint32_t approved = answer_words_approved(ctx->tail, ctx->scratch->approved_ids[0]);
    for (uint32_t own = 0; own < approved; own++) {
        if (outlook_of(ctx, ctx->scratch->approved_ids[own], approved).kind != WEEK_BATCH_OUTLOOK_HELD) continue;
        posting_view_buf_cstr(buf, "Approved posts of a week wait until every draft of that week is approved or rejected, the refused ones too: "
                                   "do that before the latest time of the week.\n");
        return;
    }
}

bool posting_view_say_scheduled(posting_view_buf *buf, const posting_view_ctx *ctx) {
    week_batch_outlook outlook = outlook_of(ctx, ctx->answer->post_id, 0u);
    posting_when_plan plan;
    if (outlook.kind != WEEK_BATCH_OUTLOOK_HELD) return false;
    plan = posting_view_plan_of(ctx->facts.rules, &outlook);
    return posting_answer_lines_say_scheduled(buf, &plan, ctx->answer->period_to_utc == 0);
}

static posting_view_plan_facts plan_facts(const posting_view_ctx *ctx) {
    const posting_view_facts *facts = &ctx->facts;
    return (posting_view_plan_facts){.rules = facts->rules, .posts = facts->posts, .pubs = facts->pubs, .content = facts->content,
                                     .schedule = facts->schedule, .week_batch = facts->week_batch,
                                     .room = &ctx->scratch->plan_room, .now_us = ctx->now_us};
}

posting_when_plan posting_view_proposal_of(const posting_view_ctx *ctx, const posts_entry *entry) {
    const posting_view_plan_facts asked = plan_facts(ctx);
    return posting_view_plan_for(&asked, entry);
}

void posting_view_put_due(const posting_view_ctx *ctx, const posts_entry *entry, const publications_record *rec, posting_page_wait_row *row) {
    const posting_view_plan_facts asked = plan_facts(ctx);
    int64_t due_utc = rec != NULL ? rec->due_utc : 0;
    if (due_utc <= 0 && entry != NULL) due_utc = entry->state == EDITORIAL_POST_SCHEDULED_STATE ? entry->due_utc : posting_view_latest_for(&asked, entry);
    if (due_utc > 0) row->due_moment = schedule_choice_moment(ctx->facts.rules, due_utc);
}

static posting_ask_facts ask_facts(const posting_view_facts *facts) {
    return (posting_ask_facts){.posts = facts->posts, .pubs = facts->pubs, .drafting = facts->drafting, .rules = facts->rules,
                               .content = facts->content, .schedule = facts->schedule, .week_batch = facts->week_batch,
                               .follow = facts->follow, .marks = facts->marks, .alerts = facts->alerts};
}

const posting_ask_outlook *posting_view_after_approve(const posting_view_ctx *ctx, const posts_entry *entry) {
    const posting_ask_facts asked = ask_facts(&ctx->facts);
    return posting_ask_after_approve(&asked, &ctx->scratch->judge_room, entry, ctx->now_us);
}

void posting_view_note_refused(const posting_view_ctx *ctx, const posts_entry *entry) {
    const posting_ask_facts asked = ask_facts(&ctx->facts);
    if (ctx->facts.order == NULL || entry == NULL || entry->state != EDITORIAL_POST_DRAFT) return;
    ctx->facts.order->post_refused[entry - ctx->facts.posts->entries] =
        posting_ask_refuses(&asked, &ctx->scratch->judge_room, entry, ctx->now_us) ? 1u : 0u;
}

void posting_view_say_proposed(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, const posting_ask_outlook *after) {
    const posting_when_plan leaves = posting_view_plan_of(ctx->facts.rules, &after->leaves);
    const posting_when_plan plan = posting_view_proposal_of(ctx, entry);
    if (plan.kind != POSTING_WHEN_PLAN_NONE) {
        posting_view_buf_part(buf, POSTING_PART_PROPOSED, "proposed: ");
        posting_when_put_proposed(buf, &plan);
        posting_lines_put_row_end(buf);
    }
    approval_words_put_after(buf, &after->post.will, &leaves);
}

bool posting_view_is_near(const posting_view_ctx *ctx, const posts_entry *entry) {
    posting_when_plan plan = posting_view_proposal_of(ctx, entry);
    int64_t leaves_utc = plan.kind == POSTING_WHEN_PLAN_NONE ? entry->event_start_utc : plan.leaves.utc;
    if (plan.has_whole_week != 0) leaves_utc = plan.whole_week.utc;
    return plan.kind == POSTING_WHEN_PLAN_NO_TIME ||
           leaves_utc - ctx->facts.now_utc <= (int64_t)posting_missed_limit(ctx->facts.alerts->missed_limit_s);
}
