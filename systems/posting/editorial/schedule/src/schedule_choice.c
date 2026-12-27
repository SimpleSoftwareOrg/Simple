#include <string.h>

#include "systems/posting/editorial/schedule/schedule_choice.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

enum { MICROS_PER_SECOND = 1000000 };

static int32_t later_day(int32_t left, int32_t right) { return left > right ? left : right; }

static schedule_choice_span span_of(const schedule_choice_facts *facts, const posts_entry *entry, int64_t now_utc,
                                    const rules_local_time *local) {
    schedule_choice_span span = {.now_utc = now_utc,
                                 .start_utc = entry->event_start_utc,
                                 .first_day = rules_local_day(&facts->rules->zone, now_utc),
                                 .last_day = rules_local_day(&facts->rules->zone, entry->event_start_utc),
                                 .channel = entry->channel};
    if (posting_phase_never_starts(entry->event_id)) {
        span.start_utc = INT64_MAX;
        span.last_day = later_day(span.last_day, later_day(span.first_day + RULES_DAYS_SEARCH_MAX, local->local_day));
    }
    return span;
}

static uint8_t time_refusal(const rules_state *room, const schedule_choice_span *span, int64_t due_utc) {
    if (due_utc < span->now_utc) {
        return POSTING_WHEN_PAST;
    }
    if (due_utc > span->start_utc) {
        return POSTING_WHEN_AFTER_START;
    }
    return schedule_choice_day_refusal(room, span->channel, rules_local_day(&room->zone, due_utc));
}

bool schedule_choice_only_quiet(const rules_state *room, const posts_entry *entry, int64_t now_utc) {
    int32_t day;
    int32_t last;
    if (room == NULL || room->zone_set == 0u || entry->event_start_utc < now_utc ||
        posting_phase_never_starts(entry->event_id)) return false;
    day = rules_local_day(&room->zone, now_utc);
    last = rules_local_day(&room->zone, entry->event_start_utc);
    if (last - day > RULES_DAYS_SEARCH_MAX) return false;
    while (day <= last && schedule_choice_day_refusal(room, entry->channel, day) == POSTING_WHEN_QUIET_DAY) day += 1;
    return day > last;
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

static uint8_t clock_change_refusal(const rules_state *room, const schedule_choice_span *span, uint8_t kind,
                                    const posting_when_answer *answer) {
    uint8_t first = time_refusal(room, span, answer->due.utc);
    uint8_t second = time_refusal(room, span, answer->other.utc);
    if (first != POSTING_WHEN_OK && first == second) {
        return first;
    }
    return kind == RULES_TIME_NONEXISTENT ? POSTING_WHEN_SKIPPED_HOUR : POSTING_WHEN_DOUBLE_HOUR;
}

static uint8_t choose_local(const rules_state *room, const schedule_choice_span *span, const rules_local_time *local,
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

static void note_ways_out(const rules_state *room, const schedule_choice_span *span, const rules_local_time *local,
                          posting_when_answer *answer) {
    schedule_choice_clock wish = {.day = local->local_day, .hour = local->hour, .minute = local->minute};
    answer->now_works = time_refusal(room, span, span->now_utc) == POSTING_WHEN_OK ? 1u : 0u;
    if (answer->outcome == POSTING_WHEN_BAD_TEXT || answer->outcome == POSTING_WHEN_NO_RHYTHM) {
        return;
    }
    answer->has_next = schedule_choice_nearest(room, span, &wish, &answer->next.utc) ? 1u : 0u;
}

static uint8_t choose_form(const schedule_choice_facts *facts, const schedule_choice_wish *ask,
                           const rules_local_time *local, posting_when_answer *answer) {
    schedule_choice_span span = span_of(facts, ask->entry, answer->now_utc, local);
    if (ask->form == POSTING_WHEN_FORM_RHYTHM) {
        return choose_rhythm(facts->room, ask->entry, answer);
    }
    if (ask->form == POSTING_WHEN_FORM_LOCAL) {
        return choose_local(facts->room, &span, local, answer);
    }
    if (ask->form == POSTING_WHEN_FORM_UTC) return POSTING_WHEN_AFTER_START;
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

static uint8_t read_clocks(const schedule_choice_facts *facts, const schedule_choice_wish *ask, rules_local_time *local,
                           posting_when_answer *answer) {
    int64_t shown_utc = 0;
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
    shown_utc = ask->form == POSTING_WHEN_FORM_UTC ? ask->due_utc : answer->now_utc;
    if (ask->form != POSTING_WHEN_FORM_LOCAL && !rules_utc_to_local(&facts->rules->zone, shown_utc, local)) {
        return POSTING_WHEN_NO_CLOCK;
    }
    return POSTING_WHEN_OK;
}

posting_when_moment schedule_choice_day(int32_t local_day) {
    posting_when_moment moment = {.weekday = rules_weekday(local_day), .is_local = 1u};
    int32_t year = 0;
    if (local_day <= 0 || local_day > EDITORIAL_RULE_DAY_MAX || !rules_ymd_from_day(local_day, &year, &moment.month, &moment.day)) {
        return (posting_when_moment){0};
    }
    memcpy(&moment.year, &year, sizeof moment.year);
    return moment;
}

posting_when_moment schedule_choice_moment(const rules_state *rules, int64_t utc) {
    rules_local_time local;
    if (rules->zone_set != 1u || !rules_utc_to_local(&rules->zone, utc, &local)) {
        return (posting_when_moment){.utc = utc};
    }
    return (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day,
                                 .hour = local.hour, .minute = local.minute, .weekday = local.weekday, .is_local = 1u};
}

static void choose_on_days(const schedule_choice_facts *facts, const schedule_choice_wish *ask,
                           const rules_local_time *local, posting_when_answer *answer) {
    schedule_choice_span span = span_of(facts, ask->entry, answer->now_utc, local);
    if (!schedule_choice_book_days(facts, ask->entry, &span)) {
        answer->outcome = POSTING_WHEN_TOO_MANY;
        return;
    }
    answer->outcome = choose_form(facts, ask, local, answer);
    if (answer->outcome != POSTING_WHEN_OK) {
        note_day(facts->room, ask->entry->channel, answer);
        note_ways_out(facts->room, &span, local, answer);
    }
}

static int64_t start_to_keep(const schedule_choice_wish *ask) {
    const bool has_no_end = ask->form != POSTING_WHEN_FORM_RHYTHM && posting_phase_never_starts(ask->entry->event_id);
    return has_no_end ? INT64_MAX : ask->entry->event_start_utc;
}

void schedule_choice_make(const schedule_choice_facts *facts, const schedule_choice_wish *ask,
                             posting_when_answer *answer) {
    rules_local_time local = {0};
    memset(answer, 0, sizeof *answer);
    answer->form = ask->form;
    answer->start.utc = start_to_keep(ask);
    answer->outcome = read_clocks(facts, ask, &local, answer);
    if (answer->outcome == POSTING_WHEN_OK) {
        choose_on_days(facts, ask, &local, answer);
    }
    answer->due = schedule_choice_moment(facts->rules, answer->due.utc);
    answer->other = schedule_choice_moment(facts->rules, answer->other.utc);
    answer->start = schedule_choice_moment(facts->rules, answer->start.utc);
    answer->next = schedule_choice_moment(facts->rules, answer->next.utc);
}

bool schedule_choice_refuses_utc(const schedule_choice_facts *facts, const schedule_choice_wish *ask,
                                 posting_when_answer *answer) {
    const posts_entry *entry = ask->entry;
    int64_t now_utc = ask->now_us / MICROS_PER_SECOND;
    if (posting_phase_never_starts(entry->event_id)) return false;
    if (ask->due_utc <= entry->event_start_utc && now_utc <= entry->event_start_utc) return false;
    schedule_choice_make(facts, ask, answer);
    answer->due = schedule_choice_moment(facts->rules, ask->due_utc);
    answer->now_utc = now_utc;
    answer->outcome = POSTING_WHEN_AFTER_START;
    return true;
}
