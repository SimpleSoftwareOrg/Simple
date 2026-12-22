#include <string.h>

#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static int cmp_where_key(const posting_view_where_key *left, const posting_view_where_key *right) {
    unsigned char left_zero = (unsigned char)left->lang[0];
    unsigned char right_zero = (unsigned char)right->lang[0];
    unsigned char left_one = (unsigned char)left->lang[1];
    unsigned char right_one = (unsigned char)right->lang[1];
    if (left->channel != right->channel) return left->channel < right->channel ? -1 : 1;
    if (left_zero != right_zero) return left_zero < right_zero ? -1 : 1;
    if (left_one != right_one) return left_one < right_one ? -1 : 1;
    return memcmp(left->post_id, right->post_id, EDITORIAL_ID_BYTES);
}

static bool next_event_post(const posts_state *posts, const uint8_t event_id[EDITORIAL_ID_BYTES],
                            const posting_view_where_key *cursor, posting_view_where_key *best) {
    memset(best, 0, sizeof *best);
    for (uint32_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &posts->entries[idx];
        posting_view_where_key cand = {.slot = idx, .channel = entry->channel, .active = 1u};
        if (entry->state < EDITORIAL_POST_DRAFT || entry->state > EDITORIAL_POST_WITHDRAWN_STATE) continue;
        if (memcmp(entry->event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        cand.lang[0] = entry->lang[0];
        cand.lang[1] = entry->lang[1];
        memcpy(cand.post_id, entry->post_id, EDITORIAL_ID_BYTES);
        if (cursor->active != 0 && cmp_where_key(&cand, cursor) <= 0) continue;
        if (best->active == 0 || cmp_where_key(&cand, best) < 0) *best = cand;
    }
    return best->active != 0;
}

static void format_where_prefix(posting_view_buf *buf, const posting_view_facts *facts, const posts_entry *entry) {
    posting_view_buf_cstr(buf, "ch=");
    posting_view_buf_u64(buf, entry->channel);
    posting_view_buf_cstr(buf, " lang=");
    posting_view_buf_plain(buf, entry->lang, EDITORIAL_LANG_BYTES);
    posting_view_buf_id(buf, " post=", entry->post_id);
    posting_view_buf_cstr(buf, " rev=");
    posting_view_buf_u64(buf, entry->revision);
    posting_view_buf_cstr(buf, " post_state=");
    posting_view_put_post_state(buf, facts, entry);
}

static bool view_channel_askable(const posting_view_ctx *ctx, uint8_t channel) {
    posting_content_channel channel_info;
    if (!posting_content_channel_of(ctx->facts.content, channel, &channel_info)) return false;
    if (channel_info.has_desc == 0u) return false;
    if (channel_info.desc.mode != EDITORIAL_MODE_API) return false;
    if (channel_info.desc.outcome_class != EDITORIAL_CLASS_LISTING) return false;
    if (channel_info.desc.service < 1u || channel_info.desc.service > EDITORIAL_SERVICES_MAX) return false;
    return channel_info.desc.enabled != 0u;
}

static const posting_alert_record *view_desk_alert(const posting_view_ctx *ctx,
                                                   const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_record *best = NULL;
    if (ctx->facts.alerts == NULL || post_id == NULL) return NULL;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &ctx->facts.alerts->records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_DESK_STOPPED) continue;
        if (memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (best == NULL || record->last_us > best->last_us) best = record;
    }
    return best;
}

static void format_where_alert_reason(posting_view_buf *buf, const posting_alert_record *alert) {
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_cstr(buf, posting_alerts_reason_text(POSTING_ALERT_DESK_STOPPED, alert->reason));
    posting_view_buf_cstr(buf, " site=");
    posting_view_buf_u64(buf, alert->site_id);
}

static void format_where_wait(const posting_view_ctx *ctx, posting_view_buf *buf,
                              const publications_channel_view *item,
                              const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_record *alert = view_desk_alert(ctx, post_id);
    if (item->state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        posting_view_buf_cstr(buf, " waits for a person");
        if (alert != NULL) { format_where_alert_reason(buf, alert); return; }
        const publications_record *record = publications_by_id(ctx->facts.pubs, item->pub_id);
        uint8_t reason = record != NULL ? record->reason : 0u;
        posting_view_buf_cstr(buf, " reason=");
        posting_view_buf_cstr(buf, posting_alerts_reason_text(POSTING_ALERT_PUB_WAIT, reason));
        return;
    }
    if (item->state == EDITORIAL_PUB_FAILED_STATE && alert != NULL) {
        posting_view_buf_cstr(buf, " waits for a person");
        format_where_alert_reason(buf, alert);
    }
}

static void format_where_marks(const posting_view_ctx *ctx, posting_view_buf *buf,
                               const publications_channel_view *item,
                               const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    int64_t gone_utc = 0;
    format_where_wait(ctx, buf, item, post_id);
    if (item->state != EDITORIAL_PUB_LIVE_STATE) return;
    if (pub_marks_gone_utc(ctx->facts.marks, item->pub_id, item->channel, &gone_utc)) {
        posting_view_buf_cstr(buf, " gone=1 gone_utc=");
        posting_view_buf_i64(buf, gone_utc);
        return;
    }
    if (!view_channel_askable(ctx, item->channel)) {
        posting_view_buf_cstr(buf, " watch=unwatched (channel cannot be asked)");
    }
}

static bool format_where_held(const posting_view_ctx *ctx, posting_view_buf *buf, const posts_entry *entry) {
    week_batch_counts counts;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (!posting_view_facts_post_held(&ctx->facts, entry, &counts) || !posting_view_facts_pub_id(entry, pub_id)) {
        return false;
    }
    posting_view_buf_id(buf, " pub=", pub_id);
    posting_view_buf_cstr(buf, " state=held reason=");
    posting_view_append_held_reason(buf, &counts);
    return true;
}

static const char *where_pub_state_name(const posting_view_ctx *ctx, const publications_channel_view *item) {
    const pub_follow_mark *mark = pub_follow_mark_for(ctx->facts.follow, item->pub_id, item->channel);
    if (mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN) return "withdrawn";
    return posting_view_pub_state_name(item->state);
}

static const char *where_follow_status_name(uint8_t operation, uint8_t status) {
    static const char *const edit_names[8] = {
        "none", "edit_pending", "edit_in_flight", "edit_applied",
        "edit_failed", "edit_unknown", "manual_remove", "edit_withdrawn"
    };
    static const char *const delete_names[8] = {
        "none", "delete_pending", "delete_in_flight", "delete_applied",
        "delete_failed", "delete_unknown", "manual_remove", "withdrawn"
    };
    if (status >= 8u) return "unknown";
    if (status == 6u) return "manual_remove";
    if (operation == CHANNELS_OP_DELETE) return delete_names[status];
    return edit_names[status];
}

static void format_where_follow(const posting_view_ctx *ctx, posting_view_buf *buf,
                                const publications_channel_view *item) {
    const pub_follow_mark *mark = pub_follow_mark_for(ctx->facts.follow, item->pub_id, item->channel);
    const pub_follow_action *action;
    const char *name;
    if (mark != NULL) {
        if (mark->state == PUB_FOLLOW_MARK_SUPERSEDED) posting_view_buf_cstr(buf, " superseded=1");
        return;
    }
    action = pub_follow_action_for(ctx->facts.follow, item->pub_id, item->channel);
    if (action == NULL) action = pub_follow_action_for_old(ctx->facts.follow, item->pub_id, item->channel);
    if (action == NULL) return;
    name = where_follow_status_name(action->operation, action->status);
    if (strcmp(name, "none") == 0) return;
    posting_view_buf_cstr(buf, " follow=");
    posting_view_buf_cstr(buf, name);
}

static void format_where_address(posting_view_buf *buf, const publications_channel_view *item) {
    if (item->url.len == 0 || item->url.ptr == NULL) return;
    posting_view_buf_cstr(buf, " address=");
    posting_view_buf_plain(buf, item->url.ptr, item->url.len);
}

static void format_where_published(const posting_view_ctx *ctx, posting_view_buf *buf, const posts_entry *entry,
                                   const publications_channel_view *item) {
    posting_view_buf_id(buf, " pub=", item->pub_id);
    posting_view_buf_cstr(buf, " state=");
    if (!posting_view_append_stopped(buf, &ctx->facts, item->pub_id)) {
        posting_view_buf_cstr(buf, where_pub_state_name(ctx, item));
    }
    posting_view_buf_cstr(buf, " confirmed=");
    posting_view_buf_u64(buf, item->confirmed);
    format_where_follow(ctx, buf, item);
    format_where_marks(ctx, buf, item, entry->post_id);
    format_where_address(buf, item);
}

static void format_where_pub(const posting_view_ctx *ctx, posting_view_buf *buf, const posts_entry *entry,
                             const publications_channel_view *item) {
    size_t mark = buf->used;
    if (buf->overflow) return;
    format_where_prefix(buf, &ctx->facts, entry);
    if (item != NULL) {
        format_where_published(ctx, buf, entry, item);
    } else if (!format_where_held(ctx, buf, entry)) {
        posting_view_buf_cstr(buf, " pub=none state=none");
    }
    posting_names_append_tail(buf, &ctx->facts, entry, " channel=");
    posting_view_buf_raw(buf, "\n", 1u);
    if (buf->overflow) buf->used = mark;
}

static size_t append_post_pubs(const posting_view_ctx *ctx, const posts_entry *entry,
                               posting_view_buf *buf, size_t limit_pair_start) {
    size_t max_rows = limit_pair_start & 0xFFFFu;
    size_t total = limit_pair_start >> 16;
    size_t pcount = publications_by_post(ctx->facts.pubs, entry->post_id, ctx->scratch->pub_views,
                                         POSTING_VIEW_INLINE_MAX);
    if (pcount == 0) {
        if (total < max_rows) format_where_pub(ctx, buf, entry, NULL);
        return total + 1u;
    }
    for (size_t idx = 0; idx < pcount && idx < POSTING_VIEW_INLINE_MAX; idx++) {
        if (total < max_rows) format_where_pub(ctx, buf, entry, &ctx->scratch->pub_views[idx]);
        total += 1u;
    }
    return total;
}

static size_t collect_where_rows(const posting_view_ctx *ctx, posting_view_buf *buf, size_t max_rows,
                                 bool *truncated) {
    posting_view_where_key cursor = {0};
    posting_view_where_key next;
    size_t total = 0;
    *truncated = false;
    while (next_event_post(ctx->facts.posts, ctx->answer->event_id, &cursor, &next)) {
        const posts_entry *entry = &ctx->facts.posts->entries[next.slot];
        total = append_post_pubs(ctx, entry, buf, (total << 16) | (max_rows & 0xFFFFu));
        if (buf->overflow) *truncated = true;
        cursor = next;
    }
    if (total > max_rows) *truncated = true;
    return total;
}

static void send_where_blob(const posting_view_ctx *ctx, size_t total) {
    posting_view_buf list = {.data = (char *)ctx->scratch->list_buf, .cap = POSTING_VIEW_LIST_CAP};
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    bool truncated = false;
    uint32_t list_len = 0;
    (void)collect_where_rows(ctx, &list, POSTING_VIEW_BLOB_ROWS_MAX, &truncated);
    if (!posting_view_narrow_u32(list.used, &list_len)) return;
    (void)posting_view_emit_blob(ctx, ctx->scratch->list_buf, list_len, ctx->scratch->blob_hash);
    posting_view_buf_cstr(&reply, "where: ");
    posting_view_buf_hex(&reply, ctx->answer->event_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(&reply, " rows=");
    posting_view_buf_u64(&reply, total);
    posting_view_buf_raw(&reply, "\n", 1u);
    posting_view_put_blob_ref(&reply, "list_blob", ctx->scratch->blob_hash, list_len);
    if (truncated) posting_view_buf_cstr(&reply, " truncated=1");
    posting_view_buf_raw(&reply, "\n", 1u);
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}

void posting_view_render_where(const posting_view_ctx *ctx) {
    posting_view_buf reply = {.data = ctx->scratch->reply_buf, .cap = POSTING_VIEW_REPLY_MAX};
    bool truncated = false;
    size_t total;
    posting_view_buf_cstr(&reply, "where: ");
    posting_view_buf_hex(&reply, ctx->answer->event_id, EDITORIAL_ID_BYTES);
    posting_view_buf_raw(&reply, "\n", 1u);
    total = collect_where_rows(ctx, &reply, POSTING_VIEW_INLINE_MAX, &truncated);
    if (total > POSTING_VIEW_INLINE_MAX || truncated) { send_where_blob(ctx, total); return; }
    posting_view_send_text(ctx, (core_str_t){reply.data, reply.used}, 0);
}
