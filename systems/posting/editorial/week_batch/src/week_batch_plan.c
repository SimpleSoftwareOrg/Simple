#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

enum { DAYS_OF_WEEK = 7 };

static bool book_time(week_batch_plan *plan, const posts_entry *entry, int64_t due_utc) {
    rules_slot_set slot = {.due_utc = due_utc, .channel = entry->channel};
    memcpy(slot.event_id, entry->post_id, EDITORIAL_ID_BYTES);
    (void)rules_apply_slot_remove(plan->room, entry->event_id, entry->channel);
    return rules_apply_slot_set(plan->room, &slot) == RULES_OK;
}

static bool planned_in_span(const week_batch_plan *plan, const posts_entry *entry) {
    int32_t day = 0;
    if (entry->channel != plan->channel || entry->state != EDITORIAL_POST_SCHEDULED_STATE) {
        return false;
    }
    day = rules_local_day(&plan->room->zone, entry->due_utc);
    return day >= rules_local_day(&plan->room->zone, plan->now_utc) && day > plan->booked_day && day <= plan->last_day;
}

static bool book_planned(week_batch_plan *plan) {
    const posts_state *posts = plan->scan->posts;
    uint32_t count = posts->count > POSTS_CAP ? POSTS_CAP : posts->count;
    for (uint32_t index = 0u; index < count; index++) {
        const posts_entry *entry = &posts->entries[index];
        if (planned_in_span(plan, entry) && !book_time(plan, entry, entry->due_utc)) {
            return false;
        }
    }
    return true;
}

void week_batch_plan_room(week_batch_plan *plan, uint8_t channel) {
    plan->channel = channel;
    plan->booked_day = INT32_MIN;
    plan->is_open = 0u;
    if (plan->room == NULL) {
        return;
    }
    *plan->room = *plan->scan->rules;
    plan->is_open = 1u;
}

void week_batch_plan_week(week_batch_plan *plan, int32_t week_day) {
    plan->last_day = week_day + DAYS_OF_WEEK - 1;
    if (plan->is_open != 0u && !book_planned(plan)) {
        plan->is_open = 0u;
    }
    plan->booked_day = plan->last_day;
}

static bool day_is_free(const week_batch_plan *plan, int32_t day) {
    const rules_cadence_set *rhythm = rules_channel_of(plan->room, plan->channel);
    if (rhythm == NULL || rules_quiet_date_has(plan->room, day) ||
        ((rhythm->quiet_weekdays >> rules_weekday(day)) & 1u) != 0u) {
        return false;
    }
    return rules_day_post_count(plan->room, plan->channel, day) < rhythm->max_per_day;
}

static bool rhythm_time_on(const week_batch_plan *plan, int32_t day, int64_t *out_due_utc) {
    const rules_cadence_set *rhythm = rules_channel_of(plan->room, plan->channel);
    rules_local_time local = {0};
    rules_utc_match match;
    int32_t year = 0;
    if (rhythm == NULL || !rules_ymd_from_day(day, &year, &local.month, &local.day) || year < 0 || year > UINT16_MAX) {
        return false;
    }
    memcpy(&local.year, &year, sizeof local.year);
    local.hour = rhythm->pref_hour;
    local.minute = rhythm->pref_minute;
    if (rules_local_to_utc(&plan->room->zone, &local, &match) != RULES_TIME_UNIQUE) {
        return false;
    }
    *out_due_utc = match.utc;
    return true;
}

static bool next_free_time(const week_batch_plan *plan, const posts_entry *entry, int64_t *out_due_utc) {
    int32_t first = rules_local_day(&plan->room->zone, plan->now_utc);
    for (int32_t step = 0; step <= RULES_DAYS_SEARCH_MAX; step++) {
        int64_t due_utc = 0;
        if (!rhythm_time_on(plan, first + step, &due_utc) || due_utc < plan->now_utc) {
            continue;
        }
        if (due_utc > entry->event_start_utc) {
            return false;
        }
        if (day_is_free(plan, first + step)) {
            *out_due_utc = due_utc;
            return true;
        }
    }
    return false;
}

static bool rhythm_time(const week_batch_plan *plan, const posts_entry *entry, int64_t *out_due_utc) {
    rules_post_req request = {.event_start_utc = entry->event_start_utc, .approved_utc = plan->now_utc,
                              .channel = entry->channel};
    rules_schedule_answer answer;
    memcpy(request.event_id, entry->event_id, EDITORIAL_ID_BYTES);
    rules_schedule_post(plan->room, &request, &answer);
    if (answer.allowed == 1u) {
        *out_due_utc = answer.due_utc;
        return true;
    }
    return next_free_time(plan, entry, out_due_utc);
}

static bool waited_for_deadline(const week_batch_plan *plan, const posts_entry *entry) {
    int64_t approved_utc = 0;
    if (plan->at_deadline == 0u || plan->now_utc - plan->deadline_utc > WEEK_BATCH_LATE_MAX_S) {
        return false;
    }
    return week_batch_time_utc(week_batch_effective_approved_us(plan->scan->override, entry, INT64_MIN),
                               &approved_utc) && approved_utc < plan->deadline_utc;
}

bool week_batch_plan_due(week_batch_plan *plan, const posts_entry *entry, int64_t *out_due_utc) {
    if (plan->is_open == 0u || entry->event_start_utc <= plan->now_utc) {
        return false;
    }
    if (waited_for_deadline(plan, entry)) {
        if (!day_is_free(plan, rules_local_day(&plan->room->zone, plan->now_utc))) {
            return false;
        }
        *out_due_utc = plan->now_utc;
    } else if (!rhythm_time(plan, entry, out_due_utc)) {
        return false;
    }
    return book_time(plan, entry, *out_due_utc);
}
