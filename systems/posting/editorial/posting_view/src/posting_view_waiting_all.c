#include <string.h>

#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

typedef struct posting_view_groups {
    posting_group drafts;
    posting_group held;
    posting_group waits;
    posting_group unknown;
    posting_group manual;
    posting_group desk;
    posting_group channels;
    posting_group missed;
    posting_group lost;
} posting_view_groups;

static void scan_drafts(const posts_state *posts, posting_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &posts->entries[slot];
        if (entry->state != EDITORIAL_POST_DRAFT) continue;
        posting_groups_note(group, entry->created_us, entry->post_id);
    }
}

static void scan_pubs(const publications_book *pubs, uint8_t wanted_state, posting_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *record = &pubs->records[slot];
        if (record->state != wanted_state) continue;
        posting_groups_note(group, record->changed_us, record->pub_id);
        group->channel = record->channel;
        group->reason = record->reason;
    }
}

static void scan_alerts(const posting_alerts_state *alerts, uint8_t kind, posting_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0 || posting_alerts_stop_kind(record->kind) != kind) continue;
        posting_groups_note(group, record->first_us, record->subject);
        group->channel = record->channel;
        group->reason = record->reason;
        group->site_id = record->site_id;
    }
}

static void scan_held_posts(const posting_view_facts *facts, posting_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        week_batch_counts counts;
        if (!posting_view_facts_post_held(facts, entry, &counts)) continue;
        posting_groups_note(group, entry->updated_us, entry->post_id);
    }
}

static void fill_groups(const posting_view_ctx *ctx, posting_view_groups *groups) {
    scan_drafts(ctx->facts.posts, &groups->drafts);
    scan_held_posts(&ctx->facts, &groups->held);
    scan_pubs(ctx->facts.pubs, EDITORIAL_PUB_WAITS_PERSON_STATE, &groups->waits);
    scan_pubs(ctx->facts.pubs, EDITORIAL_PUB_UNKNOWN_STATE, &groups->unknown);
    scan_alerts(ctx->facts.alerts, POSTING_ALERT_MANUAL_PACK, &groups->manual);
    scan_alerts(ctx->facts.alerts, POSTING_ALERT_DESK_STOPPED, &groups->desk);
    scan_alerts(ctx->facts.alerts, POSTING_ALERT_CHANNEL_HALTED, &groups->channels);
    scan_alerts(ctx->facts.alerts, POSTING_ALERT_POST_MISSED, &groups->missed);
    scan_alerts(ctx->facts.alerts, POSTING_ALERT_APPROVAL_LOST, &groups->lost);
}

static void append_waits_line(posting_view_buf *buf, const posting_view_ctx *ctx,
                              const posting_group *group) {
    posting_alert_action action = posting_alerts_action(POSTING_ALERT_PUB_WAIT, group->reason, false);
    posting_group_line desc = {.label = "publications_wait", .action = action.name, .arg = action.arg};
    posting_groups_put_line(buf, ctx->now_us, group, &desc);
}

static const posting_group_line WAIT_GROUP_DESCS[9] = {
    {"drafts", "approve", POSTING_ALERT_ARG_POST, {0}},
    {"held_batches", "approve", POSTING_ALERT_ARG_POST, {0}},
    {"publications_wait", "record_link", POSTING_ALERT_ARG_PUB, {0}},
    {"unknown", "check_or_resolve", POSTING_ALERT_ARG_PUB, {0}},
    {"manual_packs", "manual_posted", POSTING_ALERT_ARG_PUB, {0}},
    {"desk_runs", "clear", POSTING_ALERT_ARG_SITE, {0}},
    {"channels_halted", "switch_set", POSTING_ALERT_ARG_CHANNEL, {0}},
    {"posts_missed", "schedule", POSTING_ALERT_ARG_POST, {0}},
    {"plans_lost", "show", POSTING_ALERT_ARG_POST, {0}}
};

static void append_wait_groups(posting_view_buf *buf, const posting_view_ctx *ctx,
                               const posting_view_groups *groups) {
    const posting_group *items[9] = {&groups->drafts, &groups->held, &groups->waits, &groups->unknown,
                                          &groups->manual, &groups->desk, &groups->channels, &groups->missed, &groups->lost};
    for (size_t index = 0; index < 9u; index++) {
        if (index == 2u) { append_waits_line(buf, ctx, items[index]); continue; }
        posting_groups_put_line(buf, ctx->now_us, items[index], &WAIT_GROUP_DESCS[index]);
    }
}

void posting_view_render_waiting_all(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    posting_view_groups groups;
    fill_groups(ctx, &groups);
    posting_view_buf_cstr(&reply, "waiting_all:\n");
    append_wait_groups(&reply, ctx, &groups);
    if (posting_view_caller_is_owner(ctx)) posting_view_append_messages(&reply, ctx);
    posting_view_append_needs(ctx, &reply);
    if (reply.overflow) return;
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
