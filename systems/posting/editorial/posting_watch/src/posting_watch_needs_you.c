#include <limits.h>
#include <stdbool.h>
#include <string.h>

#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"

enum {
    POSTING_WATCH_FLAG_TOTAL = 1u,
    POSTING_WATCH_FLAG_SOON = 2u,
    POSTING_WATCH_FLAG_MISSED = 4u
};

static const int64_t POSTING_WATCH_MICROS = 1000000;

static bool posting_watch_needs_ready(const posting_watch_needs_facts *facts) {
    const posting_view_facts *seen;
    if (facts == NULL || facts->view == NULL || facts->access == NULL || facts->room == NULL) return false;
    seen = facts->view;
    return seen->alerts != NULL && seen->posts != NULL && seen->pubs != NULL && seen->rules != NULL;
}

static bool posting_watch_allowed(const posting_watch_needs_facts *facts, const call_ticket *ticket, uint8_t tool) {
    return posting_ask_authorize(facts->access, ticket, tool) == POSTING_REASON_OK;
}

static bool posting_watch_can_settle(const posting_watch_needs_facts *facts, const call_ticket *ticket, posting_alert_step step) {
    posting_alert_tool found = posting_alerts_step_tool(step);
    const posting_view_facts *seen = facts->view;
    if (found.kind == POSTING_ALERT_TOOL_OWNER) return posting_setup_is_owner(seen->owners, ticket);
    if (found.kind == POSTING_ALERT_TOOL_POSTING) return posting_watch_allowed(facts, ticket, found.tool);
    return false;
}

static int64_t posting_watch_now_us(int64_t now_utc) {
    if (now_utc > INT64_MAX / POSTING_WATCH_MICROS) return INT64_MAX;
    if (now_utc < INT64_MIN / POSTING_WATCH_MICROS) return INT64_MIN;
    return now_utc * POSTING_WATCH_MICROS;
}

static bool posting_watch_is_past(int64_t due_utc, int64_t now_utc) {
    return due_utc > 0 && due_utc <= now_utc;
}

static bool posting_watch_is_soon(int64_t due_utc, int64_t now_utc) {
    if (due_utc <= 0 || due_utc <= now_utc) return false;
    if (now_utc < 0 && due_utc > INT64_MAX + now_utc) return false;
    return due_utc - now_utc < (int64_t)POSTING_WATCH_SOON_S;
}

static bool posting_watch_has_no_yes(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_STALE_STATE;
}

static bool posting_watch_post_online(const posting_view_facts *seen, const posts_entry *entry) {
    return seen->follow != NULL && posting_facts_is_online(seen, entry->post_id);
}

static uint32_t posting_watch_post_slot(const posts_state *posts, const posts_entry *entry) {
    uint32_t slot = POSTS_CAP;
    const ptrdiff_t offset = entry - posts->entries;
    if (offset < 0 || offset >= POSTS_CAP || !posting_values_narrow_u32((size_t)offset, &slot)) return POSTS_CAP;
    return slot;
}

static void posting_watch_add(uint32_t *counter, uint32_t amount) {
    if (amount > UINT32_MAX - *counter) *counter = UINT32_MAX;
    else *counter += amount;
}

static void posting_watch_note_first(posting_watch_needs_out *result, const posting_watch_walk_row *row,
                                     bool is_soon) {
    if (row->due_utc <= 0) return;
    if (result->first_utc != 0 && row->due_utc > result->first_utc) return;
    if (result->first_utc == row->due_utc) {
        if (is_soon) result->first_is_soon = 1u;
        return;
    }
    result->first_utc = row->due_utc;
    result->first_is_soon = is_soon ? 1u : 0u;
    result->first_channel = row->channel;
    result->first_kind = row->has_post != 0u ? POSTING_WATCH_FIRST_POST : POSTING_WATCH_FIRST_CHANNEL;
    memset(result->first_post, 0, sizeof result->first_post);
    if (row->has_post != 0u && row->post_id != NULL) memcpy(result->first_post, row->post_id, EDITORIAL_ID_BYTES);
}

static void posting_watch_mark_flag(uint8_t *flags, uint8_t bit, uint32_t *counter) {
    if ((*flags & bit) != 0u) return;
    *flags |= bit;
    posting_watch_add(counter, 1u);
}

static void posting_watch_note_post(const posting_watch_needs_facts *facts, const posting_watch_walk_row *row,
                                    uint8_t mark, posting_watch_needs_out *result) {
    const posting_view_facts *seen = facts->view;
    uint32_t slot = row->entry != NULL ? posting_watch_post_slot(seen->posts, row->entry) : POSTS_CAP;
    uint8_t *flags;
    if (slot >= POSTS_CAP) {
        posting_watch_add(&result->total, row->count);
        return;
    }
    flags = &facts->room->post_flags[slot];
    posting_watch_mark_flag(flags, POSTING_WATCH_FLAG_TOTAL, &result->total);
    if ((mark & POSTING_WATCH_FLAG_MISSED) != 0u) posting_watch_mark_flag(flags, POSTING_WATCH_FLAG_MISSED, &result->missed);
    if ((mark & POSTING_WATCH_FLAG_SOON) != 0u) posting_watch_mark_flag(flags, POSTING_WATCH_FLAG_SOON, &result->soon);
}

static uint8_t posting_watch_row_mark(const posting_view_facts *seen, const posting_watch_walk_row *row) {
    bool online;
    bool past;
    bool is_missed;
    bool is_soon;
    if (row->entry == NULL) return 0u;
    online = posting_watch_post_online(seen, row->entry);
    past = row->force_missed != 0u || posting_watch_is_past(row->due_utc, seen->now_utc);
    is_missed = !online && past;
    is_soon = !is_missed && posting_watch_has_no_yes(row->entry) &&
              posting_watch_is_soon(row->due_utc, seen->now_utc);
    return (is_missed ? POSTING_WATCH_FLAG_MISSED : 0u) | (is_soon ? POSTING_WATCH_FLAG_SOON : 0u);
}

static void posting_watch_record_row(const posting_watch_needs_facts *facts, const posting_watch_walk_row *row,
                                     posting_watch_needs_out *result) {
    uint8_t mark = posting_watch_row_mark(facts->view, row);
    if (row->has_post == 0u) posting_watch_add(&result->total, row->count);
    else posting_watch_note_post(facts, row, mark, result);
    posting_watch_note_first(result, row, (mark & POSTING_WATCH_FLAG_SOON) != 0u);
}

static void posting_watch_init_ctx(const posting_watch_needs_facts *facts, posting_watch_ctx *ctx) {
    memset(ctx, 0, sizeof *ctx);
    ctx->facts = *facts->view;
    ctx->facts.order = &facts->room->order;
    ctx->facts.approve_ask = NULL;
    ctx->now_us = posting_watch_now_us(ctx->facts.now_utc);
    ctx->work = (posting_watch_work){
        .plan_room = &facts->room->plan_room,
        .planned = &facts->room->planned,
        .counts = &facts->room->counts,
        .draft_first_utc = facts->room->draft_first_utc,
    };
}

static void posting_watch_count_rows(const posting_watch_needs_facts *facts, const call_ticket *ticket,
                                     const posting_watch_ctx *ctx, posting_watch_needs_out *result) {
    posting_watch_walk walk;
    posting_watch_walk_row row;
    posting_watch_walk_open(&walk, ctx);
    while (posting_watch_walk_next(&walk, &row)) {
        if (row.severity != POSTING_ALERT_SEVERITY_PERSON) continue;
        if (!posting_watch_can_settle(facts, ticket, row.step)) continue;
        posting_watch_record_row(facts, &row, result);
    }
    result->alert_steps = walk.alert_steps;
    result->post_steps = walk.post_steps;
    result->pub_steps = walk.pub_steps;
    result->planned_steps = walk.planned_steps;
}

void posting_watch_needs_you(const posting_watch_needs_facts *facts, uint32_t person,
                             posting_watch_needs_out *result) {
    call_ticket ticket = {.caller = CALL_CALLER_PERSON, .person = person};
    posting_watch_ctx ctx;
    if (result == NULL) return;
    memset(result, 0, sizeof *result);
    if (!posting_watch_needs_ready(facts) || !posting_watch_allowed(facts, &ticket, POSTING_TOOL_ALERTS)) return;
    memset(facts->room->post_flags, 0, sizeof facts->room->post_flags);
    posting_watch_init_ctx(facts, &ctx);
    posting_watch_prepare(&ctx);
    posting_watch_count_rows(facts, &ticket, &ctx, result);
}

static void posting_watch_say_one(const posting_watch_needs_out *result, const posting_when_moment *moment,
                                  posting_view_buf *text) {
    if (result->first_utc > 0 && moment != NULL && result->first_is_soon != 0u) {
        posting_view_buf_cstr(text, "1 post needs you before ");
        posting_when_put_time(text, moment);
        posting_view_buf_cstr(text, ": it has no yes yet.");
        return;
    }
    if (result->first_utc > 0 && moment != NULL) {
        posting_view_buf_cstr(text, "1 post needs you, the first by ");
        posting_when_put_time(text, moment);
        posting_view_buf_cstr(text, ".");
        return;
    }
    posting_view_buf_cstr(text, "1 post needs you.");
}

void posting_watch_say_needs_you(const posting_watch_needs_out *result, const posting_when_moment *moment,
                                 posting_view_buf *text) {
    if (result == NULL || text == NULL || result->total == 0u) return;
    if (result->total == 1u) {
        posting_watch_say_one(result, moment, text);
        return;
    }
    posting_view_buf_u64(text, result->total);
    posting_view_buf_cstr(text, " posts need you");
    if (result->first_utc > 0 && moment != NULL) {
        posting_view_buf_cstr(text, ", the first by ");
        posting_when_put_time(text, moment);
    }
    posting_view_buf_cstr(text, ".");
}
