#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_when.h"

enum { MICROS_PER_SECOND = 1000000 };

static posting_ask_when_span span_of(const posting_ask_when_facts *facts, const posts_entry *entry, int64_t now_utc) {
    return (posting_ask_when_span){.now_utc = now_utc,
                                   .start_utc = entry->event_start_utc,
                                   .first_day = rules_local_day(&facts->rules->zone, now_utc),
                                   .last_day = rules_local_day(&facts->rules->zone, entry->event_start_utc),
                                   .channel = entry->channel};
}

static uint8_t time_refusal(const rules_state *room, const posting_ask_when_span *span, int64_t due_utc) {
    if (due_utc < span->now_utc) {
        return POSTING_WHEN_PAST;
    }
    if (due_utc > span->start_utc) {
        return POSTING_WHEN_AFTER_START;
    }
    return posting_ask_when_day_refusal(room, span->channel, rules_local_day(&room->zone, due_utc));
}

static uint8_t choose_rhythm(const rules_state *room, const posts_entry *entry, posting_when_answer *answer) {
    rules_post_req request = {.event_start_utc = entry->event_start_utc, .approved_utc = answer->now_utc,
                              .channel = entry->channel};
    rules_schedule_answer chosen;
    if (rules_channel_of(room, entry->channel) == NULL) {
        return POSTING_WHEN_NO_RHYTHM;
    }
    if (answer->now_utc > entry->event_start_utc) {
        return POSTING_WHEN_AFTER_START;
    }
    memcpy(request.event_id, entry->event_id, EDITORIAL_ID_BYTES);
    rules_schedule_post(room, &request, &chosen);
    if (chosen.allowed != 1u) {
        return POSTING_WHEN_NO_TIME_LEFT;
    }
    answer->due.utc = chosen.due_utc;
    return POSTING_WHEN_OK;
}

static uint8_t clock_change_refusal(const rules_state *room, const posting_ask_when_span *span, uint8_t kind,
                                    const posting_when_answer *answer) {
    uint8_t first = time_refusal(room, span, answer->due.utc);
    uint8_t second = time_refusal(room, span, answer->other.utc);
    if (first != POSTING_WHEN_OK && first == second) {
        return first;
    }
    return kind == RULES_TIME_NONEXISTENT ? POSTING_WHEN_SKIPPED_HOUR : POSTING_WHEN_DOUBLE_HOUR;
}

static uint8_t choose_local(const rules_state *room, const posting_ask_when_span *span, const rules_local_time *local,
                            posting_when_answer *answer) {
    rules_utc_match match;
    uint8_t kind = rules_local_to_utc(&room->zone, local, &match);
    if (kind == RULES_TIME_INVALID) {
        return POSTING_WHEN_BAD_TEXT;
    }
    answer->due.utc = match.utc;
    answer->other.utc = match.alt_utc;
    if (kind != RULES_TIME_UNIQUE) {
        if (answer->other.utc < answer->due.utc) {
            answer->due.utc = match.alt_utc;
            answer->other.utc = match.utc;
        }
        return clock_change_refusal(room, span, kind, answer);
    }
    return time_refusal(room, span, answer->due.utc);
}

static void note_day(const rules_state *room, uint8_t channel, posting_when_answer *answer) {
    const rules_cadence_set *rhythm = rules_channel_of(room, channel);
    int32_t day = rules_local_day(&room->zone, answer->due.utc);
    if (answer->outcome != POSTING_WHEN_DAY_FULL || rhythm == NULL) {
        return;
    }
    answer->day_limit = rhythm->max_per_day;
    answer->day_posts = rules_day_post_count(room, channel, day);
}

static void note_ways_out(const rules_state *room, const posting_ask_when_span *span, const rules_local_time *local,
                          posting_when_answer *answer) {
    posting_ask_when_clock wish = {.day = local->local_day, .hour = local->hour, .minute = local->minute};
    answer->now_works = time_refusal(room, span, span->now_utc) == POSTING_WHEN_OK ? 1u : 0u;
    if (answer->outcome == POSTING_WHEN_BAD_TEXT || answer->outcome == POSTING_WHEN_NO_RHYTHM) {
        return;
    }
    answer->has_next = posting_ask_when_nearest(room, span, &wish, &answer->next.utc) ? 1u : 0u;
}

static uint8_t choose_form(const posting_ask_when_facts *facts, const posting_ask_when_wish *ask,
                           const rules_local_time *local, posting_when_answer *answer) {
    posting_ask_when_span span = span_of(facts, ask->entry, answer->now_utc);
    if (ask->form == POSTING_WHEN_FORM_RHYTHM) {
        return choose_rhythm(facts->room, ask->entry, answer);
    }
    if (ask->form == POSTING_WHEN_FORM_LOCAL) {
        return choose_local(facts->room, &span, local, answer);
    }
    answer->due.utc = answer->now_utc;
    return time_refusal(facts->room, &span, answer->due.utc);
}

static bool read_local(core_str_t text, rules_local_time *local) {
    posting_when_moment moment;
    if (!posting_when_read(text, &moment)) {
        return false;
    }
    *local = (rules_local_time){.year = moment.year, .month = moment.month, .day = moment.day, .hour = moment.hour,
                                .minute = moment.minute};
    return rules_day_from_ymd((int32_t)moment.year, moment.month, moment.day, &local->local_day);
}

static uint8_t read_clocks(const posting_ask_when_facts *facts, const posting_ask_when_wish *ask, rules_local_time *local,
                           posting_when_answer *answer) {
    if (ask->form == POSTING_WHEN_FORM_LOCAL && !read_local(ask->local, local)) {
        return POSTING_WHEN_BAD_TEXT;
    }
    if (facts->rules->zone_set != 1u || !rules_zone_valid(&facts->rules->zone)) {
        return POSTING_WHEN_NO_ZONE;
    }
    if (ask->now_us < 0) {
        return POSTING_WHEN_NO_CLOCK;
    }
    answer->now_utc = ask->now_us / MICROS_PER_SECOND;
    if (ask->form != POSTING_WHEN_FORM_LOCAL && !rules_utc_to_local(&facts->rules->zone, answer->now_utc, local)) {
        return POSTING_WHEN_NO_CLOCK;
    }
    return POSTING_WHEN_OK;
}

posting_when_moment posting_ask_when_moment(const rules_state *rules, int64_t utc) {
    rules_local_time local;
    if (rules->zone_set != 1u || !rules_utc_to_local(&rules->zone, utc, &local)) {
        return (posting_when_moment){.utc = utc};
    }
    return (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day,
                                 .hour = local.hour, .minute = local.minute, .weekday = local.weekday, .is_local = 1u};
}

static void choose_on_days(const posting_ask_when_facts *facts, const posting_ask_when_wish *ask,
                           const rules_local_time *local, posting_when_answer *answer) {
    posting_ask_when_span span = span_of(facts, ask->entry, answer->now_utc);
    if (!posting_ask_when_book_days(facts, ask->entry, &span)) {
        answer->outcome = POSTING_WHEN_TOO_MANY;
        return;
    }
    answer->outcome = choose_form(facts, ask, local, answer);
    if (answer->outcome != POSTING_WHEN_OK) {
        note_day(facts->room, ask->entry->channel, answer);
        note_ways_out(facts->room, &span, local, answer);
    }
}

void posting_ask_when_choose(const posting_ask_when_facts *facts, const posting_ask_when_wish *ask,
                             posting_when_answer *answer) {
    rules_local_time local = {0};
    memset(answer, 0, sizeof *answer);
    answer->form = ask->form;
    answer->start.utc = ask->entry->event_start_utc;
    answer->outcome = read_clocks(facts, ask, &local, answer);
    if (answer->outcome == POSTING_WHEN_OK) {
        choose_on_days(facts, ask, &local, answer);
    }
    answer->due = posting_ask_when_moment(facts->rules, answer->due.utc);
    answer->other = posting_ask_when_moment(facts->rules, answer->other.utc);
    answer->start = posting_ask_when_moment(facts->rules, answer->start.utc);
    answer->next = posting_ask_when_moment(facts->rules, answer->next.utc);
}
