#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

typedef struct posting_view_alert_group {
    posting_group_line line;
    uint8_t kind;
    uint8_t reserved[7];
} posting_view_alert_group;

static void scan_drafts(const posting_view_facts *facts, posting_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        if (entry->state != EDITORIAL_POST_DRAFT || posting_rows_over(facts, entry)) continue;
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

static void scan_alerts(const posting_view_facts *facts, uint8_t kind, posting_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        if (record->active == 0 || posting_alerts_stop_kind(record->kind) != kind) continue;
        if (posting_rows_no_step(facts, record) != NULL) continue;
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
        if (!posting_view_facts_post_held(facts, entry, &counts) || posting_rows_over(facts, entry)) continue;
        posting_groups_note(group, entry->updated_us, entry->post_id);
    }
}

static void append_waits_line(posting_view_buf *buf, const posting_view_ctx *ctx,
                              const posting_group *group) {
    posting_alert_action action = posting_alerts_action(POSTING_ALERT_PUB_WAIT, group->reason, false);
    posting_group_line desc = {.label = "publications_wait", .action = action.name, .arg = action.arg};
    posting_groups_put_line(buf, ctx->now_us, group, &desc);
}

static const posting_group_line DRAFTS_LINE = {"drafts", "approve", POSTING_ALERT_ARG_POST, {0}};
static const posting_group_line HELD_LINE = {"held_batches", "approve", POSTING_ALERT_ARG_POST, {0}};
static const posting_group_line UNKNOWN_LINE = {"unknown", "check_or_resolve", POSTING_ALERT_ARG_PUB, {0}};

static const posting_view_alert_group ALERT_GROUPS[] = {
    {{"manual_packs", "manual_posted", POSTING_ALERT_ARG_PUB, {0}}, POSTING_ALERT_MANUAL_PACK, {0}},
    {{"desk_runs", "clear", POSTING_ALERT_ARG_SITE, {0}}, POSTING_ALERT_DESK_STOPPED, {0}},
    {{"channels_halted", "switch_set", POSTING_ALERT_ARG_CHANNEL, {0}}, POSTING_ALERT_CHANNEL_HALTED, {0}},
    {{"posts_missed", "schedule", POSTING_ALERT_ARG_POST, {0}}, POSTING_ALERT_POST_MISSED, {0}},
    {{"plans_lost", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_ALERT_APPROVAL_LOST, {0}},
    {{"posts_failed", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_ALERT_POST_FAILED, {0}}
};

static void append_wait_groups(posting_view_buf *buf, const posting_view_ctx *ctx) {
    posting_group group;
    scan_drafts(&ctx->facts, &group);
    posting_groups_put_line(buf, ctx->now_us, &group, &DRAFTS_LINE);
    scan_held_posts(&ctx->facts, &group);
    posting_groups_put_line(buf, ctx->now_us, &group, &HELD_LINE);
    scan_pubs(ctx->facts.pubs, EDITORIAL_PUB_WAITS_PERSON_STATE, &group);
    append_waits_line(buf, ctx, &group);
    scan_pubs(ctx->facts.pubs, EDITORIAL_PUB_UNKNOWN_STATE, &group);
    posting_groups_put_line(buf, ctx->now_us, &group, &UNKNOWN_LINE);
    for (size_t index = 0; index < sizeof ALERT_GROUPS / sizeof ALERT_GROUPS[0]; index++) {
        scan_alerts(&ctx->facts, ALERT_GROUPS[index].kind, &group);
        posting_groups_put_line(buf, ctx->now_us, &group, &ALERT_GROUPS[index].line);
    }
}

void posting_view_render_waiting_all(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    posting_view_buf_cstr(&reply, "waiting_all:\n");
    append_wait_groups(&reply, ctx);
    answer_words_drafts_soon(&reply, posting_view_drafts_soon(ctx));
    answer_words_drafts_later(&reply, drafting_waiting_count(ctx->facts.drafting));
    if (posting_view_caller_is_owner(ctx)) posting_view_append_messages(&reply, ctx);
    posting_view_append_needs(ctx, &reply);
    if (reply.overflow) return;
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
