#include <string.h>

#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static posting_rights_ask posting_view_rights_ask(const posting_view_ctx *ctx) {
    return (posting_rights_ask){.access = ctx->facts.access, .ticket = &ctx->answer->call.ticket,
                                .is_owner = posting_view_caller_is_owner(ctx) ? 1u : 0u};
}

uint8_t posting_view_rights_action(const posting_view_ctx *ctx, const char *action) {
    posting_rights_ask ask = posting_view_rights_ask(ctx);
    return posting_rights_missing_action(&ask, action);
}

uint8_t posting_view_rights_buf(const posting_view_ctx *ctx, const posting_view_buf *buf) {
    posting_rights_ask ask = posting_view_rights_ask(ctx);
    core_str_t action = posting_view_buf_part_of(buf, POSTING_PART_ACTION);
    return posting_rights_missing_span(&ask, action.ptr, action.len);
}

void posting_view_append_rights(const posting_view_ctx *ctx, posting_view_buf *buf, uint8_t missing) {
    posting_rights_ask ask = posting_view_rights_ask(ctx);
    const core_str_t note = posting_rights_note(missing);
    if (note.len == 0u || buf == NULL || buf->overflow) return;
    if (posting_ask_authorize(ask.access, ask.ticket, POSTING_TOOL_SHOW) != POSTING_REASON_OK) return;
    if (buf->used > 0u && buf->data[buf->used - 1u] != '\n') posting_view_buf_raw(buf, "\n", 1u);
    posting_view_buf_raw(buf, note.ptr, note.len);
}

uint8_t posting_view_rights_wait_item(const posting_view_ctx *ctx, const posting_order_key *item,
                                      const posting_view_buf *row_buf) {
    uint8_t missing = posting_view_rights_buf(ctx, row_buf);
    const posts_entry *entry;
    const publications_record *rec;
    if (item->kind == POSTING_VIEW_ROW_PUB) {
        rec = &ctx->facts.pubs->records[item->slot];
        missing |= posting_view_rights_action(ctx, posting_view_pub_action_name(rec->state, rec->reason));
        return missing;
    }
    entry = &ctx->facts.posts->entries[item->slot];
    if (item->kind == POSTING_VIEW_ROW_HELD) {
        missing |= posting_view_rights_action(ctx, posting_facts_missing_beside(&ctx->facts, entry).step.action);
        return missing;
    }
    missing |= posting_view_rights_action(ctx, posting_facts_list_step(&ctx->facts, entry).action);
    return missing;
}

static uint8_t posting_view_rights_show_pubs(const posting_view_ctx *ctx, const posts_entry *entry) {
    size_t total = publications_latest_by_post(ctx->facts.pubs, entry->post_id, ctx->scratch->pub_views, POSTING_VIEW_INLINE_MAX);
    size_t shown = total < POSTING_VIEW_INLINE_MAX ? total : POSTING_VIEW_INLINE_MAX;
    uint8_t missing = 0u;
    for (size_t index = 0u; index < shown; index++) {
        const publications_channel_view *item = &ctx->scratch->pub_views[index];
        const publications_record *rec = publications_by_id(ctx->facts.pubs, item->pub_id);
        if (rec == NULL || !pub_follow_is_unclear(ctx->facts.follow, rec)) continue;
        missing |= posting_view_rights_action(ctx, posting_view_pub_action_name(rec->state, rec->reason));
    }
    return missing;
}

static uint8_t posting_view_rights_show_approval(const posting_view_ctx *ctx, const posts_entry *entry) {
    uint8_t missing = 0u;
    posting_content_approval *found = &ctx->scratch->judge_room.gate.approval;
    const lost_words_step settle = lost_words_settle(ctx->facts.content, entry->post_id);
    if (posting_view_no_step(&ctx->facts, entry) != NULL) return 0u;
    missing |= posting_view_rights_action(ctx, settle.action);
    if (posting_content_goes_nowhere(ctx->facts.content, entry->post_id)) {
        missing |= posting_view_rights_action(ctx, "route_ids_set");
    }
    if (posting_view_can_approve_post(ctx, entry)) {
        missing |= posting_view_rights_action(ctx, "approve");
    }
    if (posting_content_approval_of(ctx->facts.content, entry->post_id, found) &&
        ((found->lost_why != 0u && found->lost_why != POSTING_APPROVAL_EVENT_CANCELLED &&
          found->lost_why != POSTING_APPROVAL_EVENT_GONE) || found->place_moved != 0u)) {
        missing |= posting_view_rights_action(ctx, "approve");
    }
    return missing;
}

uint8_t posting_view_rights_show(const posting_view_ctx *ctx, const posts_entry *entry,
                                 const posting_view_buf *sheet) {
    uint8_t missing = posting_view_rights_buf(ctx, sheet);
    const lost_words_step list_step = posting_facts_list_step(&ctx->facts, entry);
    missing |= posting_view_rights_action(ctx, list_step.action);
    missing |= posting_view_rights_show_approval(ctx, entry);
    missing |= posting_view_rights_show_pubs(ctx, entry);
    if (ctx->facts.alerts != NULL && posting_alerts_refused_of(ctx->facts.alerts, entry->post_id) != NULL) {
        missing |= posting_view_rights_action(ctx, "approve");
    }
    return missing;
}

static uint8_t posting_view_rights_schedule_state(const posting_view_ctx *ctx, const posts_entry *entry) {
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE &&
        (entry->reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED || entry->reason == EDITORIAL_WITHDRAW_EVENT_REMOVED)) {
        return 0u;
    }
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE) {
        return posting_view_rights_action(ctx, "approve");
    }
    if (posting_facts_is_online(&ctx->facts, entry->post_id)) return 0u;
    if (entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_STALE_STATE) {
        return posting_view_rights_action(ctx, "approve");
    }
    return 0u;
}

static uint8_t posting_view_rights_schedule_refusal(const posting_view_ctx *ctx, const posts_entry *entry) {
    uint8_t missing = 0u;
    uint16_t route_id = 0u;
    posting_content_approval *found = &ctx->scratch->judge_room.gate.approval;
    if (posting_content_goes_nowhere(ctx->facts.content, entry->post_id) ||
        posting_content_change_has_no_place(ctx->facts.content, entry->post_id, &route_id)) {
        missing |= posting_view_rights_action(ctx, "route_ids_set");
    }
    missing |= posting_view_rights_action(ctx, lost_words_settle(ctx->facts.content, entry->post_id).action);
    if (posting_content_approval_of(ctx->facts.content, entry->post_id, found) &&
        ((found->lost_why != 0u && found->lost_why != POSTING_APPROVAL_EVENT_CANCELLED &&
          found->lost_why != POSTING_APPROVAL_EVENT_GONE) || found->place_moved != 0u)) {
        missing |= posting_view_rights_action(ctx, "approve");
    }
    return missing;
}

uint8_t posting_view_rights_refused_schedule(const posting_view_ctx *ctx) {
    const posts_entry *entry;
    if (ctx == NULL || ctx->answer == NULL || ctx->answer->action != POSTING_TOOL_SCHEDULE) return 0u;
    if (ctx->answer->outcome == POSTING_OUTCOME_OK) return 0u;
    entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    if (entry == NULL) return 0u;
    if (ctx->answer->reason == POSTING_REASON_APPROVAL_REFUSED) {
        return posting_view_rights_schedule_refusal(ctx, entry);
    }
    if (ctx->answer->reason == POSTING_REASON_BAD_TRANSITION) {
        return posting_view_rights_schedule_state(ctx, entry);
    }
    return 0u;
}
