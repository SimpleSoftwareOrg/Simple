#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"

int64_t posting_watch_draft_utc(const posting_watch_ctx *ctx, const posts_entry *entry) {
    posting_when_plan plan;
    if (entry == NULL) return 0;
    plan = posting_facts_proposal_of(&ctx->facts, ctx->work.plan_room, ctx->now_us, entry);
    if (plan.kind == POSTING_WHEN_PLAN_NONE || plan.kind == POSTING_WHEN_PLAN_NO_TIME) return 0;
    return plan.has_whole_week != 0 ? plan.whole_week.utc : plan.leaves.utc;
}

int64_t posting_watch_planned_utc(const posting_view_facts *facts, const posts_entry *entry) {
    int64_t due_utc = 0;
    if (facts->schedule == NULL || entry == NULL) return 0;
    return schedule_due_utc(facts->schedule, entry->post_id, &due_utc) ? due_utc : 0;
}

static bool posting_watch_waits_in_line(const posting_watch_ctx *ctx, const posting_alert_record *record) {
    const posts_entry *entry = record->kind == POSTING_ALERT_DRAFT_WAIT ? posts_find(ctx->facts.posts, record->post_id) : NULL;
    return entry != NULL && !posting_facts_is_near(&ctx->facts, ctx->work.plan_room, ctx->now_us, entry);
}

static void posting_watch_rank_alerts(const posting_watch_ctx *ctx) {
    const posting_view_facts *facts = &ctx->facts;
    const post_known_books books = posting_facts_books(facts);
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        const posts_entry *entry = posting_alerts_has_post(record) ? posts_find(facts->posts, record->post_id) : NULL;
        bool shown = posting_rows_alert_shown(facts, record);
        facts->order->alert_rank[slot] = shown ? post_known_rank(&books, entry, facts->now_utc) : POSTING_ORDER_HIDDEN;
        facts->order->draft_member[slot] = shown && posting_watch_waits_in_line(ctx, record) ? record->channel : 0u;
    }
}

static void posting_watch_join_drafts(posting_view_order *order, uint8_t channel) {
    posting_answer_lines_draft_join join = {.ranks = order->alert_rank, .out_ranks = order->alert_rank,
                                            .members = order->draft_member, .cap = POSTING_ALERTS_CAP, .channel = channel};
    posting_answer_lines_join_drafts(&join);
}

static void posting_watch_note_draft(const posting_watch_ctx *ctx, const posting_alert_record *record) {
    posting_watch_counts *counts = ctx->work.counts;
    int64_t *first_utc = ctx->work.draft_first_utc;
    int64_t due_utc;
    int64_t prev;
    if (counts->draft_count[record->channel] < UINT16_MAX) counts->draft_count[record->channel] += 1u;
    if (first_utc == NULL) return;
    due_utc = posting_watch_draft_utc(ctx, posts_find(ctx->facts.posts, record->post_id));
    prev = first_utc[record->channel];
    if (due_utc > 0 && (prev == 0 || due_utc < prev)) first_utc[record->channel] = due_utc;
}

static void posting_watch_fill_pub_counts(const posting_watch_ctx *ctx) {
    const posting_view_facts *facts = &ctx->facts;
    posting_watch_counts *counts = ctx->work.counts;
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        if (rec->channel == 0u || rec->channel > EDITORIAL_CHANNELS_MAX) continue;
        if (posting_watch_is_held_item(facts, rec) && counts->held_count[rec->channel] < UINT16_MAX) {
            counts->held_count[rec->channel] += 1u;
        }
    }
}

static void posting_watch_fill_counts(const posting_watch_ctx *ctx) {
    const posting_view_facts *facts = &ctx->facts;
    posting_watch_counts *counts = ctx->work.counts;
    memset(counts, 0, sizeof *counts);
    if (ctx->work.draft_first_utc != NULL) {
        memset(ctx->work.draft_first_utc, 0, sizeof(int64_t) * (EDITORIAL_CHANNELS_MAX + 1u));
    }
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        if (record->channel == 0u || record->channel > EDITORIAL_CHANNELS_MAX) continue;
        if (posting_alerts_in_line(record, record->channel, facts->now_utc) &&
            counts->not_sent_count[record->channel] < UINT16_MAX) {
            counts->not_sent_count[record->channel] += 1u;
        }
        if (facts->order->draft_member[slot] == record->channel) posting_watch_note_draft(ctx, record);
    }
    posting_watch_fill_pub_counts(ctx);
}

void posting_watch_prepare(const posting_watch_ctx *ctx) {
    (void)posting_watch_more_alerts(ctx);
    posting_watch_rank_alerts(ctx);
    for (uint8_t channel = 1u; channel <= EDITORIAL_CHANNELS_MAX; channel++) {
        posting_watch_join_drafts(ctx->facts.order, channel);
    }
    posting_watch_fill_counts(ctx);
}

void posting_watch_walk_open(posting_watch_walk *walk, const posting_watch_ctx *ctx) {
    memset(walk, 0, sizeof *walk);
    walk->ctx = ctx;
}

static void posting_watch_fill_alert_base(const posting_watch_ctx *ctx, uint32_t slot, posting_watch_walk_row *dst) {
    const posting_alert_record *record = &ctx->facts.alerts->records[slot];
    memset(dst, 0, sizeof *dst);
    dst->rank = ctx->facts.order->alert_rank[slot];
    dst->stamp = -record->last_us;
    dst->slot = slot;
    dst->alert_kind = record->kind;
    dst->channel = record->channel;
    dst->count = 1u;
    memcpy(dst->item_id, record->subject, EDITORIAL_ID_BYTES);
}

static void posting_watch_fill_alert_single(const posting_watch_ctx *ctx, const posting_alert_record *record,
                                            posting_watch_walk_row *dst) {
    bool has_post = posting_alerts_has_post(record);
    dst->row_kind = POSTING_WATCH_ROW_ALERT;
    dst->severity = record->severity;
    dst->has_post = has_post ? 1u : 0u;
    dst->post_id = has_post ? record->post_id : NULL;
    dst->entry = has_post ? posts_find(ctx->facts.posts, record->post_id) : NULL;
    dst->step = posting_alerts_step_of(record->kind, record->reason, has_post);
    dst->force_missed = record->kind == POSTING_ALERT_POST_MISSED ? 1u : 0u;
    if (record->kind == POSTING_ALERT_DRAFT_WAIT && dst->entry != NULL) dst->due_utc = posting_watch_draft_utc(ctx, dst->entry);
    else dst->due_utc = record->due_utc > 0 ? record->due_utc : 0;
}

static void posting_watch_fill_alert_group(const posting_watch_ctx *ctx, const posting_alert_record *record,
                                           posting_watch_walk_row *dst) {
    const posting_watch_counts *counts = ctx->work.counts;
    uint8_t channel = record->channel;
    bool valid = channel > 0u && channel <= EDITORIAL_CHANNELS_MAX;
    if (posting_alerts_not_sent(record)) {
        dst->row_kind = POSTING_WATCH_ROW_NOT_SENT;
        dst->severity = POSTING_ALERT_SEVERITY_INFO;
        dst->step = POSTING_ALERT_STEP_NONE;
        dst->count = valid ? counts->not_sent_count[channel] : 0u;
        return;
    }
    dst->row_kind = POSTING_WATCH_ROW_DRAFTS_WAIT;
    dst->severity = POSTING_ALERT_SEVERITY_PERSON;
    dst->step = POSTING_ALERT_STEP_APPROVE;
    dst->count = valid ? counts->draft_count[channel] : 0u;
    dst->due_utc = valid && ctx->work.draft_first_utc != NULL ? ctx->work.draft_first_utc[channel] : 0;
}

static void posting_watch_fill_alert_row(const posting_watch_ctx *ctx, uint32_t slot, posting_watch_walk_row *dst) {
    const posting_alert_record *record = &ctx->facts.alerts->records[slot];
    posting_watch_fill_alert_base(ctx, slot, dst);
    if (posting_alerts_not_sent(record) || ctx->facts.order->draft_member[slot] != 0u) {
        posting_watch_fill_alert_group(ctx, record, dst);
        return;
    }
    posting_watch_fill_alert_single(ctx, record, dst);
}

static void posting_watch_fill_post_row(const posting_watch_ctx *ctx, uint32_t slot, posting_watch_walk_row *dst) {
    const posting_view_facts *facts = &ctx->facts;
    const posts_entry *entry = &facts->posts->entries[slot];
    bool nowhere = posting_watch_alerts_nowhere(facts, entry);
    memset(dst, 0, sizeof *dst);
    dst->entry = entry;
    dst->post_id = entry->post_id;
    dst->due_utc = posting_watch_planned_utc(facts, entry);
    dst->rank = facts->order->post_rank[slot];
    dst->stamp = -entry->updated_us;
    dst->slot = POSTING_WATCH_SLOT_POST + slot;
    dst->count = 1u;
    dst->row_kind = nowhere ? POSTING_WATCH_ROW_NOWHERE : POSTING_WATCH_ROW_HELD_BACK;
    dst->alert_kind = POSTING_ALERT_POST_MISSED;
    dst->severity = POSTING_ALERT_SEVERITY_PERSON;
    dst->channel = entry->channel;
    dst->has_post = 1u;
    dst->step = nowhere ? POSTING_ALERT_STEP_ROUTE_IDS_SET : POSTING_ALERT_STEP_EDIT;
    memcpy(dst->item_id, entry->post_id, EDITORIAL_ID_BYTES);
}

static void posting_watch_fill_pub_details(const posting_view_facts *facts, const publications_record *rec,
                                           posting_watch_walk_row *dst) {
    dst->row_kind = POSTING_WATCH_ROW_LEAVING;
    dst->count = 1u;
    dst->has_post = 1u;
    dst->post_id = rec->post_id;
    dst->entry = posts_find(facts->posts, rec->post_id);
    dst->severity = posting_watch_leaving_asks_nothing(facts, rec) ? POSTING_ALERT_SEVERITY_INFO : POSTING_ALERT_SEVERITY_PERSON;
    dst->step = dst->severity == POSTING_ALERT_SEVERITY_INFO ? POSTING_ALERT_STEP_NONE : POSTING_ALERT_STEP_RESOLVE;
}

static void posting_watch_fill_pub_row(const posting_watch_ctx *ctx, uint32_t slot, posting_watch_walk_row *dst) {
    const posting_view_facts *facts = &ctx->facts;
    const publications_record *rec = &facts->pubs->records[slot];
    bool valid = rec->channel > 0u && rec->channel <= EDITORIAL_CHANNELS_MAX;
    memset(dst, 0, sizeof *dst);
    dst->rank = facts->order->pub_rank[slot];
    dst->stamp = -rec->changed_us;
    dst->slot = POSTING_WATCH_SLOT_PUB + slot;
    dst->alert_kind = POSTING_ALERT_PUB_ATTENTION;
    dst->channel = rec->channel;
    memcpy(dst->item_id, rec->pub_id, EDITORIAL_ID_BYTES);
    if (!posting_watch_is_leaving(facts, rec)) {
        dst->row_kind = POSTING_WATCH_ROW_POSTS_HELD;
        dst->severity = POSTING_ALERT_SEVERITY_INFO;
        dst->step = POSTING_ALERT_STEP_NONE;
        dst->count = valid ? ctx->work.counts->held_count[rec->channel] : 0u;
        return;
    }
    posting_watch_fill_pub_details(facts, rec, dst);
}

static void posting_watch_fill_planned_row(const posting_watch_ctx *ctx, uint32_t group, posting_watch_walk_row *dst) {
    const posting_watch_planned *planned = ctx->work.planned;
    const posts_entry *entry = &ctx->facts.posts->entries[planned->leader[group]];
    bool unknown = posting_watch_planned_is_unknown(group);
    memset(dst, 0, sizeof *dst);
    dst->due_utc = entry->due_utc > 0 ? entry->due_utc : 0;
    dst->rank = planned->rank[group];
    dst->stamp = dst->due_utc < INT64_MAX / CORE_MICROS_PER_SECOND ? -dst->due_utc * CORE_MICROS_PER_SECOND : INT64_MIN + 1;
    dst->slot = POSTING_WATCH_SLOT_PLANNED + group;
    dst->count = planned->count[group];
    dst->row_kind = unknown ? POSTING_WATCH_ROW_PLANNED_UNKNOWN : POSTING_WATCH_ROW_PLANNED;
    dst->alert_kind = POSTING_ALERT_POST_MISSED;
    dst->severity = POSTING_ALERT_SEVERITY_PERSON;
    dst->channel = entry->channel;
    dst->step = posting_watch_planned_step(group);
    memcpy(dst->item_id, entry->post_id, EDITORIAL_ID_BYTES);
}

static bool posting_watch_step_alerts(posting_watch_walk *walk, posting_watch_walk_row *dst) {
    while (walk->index < POSTING_ALERTS_CAP) {
        uint32_t slot = walk->index++;
        walk->alert_steps += 1u;
        if (walk->ctx->facts.order->alert_rank[slot] == POSTING_ORDER_HIDDEN) continue;
        posting_watch_fill_alert_row(walk->ctx, slot, dst);
        return true;
    }
    walk->phase = POSTING_WATCH_PHASE_POSTS;
    walk->index = 0u;
    return false;
}

static bool posting_watch_step_posts(posting_watch_walk *walk, posting_watch_walk_row *dst) {
    while (walk->index < POSTS_CAP) {
        uint32_t slot = walk->index++;
        walk->post_steps += 1u;
        if (walk->ctx->facts.order->post_rank[slot] == POSTING_ORDER_HIDDEN) continue;
        posting_watch_fill_post_row(walk->ctx, slot, dst);
        return true;
    }
    walk->phase = POSTING_WATCH_PHASE_PUBS;
    walk->index = 0u;
    return false;
}

static bool posting_watch_step_pubs(posting_watch_walk *walk, posting_watch_walk_row *dst) {
    while (walk->index < PUBLICATIONS_CAP) {
        uint32_t slot = walk->index++;
        walk->pub_steps += 1u;
        if (walk->ctx->facts.order->pub_rank[slot] == POSTING_ORDER_HIDDEN) continue;
        posting_watch_fill_pub_row(walk->ctx, slot, dst);
        return true;
    }
    walk->phase = POSTING_WATCH_PHASE_PLANNED;
    walk->index = 0u;
    return false;
}

static bool posting_watch_step_planned(posting_watch_walk *walk, posting_watch_walk_row *dst) {
    while (walk->index < POSTING_WATCH_PLANNED_GROUPS) {
        uint32_t group = walk->index++;
        walk->planned_steps += 1u;
        if (walk->ctx->work.planned->rank[group] == POSTING_ORDER_HIDDEN) continue;
        posting_watch_fill_planned_row(walk->ctx, group, dst);
        return true;
    }
    walk->phase = POSTING_WATCH_PHASE_DONE;
    return false;
}

bool posting_watch_walk_next(posting_watch_walk *walk, posting_watch_walk_row *dst) {
    if (walk->phase == POSTING_WATCH_PHASE_ALERTS && posting_watch_step_alerts(walk, dst)) return true;
    if (walk->phase == POSTING_WATCH_PHASE_POSTS && posting_watch_step_posts(walk, dst)) return true;
    if (walk->phase == POSTING_WATCH_PHASE_PUBS && posting_watch_step_pubs(walk, dst)) return true;
    if (walk->phase == POSTING_WATCH_PHASE_PLANNED && posting_watch_step_planned(walk, dst)) return true;
    return false;
}
