#include <string.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"
#include "systems/posting/editorial/schedule/src/schedule_internal.h"

enum {
    SCHEDULE_DAYS_SECONDS = 86400,
    SCHEDULE_DAYS_EDGE_SECONDS = 172800,
    SCHEDULE_DAYS_BEFORE_SPAN = 2,
    SCHEDULE_DAYS_TO_SPAN_END = 3,
    SCHEDULE_DAYS_OF_WEEK = 7
};

static bool same_id(const uint8_t left[EDITORIAL_ID_BYTES], const uint8_t right[EDITORIAL_ID_BYTES]) {
    return memcmp(left, right, EDITORIAL_ID_BYTES) == 0;
}

static bool day_in_span(const rules_state *room, const schedule_choice_span *span, int64_t due_utc) {
    int32_t day = rules_local_day(&room->zone, due_utc);
    return day >= span->first_day && day <= span->last_day;
}

static bool utc_day_may_be_in_span(const rules_state *room, const schedule_choice_span *span, int64_t due_utc) {
    const int64_t lower = ((int64_t)span->first_day - SCHEDULE_DAYS_BEFORE_SPAN) * SCHEDULE_DAYS_SECONDS;
    const int64_t upper = ((int64_t)span->last_day + SCHEDULE_DAYS_TO_SPAN_END) * SCHEDULE_DAYS_SECONDS;
    if (span->first_day == INT32_MIN || span->last_day == INT32_MAX ||
        due_utc < INT64_MIN + SCHEDULE_DAYS_EDGE_SECONDS || due_utc > INT64_MAX - SCHEDULE_DAYS_EDGE_SECONDS) {
        return day_in_span(room, span, due_utc);
    }
    if (due_utc < lower || due_utc >= upper) return false;
    return day_in_span(room, span, due_utc);
}

static bool book_slot(rules_state *room, const uint8_t slot_id[EDITORIAL_ID_BYTES], uint8_t channel, int64_t due_utc) {
    rules_slot_set slot = {.due_utc = due_utc, .channel = channel};
    memcpy(slot.event_id, slot_id, EDITORIAL_ID_BYTES);
    return rules_apply_slot_set(room, &slot) == RULES_OK;
}

static bool post_is_missed(const schedule_choice_facts *facts, const posts_entry *entry) {
    const schedule_entry *plan = schedule_find(facts->schedule, entry->post_id);
    return plan != NULL && plan->revision == entry->revision && plan->missed != 0;
}

static bool post_counts(const schedule_choice_facts *facts, const posts_entry *entry, const posts_entry *own) {
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE || same_id(entry->post_id, own->post_id)) {
        return false;
    }
    if (entry->channel != own->channel && !same_id(entry->event_id, own->event_id)) {
        return false;
    }
    return !post_is_missed(facts, entry);
}

static bool book_post(rules_state *room, const posts_entry *entry, const posts_entry *own) {
    uint8_t slot_id[EDITORIAL_ID_BYTES];
    if (entry->channel != own->channel) {
        return book_slot(room, entry->event_id, entry->channel, entry->due_utc);
    }
    if (!publications_key(entry->post_id, entry->revision, entry->channel, slot_id)) {
        return false;
    }
    (void)rules_apply_slot_remove(room, entry->event_id, entry->channel);
    return book_slot(room, slot_id, entry->channel, entry->due_utc);
}

static bool book_posts(const schedule_choice_facts *facts, const posts_entry *own, const schedule_choice_span *span) {
    uint32_t count = facts->posts->count > POSTS_CAP ? POSTS_CAP : facts->posts->count;
    for (uint32_t index = 0; index < count; index++) {
        const posts_entry *entry = &facts->posts->entries[index];
        if (!utc_day_may_be_in_span(facts->room, span, entry->due_utc) || !post_counts(facts, entry, own)) {
            continue;
        }
        if (!book_post(facts->room, entry, own)) {
            return false;
        }
    }
    return true;
}

static bool book_sent(const schedule_choice_facts *facts, const posts_entry *own, const schedule_choice_span *span) {
    uint32_t count = publications_count(facts->pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(facts->pubs, index);
        if (record == NULL || record->channel != own->channel || record->state == EDITORIAL_PUB_FAILED_STATE) {
            continue;
        }
        if (utc_day_may_be_in_span(facts->room, span, record->due_utc) &&
            !book_slot(facts->room, record->pub_id, record->channel, record->due_utc)) {
            return false;
        }
    }
    return true;
}

bool schedule_choice_book_days(const schedule_choice_facts *facts, const posts_entry *entry, const schedule_choice_span *span) {
    *facts->room = *facts->rules;
    (void)rules_apply_slot_remove(facts->room, entry->event_id, entry->channel);
    return book_sent(facts, entry, span) && book_posts(facts, entry, span);
}

uint8_t schedule_choice_day_refusal(const rules_state *room, uint8_t channel, int32_t local_day) {
    const rules_cadence_set *rhythm = rules_channel_of(room, channel);
    if (rules_quiet_date_has(room, local_day)) {
        return POSTING_WHEN_QUIET_DAY;
    }
    if (rhythm == NULL) {
        return POSTING_WHEN_OK;
    }
    if (((rhythm->quiet_weekdays >> rules_weekday(local_day)) & 1u) != 0) {
        return POSTING_WHEN_QUIET_DAY;
    }
    if (rules_day_post_count(room, channel, local_day) >= rhythm->max_per_day) {
        return POSTING_WHEN_DAY_FULL;
    }
    return POSTING_WHEN_OK;
}

static bool quiet_all_weekdays(const rules_state *rules, uint8_t channel) {
    const rules_cadence_set *rhythm = rules_channel_of(rules, channel);
    return rhythm != NULL && (rhythm->quiet_weekdays & RULES_WEEKDAYS_MASK) == RULES_WEEKDAYS_MASK;
}

static bool quiet_span_is_all_quiet(const rules_state *rules, uint8_t channel, int32_t first_day, int32_t last_day) {
    const int64_t span = (int64_t)last_day - (int64_t)first_day;
    if (span < 0) return false;
    if (span >= (int64_t)(RULES_QUIET_DATES_MAX + SCHEDULE_DAYS_OF_WEEK)) return quiet_all_weekdays(rules, channel);
    for (int32_t day = first_day; day <= last_day; day++) {
        if (schedule_choice_day_refusal(rules, channel, day) != POSTING_WHEN_QUIET_DAY) return false;
    }
    return true;
}

bool schedule_choice_all_days_quiet(const rules_state *rules, const posting_content_state *content, const posts_entry *entry,
                                    int64_t now_utc) {
    if (rules == NULL || rules->zone_set == 0u) return false;
    if (posting_phase_never_starts(entry->event_id)) return quiet_all_weekdays(rules, entry->channel);
    const posting_content_event *event = posting_lines_event(content, entry->event_id);
    const int64_t start_utc = event != NULL && event->has_core != 0 ? event->start_utc : entry->event_start_utc;
    if (start_utc <= now_utc) return false;
    return quiet_span_is_all_quiet(rules, entry->channel, rules_local_day(&rules->zone, now_utc),
                                   rules_local_day(&rules->zone, start_utc));
}

static bool day_works(const rules_state *room, const schedule_choice_span *span, const schedule_choice_clock *wish,
                      int64_t *out_utc) {
    rules_local_time local = {.hour = wish->hour, .minute = wish->minute};
    rules_utc_match match;
    int32_t year = 0;
    if (wish->day < span->first_day || wish->day > span->last_day ||
        !rules_ymd_from_day(wish->day, &year, &local.month, &local.day) || year < 0 || year > UINT16_MAX) {
        return false;
    }
    memcpy(&local.year, &year, sizeof local.year);
    if (rules_local_to_utc(&room->zone, &local, &match) != RULES_TIME_UNIQUE || match.utc < span->now_utc ||
        match.utc > span->start_utc) {
        return false;
    }
    *out_utc = match.utc;
    return schedule_choice_day_refusal(room, span->channel, wish->day) == POSTING_WHEN_OK;
}

static int32_t clamp_day(const schedule_choice_span *span, int32_t day) {
    if (day < span->first_day) {
        return span->first_day;
    }
    return day > span->last_day ? span->last_day : day;
}

static schedule_choice_clock usual_clock(const rules_state *room, const schedule_choice_span *span,
                                          const schedule_choice_clock *wish) {
    const rules_cadence_set *rhythm = rules_channel_of(room, span->channel);
    schedule_choice_clock usual = {.day = clamp_day(span, wish->day), .hour = wish->hour, .minute = wish->minute};
    if (rhythm != NULL) {
        usual.hour = rhythm->pref_hour;
        usual.minute = rhythm->pref_minute;
    }
    return usual;
}

bool schedule_choice_nearest(const rules_state *room, const schedule_choice_span *span,
                              const schedule_choice_clock *wish, int64_t *out_utc) {
    schedule_choice_clock usual = usual_clock(room, span, wish);
    if (span->last_day < span->first_day) {
        return false;
    }
    for (int32_t step = 0; step <= RULES_DAYS_SEARCH_MAX; step++) {
        schedule_choice_clock later = usual;
        schedule_choice_clock earlier = usual;
        later.day += step;
        earlier.day -= step;
        if (day_works(room, span, &later, out_utc) || day_works(room, span, &earlier, out_utc)) {
            return true;
        }
    }
    return false;
}

uint64_t schedule_planned_at(const schedule_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = schedule_find_post_slot(state, post_id);
    return slot == SCHEDULE_NO_SLOT ? UINT64_MAX : state->planned_at[slot];
}

bool schedule_day_turned_quiet(const schedule_state *state, const rules_state *rules, const schedule_entry *entry, int64_t at_utc) {
    const uint32_t slot = entry == NULL ? SCHEDULE_NO_SLOT : schedule_find_post_slot(state, entry->post_id);
    if (rules == NULL || slot == SCHEDULE_NO_SLOT) return false;
    return rules_quiet_at(rules, entry->channel, rules_local_day(&rules->zone, at_utc)) > state->planned_at[slot];
}
