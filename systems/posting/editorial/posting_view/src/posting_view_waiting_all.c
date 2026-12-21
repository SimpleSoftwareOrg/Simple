#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

typedef struct posting_view_group {
    uint32_t count;
    int64_t oldest_us;
    uint8_t subject[EDITORIAL_ID_BYTES];
    uint8_t channel;
    uint8_t reason;
    uint8_t has;
    uint8_t reserved;
    uint16_t site_id;
} posting_view_group;

typedef struct posting_view_group_desc {
    const char *label;
    const char *action;
    uint8_t arg;
    uint8_t reserved[7];
} posting_view_group_desc;

typedef struct posting_view_groups {
    posting_view_group drafts;
    posting_view_group held;
    posting_view_group waits;
    posting_view_group unknown;
    posting_view_group manual;
    posting_view_group desk;
    posting_view_group channels;
} posting_view_groups;

static void group_consider(posting_view_group *group, int64_t stamp_us, const uint8_t subject[16]) {
    group->count += 1u;
    if (group->has != 0) {
        if (stamp_us > group->oldest_us) return;
        if (stamp_us == group->oldest_us && memcmp(subject, group->subject, 16) >= 0) return;
    }
    group->oldest_us = stamp_us;
    memcpy(group->subject, subject, 16);
    group->has = 1u;
}

static void scan_drafts(const posts_state *posts, posting_view_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &posts->entries[slot];
        if (entry->state != EDITORIAL_POST_DRAFT) continue;
        group_consider(group, entry->created_us, entry->post_id);
    }
}

static void scan_held_posts(const posting_view_facts *facts, posting_view_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        week_batch_counts counts;
        if (!posting_view_facts_post_held(facts, entry, &counts)) continue;
        group_consider(group, entry->updated_us, entry->post_id);
    }
}

static void scan_pubs(const publications_book *pubs, uint8_t wanted_state, posting_view_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *record = &pubs->records[slot];
        if (record->state != wanted_state) continue;
        group_consider(group, record->changed_us, record->pub_id);
        group->channel = record->channel;
        group->reason = record->reason;
    }
}

static void scan_alert_kind(const posting_alerts_state *alerts, uint8_t kind, posting_view_group *group) {
    memset(group, 0, sizeof *group);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0 || record->kind != kind) continue;
        group_consider(group, record->first_us, record->subject);
        group->channel = record->channel;
        group->reason = record->reason;
        group->site_id = record->site_id;
    }
}

static void fill_groups(const posting_view_ctx *ctx, posting_view_groups *groups) {
    scan_drafts(ctx->facts.posts, &groups->drafts);
    scan_held_posts(&ctx->facts, &groups->held);
    scan_pubs(ctx->facts.pubs, EDITORIAL_PUB_WAITS_PERSON_STATE, &groups->waits);
    scan_pubs(ctx->facts.pubs, EDITORIAL_PUB_UNKNOWN_STATE, &groups->unknown);
    scan_alert_kind(ctx->facts.alerts, POSTING_ALERT_MANUAL_PACK, &groups->manual);
    scan_alert_kind(ctx->facts.alerts, POSTING_ALERT_DESK_STOPPED, &groups->desk);
    scan_alert_kind(ctx->facts.alerts, POSTING_ALERT_CHANNEL_HALTED, &groups->channels);
}

static uint64_t group_age_s(const posting_view_ctx *ctx, const posting_view_group *group) {
    uint64_t now_us;
    uint64_t oldest_us;
    if (group->count == 0 || ctx->now_us == INT64_MIN || group->oldest_us == INT64_MIN) return 0;
    if (ctx->now_us < group->oldest_us) return 0;
    now_us = (uint64_t)ctx->now_us;
    oldest_us = (uint64_t)group->oldest_us;
    return (now_us - oldest_us) / 1000000u;
}

static void append_group_arg(posting_view_buf *buf, uint8_t arg, const posting_view_group *group) {
    if (arg == POSTING_ALERT_ARG_POST) {
        posting_view_buf_cstr(buf, " post_id=");
        posting_view_buf_hex(buf, group->subject, EDITORIAL_ID_BYTES);
    } else if (arg == POSTING_ALERT_ARG_PUB) {
        posting_view_buf_cstr(buf, " pub_id=");
        posting_view_buf_hex(buf, group->subject, EDITORIAL_ID_BYTES);
    } else if (arg == POSTING_ALERT_ARG_CHANNEL) {
        posting_view_buf_cstr(buf, " channel=");
        posting_view_buf_u64(buf, group->channel);
    } else if (arg == POSTING_ALERT_ARG_JOB) {
        posting_view_buf_cstr(buf, " job_id=");
        posting_view_buf_hex(buf, group->subject, EDITORIAL_ID_BYTES);
    } else if (arg == POSTING_ALERT_ARG_SITE) {
        posting_view_buf_cstr(buf, " site_id=");
        posting_view_buf_u64(buf, group->site_id);
        posting_view_buf_cstr(buf, " reason=");
        posting_view_buf_u64(buf, group->reason);
    }
}

static void append_group_line(posting_view_buf *buf, const posting_view_ctx *ctx, const posting_view_group *group,
                              const posting_view_group_desc *desc) {
    posting_view_buf_cstr(buf, desc->label);
    posting_view_buf_cstr(buf, " count=");
    posting_view_buf_u64(buf, group->count);
    posting_view_buf_cstr(buf, " oldest_age_s=");
    posting_view_buf_u64(buf, group_age_s(ctx, group));
    if (group->count == 0) {
        posting_view_buf_cstr(buf, " action=none\n");
        return;
    }
    posting_view_buf_cstr(buf, " action=");
    posting_view_buf_cstr(buf, desc->action);
    append_group_arg(buf, desc->arg, group);
    posting_view_buf_raw(buf, "\n", 1u);
}

static void append_waits_line(posting_view_buf *buf, const posting_view_ctx *ctx,
                              const posting_view_group *group) {
    posting_alert_action action = posting_alerts_action(POSTING_ALERT_PUB_WAIT, group->reason, false);
    posting_view_group_desc desc = {.label = "publications_wait", .action = action.name, .arg = action.arg};
    append_group_line(buf, ctx, group, &desc);
}

static const posting_view_group_desc WAIT_GROUP_DESCS[7] = {
    {"drafts", "approve", POSTING_ALERT_ARG_POST, {0}},
    {"held_batches", "approve", POSTING_ALERT_ARG_POST, {0}},
    {"publications_wait", "record_link", POSTING_ALERT_ARG_PUB, {0}},
    {"unknown", "check_or_resolve", POSTING_ALERT_ARG_PUB, {0}},
    {"manual_packs", "manual_posted", POSTING_ALERT_ARG_PUB, {0}},
    {"desk_runs", "clear", POSTING_ALERT_ARG_SITE, {0}},
    {"channels_halted", "switch_set", POSTING_ALERT_ARG_CHANNEL, {0}}
};

static void append_wait_groups(posting_view_buf *buf, const posting_view_ctx *ctx,
                               const posting_view_groups *groups) {
    const posting_view_group *items[7] = {&groups->drafts, &groups->held, &groups->waits, &groups->unknown,
                                          &groups->manual, &groups->desk, &groups->channels};
    for (size_t index = 0; index < 7u; index++) {
        if (index == 2u) { append_waits_line(buf, ctx, items[index]); continue; }
        append_group_line(buf, ctx, items[index], &WAIT_GROUP_DESCS[index]);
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
