#include <stddef.h>

#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static const rules_zone_set BACK_UTC = {0};

typedef struct back_plan {
    int64_t utc;
    bool is_latest;
    uint8_t reserved[7];
} back_plan;

static bool planned_at(const posting_setup_back *facts, const posts_entry *entry, back_plan *plan) {
    const schedule_entry *found = schedule_find(facts->schedule, entry->post_id);
    if (found == NULL || found->channel != facts->channel) return false;
    return schedule_due_utc(facts->schedule, entry->post_id, &plan->utc) && plan->utc > facts->now_us / 1000000;
}

static bool waits_for_its_week(const posting_setup_back *facts, const posts_entry *entry, back_plan *plan) {
    const week_batch_query query = {.posts = facts->posts, .rules = facts->rules, .batch = facts->week_batch,
                                    .content = facts->content, .post_id = entry->post_id};
    const week_batch_approvals approvals = {.now_us = facts->now_us};
    week_batch_outlook outlook;
    if (entry->channel != facts->channel || entry->state != EDITORIAL_POST_APPROVED_STATE) return false;
    week_batch_outlook_of(&query, &approvals, &outlook);
    plan->is_latest = outlook.kind == WEEK_BATCH_OUTLOOK_HELD;
    plan->utc = plan->is_latest ? outlook.latest_utc : outlook.due_utc;
    return plan->is_latest || outlook.kind == WEEK_BATCH_OUTLOOK_PLANNED;
}

static void put_heading(posting_view_buf *buf, const posting_setup_back *facts) {
    posting_view_buf_cstr(buf, facts->is_off != 0 ? "These posts go out by themselves once the channel is switched on:\n"
                                                  : "These posts go out by themselves again:\n");
}

static void put_time(posting_view_buf *buf, const rules_state *rules, int64_t utc) {
    const bool is_local = rules->zone_set != 0;
    rules_local_time when;
    if (!rules_utc_to_local(is_local ? &rules->zone : &BACK_UTC, utc, &when)) return;
    posting_view_buf_day(buf, when.year, when.month, when.day);
    posting_view_buf_clock(buf, when.hour, when.minute);
    if (!is_local) posting_view_buf_cstr(buf, "Z");
}

static void put_line(posting_view_buf *buf, const posting_setup_back *facts, const posts_entry *entry, const back_plan *plan) {
    const posting_lines_named post = {.event_id = entry->event_id, .origin = entry->origin};
    const core_str_t title = posting_lines_title(facts->content, &post);
    posting_view_buf_plain(buf, title.ptr, title.len);
    posting_view_buf_cstr(buf, plan->is_latest ? ": when its week is complete, at the latest on " : ": on ");
    put_time(buf, facts->rules, plan->utc);
    posting_view_buf_id(buf, "; to stop it call withdraw with post_id=", entry->post_id);
    posting_view_buf_cstr(buf, "\n");
}

static void put_left_out(posting_view_buf *buf, uint32_t left_out) {
    if (left_out == 0) return;
    posting_view_buf_cstr(buf, "and ");
    posting_view_buf_u64(buf, left_out);
    posting_view_buf_cstr(buf, " more; waiting names them\n");
}

void posting_setup_put_back(posting_view_buf *buf, const posting_setup_back *facts) {
    const uint32_t count = facts->posts->count > POSTS_CAP ? POSTS_CAP : facts->posts->count;
    uint32_t named = 0;
    uint32_t left_out = 0;
    for (uint32_t slot = 0; slot < count; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        back_plan plan = {0};
        if (!planned_at(facts, entry, &plan) && !waits_for_its_week(facts, entry, &plan)) continue;
        if (buf->cap - buf->used < POSTING_SETUP_BACK_ROOM) {
            left_out += 1u;
            continue;
        }
        if (named == 0) put_heading(buf, facts);
        put_line(buf, facts, entry, &plan);
        named += 1u;
    }
    put_left_out(buf, left_out);
}
