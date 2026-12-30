#include <stddef.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

enum { SWITCH_POST_AND_END_ROOM = 2 * POSTING_SETUP_SWITCH_ROOM };

static const rules_zone_set SWITCH_UTC = {0};

typedef struct switch_plan {
    int64_t utc;
    bool is_latest;
    bool is_held;
    bool is_now;
    uint8_t reserved[5];
} switch_plan;

static bool planned_at(const posting_setup_switch *facts, const posts_entry *entry, switch_plan *plan) {
    const schedule_entry *found = schedule_find(facts->from->schedule, entry->post_id);
    if (found == NULL || found->channel != facts->channel || !schedule_due_utc(facts->from->schedule, entry->post_id, &plan->utc)) return false;
    plan->is_held = schedule_day_turned_quiet(facts->from->schedule, facts->from->rules, found, plan->utc);
    return plan->utc > facts->now_us / CORE_MICROS_PER_SECOND;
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

static bool is_ahead(const posting_setup_switch *facts, const posts_entry *entry, switch_plan *plan) {
    *plan = (switch_plan){0};
    return planned_at(facts, entry, plan) || waits_for_its_week(facts, entry, plan);
}

static bool goes_at_once(const posting_setup_switch *facts, const posts_entry *entry, switch_plan *plan) {
    const int64_t now_utc = facts->now_us / CORE_MICROS_PER_SECOND;
    const int64_t start = posting_phase_start_of(entry->event_id, entry->event_start_utc);
    if (!schedule_due_utc(facts->from->schedule, entry->post_id, &plan->utc) || plan->utc > now_utc) return false;
    plan->is_now = true;
    return !posting_missed_is_late(plan->utc, now_utc, facts->from->content->last_look.missed_limit_s) &&
           !posting_missed_past_start(plan->utc, start, now_utc);
}

uint32_t posting_setup_switch_posts(const posting_setup_switch *facts) {
    return facts->from->posts->count > POSTS_CAP ? POSTS_CAP : facts->from->posts->count;
}

void posting_setup_switch_put_time(posting_view_buf *buf, const rules_state *rules, int64_t utc) {
    const bool is_local = rules->zone_set != 0;
    rules_local_time when;
    if (!rules_utc_to_local(is_local ? &rules->zone : &SWITCH_UTC, utc, &when)) return;
    posting_view_buf_day(buf, when.year, when.month, when.day);
    posting_view_buf_clock(buf, when.hour, when.minute);
    if (!is_local) posting_view_buf_cstr(buf, "Z");
}

static void put_when(posting_view_buf *buf, const posting_setup_switch *facts, const switch_plan *plan) {
    posting_view_buf_cstr(buf, plan->is_latest ? ": when its week is complete, at the latest on " : ": on ");
    posting_setup_switch_put_time(buf, facts->from->rules, plan->utc);
    if (plan->is_held) posting_view_buf_cstr(buf, ", held while its day is quiet");
}

static void put_line(posting_view_buf *buf, const posting_setup_switch *facts, const posts_entry *entry, const switch_plan *plan) {
    post_names_put_title(buf, facts->from->content, entry);
    if (plan->is_now) posting_view_buf_cstr(buf, ": at once, its time has come");
    else put_when(buf, facts, plan);
    posting_view_buf_id(buf, "; to stop it call withdraw with post_id=", entry->post_id);
    posting_view_buf_cstr(buf, "\n");
}

static uint32_t put_ahead(posting_view_buf *buf, const posting_setup_switch *facts, bool has_place) {
    uint32_t named = 0;
    uint32_t left_out = 0;
    for (uint32_t slot = 0; slot < posting_setup_switch_posts(facts); slot++) {
        const posts_entry *entry = &facts->from->posts->entries[slot];
        switch_plan plan;
        if (!is_ahead(facts, entry, &plan) || posting_content_would_go_nowhere(facts->from->content, entry->post_id) == has_place) continue;
        if (buf->cap - buf->used < SWITCH_POST_AND_END_ROOM) {
            left_out += 1u;
            continue;
        }
        if (named == 0) channel_side_put_ahead(buf, has_place);
        put_line(buf, facts, entry, &plan);
        named += 1u;
    }
    return left_out;
}

void posting_setup_switch_put_going(posting_view_buf *buf, const posting_setup_switch *facts) {
    channel_side_put_more_going(buf, put_ahead(buf, facts, true));
    channel_side_put_more(buf, put_ahead(buf, facts, false), "alerts");
}

static bool gets_its_place(const posting_setup_switch *facts, const posts_entry *entry, const posting_out_first *first, switch_plan *plan) {
    if (!posting_out_gets_its_place(facts->from->content, entry->post_id, first)) return false;
    return is_ahead(facts, entry, plan) || goes_at_once(facts, entry, plan);
}

void posting_setup_switch_put_first(posting_view_buf *buf, const posting_setup_switch *facts, const posting_out_first *first) {
    uint32_t named = 0;
    uint32_t left_out = 0;
    for (uint32_t slot = 0; slot < posting_setup_switch_posts(facts); slot++) {
        const posts_entry *entry = &facts->from->posts->entries[slot];
        switch_plan plan;
        if (!gets_its_place(facts, entry, first, &plan)) continue;
        if (buf->cap - buf->used < SWITCH_POST_AND_END_ROOM) {
            left_out += 1u;
            continue;
        }
        if (named == 0) channel_side_put_first(buf, facts->is_shut != 0);
        put_line(buf, facts, entry, &plan);
        named += 1u;
    }
    channel_side_put_more_going(buf, left_out);
}
