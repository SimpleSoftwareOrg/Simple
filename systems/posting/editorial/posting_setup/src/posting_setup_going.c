#include <stddef.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"

static const rules_zone_set SWITCH_UTC = {0};

typedef struct switch_plan {
    int64_t utc;
    bool is_latest;
    uint8_t reserved[7];
} switch_plan;

static bool planned_at(const posting_setup_switch *facts, const posts_entry *entry, switch_plan *plan) {
    const schedule_entry *found = schedule_find(facts->from->schedule, entry->post_id);
    if (found == NULL || found->channel != facts->channel) return false;
    return schedule_due_utc(facts->from->schedule, entry->post_id, &plan->utc) && plan->utc > facts->now_us / 1000000;
}

static bool waits_for_its_week(const posting_setup_switch *facts, const posts_entry *entry, switch_plan *plan) {
    const week_batch_query query = {.posts = facts->from->posts, .rules = facts->from->rules, .batch = facts->from->week_batch,
                                    .content = facts->from->content, .post_id = entry->post_id};
    const week_batch_approvals approvals = {.now_us = facts->now_us};
    week_batch_outlook outlook;
    if (entry->channel != facts->channel || entry->state != EDITORIAL_POST_APPROVED_STATE) return false;
    week_batch_outlook_of(&query, &approvals, &outlook);
    plan->is_latest = outlook.kind == WEEK_BATCH_OUTLOOK_HELD;
    plan->utc = plan->is_latest ? outlook.latest_utc : outlook.due_utc;
    return plan->is_latest || outlook.kind == WEEK_BATCH_OUTLOOK_PLANNED;
}

uint32_t posting_setup_switch_posts(const posting_setup_switch *facts) {
    return facts->from->posts->count > POSTS_CAP ? POSTS_CAP : facts->from->posts->count;
}

static void put_heading(posting_view_buf *buf, const posting_setup_switch *facts) {
    posting_view_buf_cstr(buf, facts->is_off != 0 ? "These posts go out by themselves once the channel is switched on:\n"
                                                  : "These posts go out by themselves again:\n");
}

void posting_setup_switch_put_time(posting_view_buf *buf, const rules_state *rules, int64_t utc) {
    const bool is_local = rules->zone_set != 0;
    rules_local_time when;
    if (!rules_utc_to_local(is_local ? &rules->zone : &SWITCH_UTC, utc, &when)) return;
    posting_view_buf_day(buf, when.year, when.month, when.day);
    posting_view_buf_clock(buf, when.hour, when.minute);
    if (!is_local) posting_view_buf_cstr(buf, "Z");
}

void posting_setup_switch_put_title(posting_view_buf *buf, const posting_setup_switch *facts, const posts_entry *entry) {
    const posting_lines_named post = {.event_id = entry->event_id, .origin = entry->origin};
    const core_str_t title = posting_lines_title(facts->from->content, &post);
    posting_view_buf_plain(buf, title.ptr, title.len);
}

static void put_line(posting_view_buf *buf, const posting_setup_switch *facts, const posts_entry *entry, const switch_plan *plan) {
    posting_setup_switch_put_title(buf, facts, entry);
    posting_view_buf_cstr(buf, plan->is_latest ? ": when its week is complete, at the latest on " : ": on ");
    posting_setup_switch_put_time(buf, facts->from->rules, plan->utc);
    posting_view_buf_id(buf, "; to stop it call withdraw with post_id=", entry->post_id);
    posting_view_buf_cstr(buf, "\n");
}

void posting_setup_switch_put_going(posting_view_buf *buf, const posting_setup_switch *facts) {
    uint32_t named = 0;
    uint32_t left_out = 0;
    for (uint32_t slot = 0; slot < posting_setup_switch_posts(facts); slot++) {
        const posts_entry *entry = &facts->from->posts->entries[slot];
        switch_plan plan = {0};
        if (!planned_at(facts, entry, &plan) && !waits_for_its_week(facts, entry, &plan)) continue;
        if (buf->cap - buf->used < 2u * POSTING_SETUP_SWITCH_ROOM) {
            left_out += 1u;
            continue;
        }
        if (named == 0) put_heading(buf, facts);
        put_line(buf, facts, entry, &plan);
        named += 1u;
    }
    channel_side_put_more(buf, left_out, "waiting");
}
