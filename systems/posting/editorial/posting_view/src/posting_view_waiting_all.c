#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

typedef struct posting_view_group {
    posting_group_line line;
    uint8_t kind;
    uint8_t reserved[7];
} posting_view_group;

static void scan_posts(const posting_view_facts *facts, uint8_t wanted, posting_group *group) {
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        if (facts->order->post_waits[slot] != wanted) continue;
        posting_groups_note(group, posting_view_wait_stamp(entry), entry->post_id);
        group->channel = entry->channel;
    }
}

static void scan_pubs(const posting_view_facts *facts, uint8_t wanted, posting_group *group) {
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *record = &facts->pubs->records[slot];
        if (facts->order->pub_waits[slot] != wanted) continue;
        posting_groups_note(group, record->changed_us, record->state == EDITORIAL_PUB_FAILED_STATE ? record->post_id : record->pub_id);
        group->channel = record->channel;
        group->reason = record->reason;
    }
}

static void scan_alerts(const posting_view_facts *facts, uint8_t kind, posting_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &facts->alerts->records[slot];
        if (record->active == 0 || posting_alerts_stop_kind(record->kind) != kind) continue;
        posting_groups_note(group, record->first_us, record->subject);
        group->channel = record->channel;
        group->reason = record->reason;
        group->site_id = record->site_id;
    }
}

static const posting_view_group WAIT_GROUPS[] = {
    {{"pictures_missing", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_PICTURES, {0}},
    {{"drafts", "approve", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_DRAFTS, {0}},
    {{"edited_texts_kept", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_KEPT, {0}},
    {{"stale", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_STALE, {0}},
    {{"held_batches", "approve", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_HELD, {0}},
    {{"publications_wait", NULL, POSTING_ALERT_ARG_PUB, {0}}, POSTING_VIEW_GROUP_WAITS, {0}},
    {{"unknown", "resolve", POSTING_ALERT_ARG_PUB, {0}}, POSTING_VIEW_GROUP_UNKNOWN, {0}},
    {{"manual_packs", "manual_posted", POSTING_ALERT_ARG_PUB, {0}}, POSTING_VIEW_GROUP_PACKS, {0}},
    {{"posts_stopped", "switch_set", POSTING_ALERT_ARG_CHANNEL, {0}}, POSTING_VIEW_GROUP_STOPPED, {0}},
    {{"channels_disabled", "channel_set", POSTING_ALERT_ARG_CHANNEL, {0}}, POSTING_VIEW_GROUP_DISABLED, {0}},
    {{"no_destination", "route_ids_set", POSTING_ALERT_ARG_CHANNEL, {0}}, POSTING_VIEW_GROUP_NOWHERE, {0}},
    {{"held_back", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_HELD_BACK, {0}},
    {{"quiet_days", "withdraw", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_QUIET, {0}},
    {{"changes_paused", "none", POSTING_ALERT_ARG_NONE, {0}}, POSTING_VIEW_GROUP_PAUSED, {0}},
    {{"no_time", "schedule", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_NO_TIME, {0}},
    {{"posts_missed", "schedule", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_MISSED, {0}},
    {{"plans_lost", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_LOST, {0}},
    {{"posts_failed", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_FAILED, {0}},
    {{"event_begun", "show", POSTING_ALERT_ARG_POST, {0}}, POSTING_VIEW_GROUP_BEGUN, {0}}
};

_Static_assert(sizeof WAIT_GROUPS / sizeof WAIT_GROUPS[0] == POSTING_VIEW_GROUPS - 1u, "every row of waiting has its group");

static const posting_view_group ALERT_GROUPS[] = {
    {{"desk_runs", "clear", POSTING_ALERT_ARG_SITE, {0}}, POSTING_ALERT_DESK_STOPPED, {0}},
    {{"channels_halted", "switch_set", POSTING_ALERT_ARG_CHANNEL, {0}}, POSTING_ALERT_CHANNEL_HALTED, {0}}
};

static void put_group(posting_view_buf *buf, const posting_view_ctx *ctx, posting_group *group, posting_group_line line) {
    const uint8_t *pub_id = NULL;
    if (line.arg == POSTING_ALERT_ARG_POST && group->count > 0) pub_id = lost_words_settle(ctx->facts.content, group->subject).pub_id;
    if (pub_id != NULL) {
        line.action = "resolve";
        line.arg = POSTING_ALERT_ARG_PUB;
        memcpy(group->subject, pub_id, EDITORIAL_ID_BYTES);
    }
    posting_groups_put_line(buf, ctx->now_us, group, &line);
}

static uint32_t drafts_without_text(const posting_view_facts *facts) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        if (facts->order->post_waits[slot] != POSTING_VIEW_GROUP_DRAFTS) continue;
        if (posting_view_lacks_part(facts, &facts->posts->entries[slot])) count += 1u;
    }
    return count;
}

static void name_drafts_step(const posting_view_facts *facts, posting_group *group, posting_group_line *line) {
    const posts_entry *first = group->count == 0 ? NULL : posts_find(facts->posts, group->subject);
    uint32_t without = drafts_without_text(facts);
    if (first == NULL) return;
    if (posting_view_lacks_part(facts, first)) {
        line->action = "edit";
        group->others = group->count - without;
        group->others_label = " others_to_approve=";
        return;
    }
    group->others = without;
    group->others_label = " others_to_edit=";
}

static void name_missing(const posting_view_facts *facts, posting_group *group, posting_group_line *line) {
    const posts_entry *held = group->count == 0 ? NULL : posts_find(facts->posts, group->subject);
    posting_facts_missing missing;
    if (held == NULL) return;
    missing = posting_facts_missing_beside(facts, held);
    line->action = missing.step.action;
    memcpy(group->subject, missing.post_id, EDITORIAL_ID_BYTES);
}

static bool is_named_only_when_used(uint8_t kind) {
    return kind == POSTING_VIEW_GROUP_HELD_BACK || kind == POSTING_VIEW_GROUP_DISABLED ||
           kind == POSTING_VIEW_GROUP_QUIET;
}

static void append_wait_group(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_view_group *wanted) {
    posting_group group = {0};
    posting_group_line line = wanted->line;
    scan_posts(&ctx->facts, wanted->kind, &group);
    scan_pubs(&ctx->facts, wanted->kind, &group);
    if (group.count == 0 && is_named_only_when_used(wanted->kind)) return;
    if (line.action == NULL) line.action = posting_alerts_action(POSTING_ALERT_PUB_WAIT, group.reason, false).name;
    if (wanted->kind == POSTING_VIEW_GROUP_DRAFTS) name_drafts_step(&ctx->facts, &group, &line);
    if (wanted->kind == POSTING_VIEW_GROUP_HELD) name_missing(&ctx->facts, &group, &line);
    put_group(buf, ctx, &group, line);
}

static void append_wait_groups(posting_view_buf *buf, const posting_view_ctx *ctx) {
    posting_view_note_waiting(&ctx->facts);
    for (size_t index = 0; index < sizeof WAIT_GROUPS / sizeof WAIT_GROUPS[0]; index++) {
        append_wait_group(buf, ctx, &WAIT_GROUPS[index]);
    }
    for (size_t index = 0; index < sizeof ALERT_GROUPS / sizeof ALERT_GROUPS[0]; index++) {
        posting_group group;
        scan_alerts(&ctx->facts, ALERT_GROUPS[index].kind, &group);
        put_group(buf, ctx, &group, ALERT_GROUPS[index].line);
    }
}

void posting_view_render_waiting_all(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    posting_view_buf_cstr(&reply, "waiting_all:\n");
    append_wait_groups(&reply, ctx);
    answer_words_drafts_soon(&reply, drafting_count_soon(ctx->facts.drafting, ctx->facts.content,
                                                         posting_view_utc(ctx->now_us)));
    posting_view_put_unseen(&reply, &ctx->facts);
    answer_words_drafts_later(&reply, drafting_waiting_count(ctx->facts.drafting));
    if (posting_view_caller_is_owner(ctx)) posting_view_append_messages(&reply, ctx);
    posting_answer_lines_append_needs(&reply, ctx->facts.alerts, ctx->facts.posts, POSTING_VIEW_INLINE_MAX);
    if (reply.overflow) return;
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
