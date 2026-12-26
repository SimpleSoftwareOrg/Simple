#include "apps/club/face/lead/src/lead_internal.h"

#include <string.h>

typedef struct lead_shift_parts {
    core_str_t place;
    core_str_t from;
    core_str_t until;
    uint8_t state;
    uint8_t reserved[7];
} lead_shift_parts;

static void lead_write_clear(lead_words *words, lead_result result) {
    memset(words, 0, sizeof(*words));
    words->event = LEAD_NO_EVENT;
    words->result = result;
}

static bool lead_write_all_utf8(const lead_facts *facts) {
    for (uint32_t index = 0; index < facts->count; index++) {
        if (!lead_text_valid_utf8(facts->events[index].name)) return false;
        if (!lead_text_valid_utf8(facts->events[index].from)) return false;
        if (!lead_text_valid_utf8(facts->events[index].until)) return false;
    }
    if (!lead_text_valid_utf8(facts->shift.place) || !lead_text_valid_utf8(facts->shift.from)) return false;
    if (!lead_text_valid_utf8(facts->shift.until)) return false;
    return lead_text_valid_utf8(facts->next.name) && lead_text_valid_utf8(facts->next.day_words);
}

static lead_result lead_write_validate(const lead_facts *facts) {
    if (facts->count > LEAD_EVENTS_MAX) return LEAD_ERR_EVENTS;
    if (facts->shift.event != LEAD_NO_EVENT && facts->shift.event >= facts->count) return LEAD_ERR_SHIFT_EVENT;
    return lead_write_all_utf8(facts) ? LEAD_DONE : LEAD_ERR_UTF8;
}

static uint8_t lead_write_norm_state(uint8_t state) {
    return (state >= LEAD_SHIFT_NONE && state <= LEAD_SHIFT_OVER) ? state : LEAD_SHIFT_UNKNOWN;
}

static bool lead_write_has_shift(uint8_t state) {
    return state == LEAD_SHIFT_BEFORE || state == LEAD_SHIFT_RUNNING || state == LEAD_SHIFT_OVER;
}

static bool lead_write_is_running(const lead_event *event) {
    return event->is_running && !event->is_over;
}

static uint8_t lead_write_pick_running(const lead_facts *facts) {
    uint8_t first = LEAD_NO_EVENT;
    for (uint8_t index = 0; index < facts->count && index < LEAD_EVENTS_MAX; index++) {
        if (!lead_write_is_running(&facts->events[index])) continue;
        if (facts->shift.event == index) return index;
        if (first == LEAD_NO_EVENT) first = index;
    }
    return first;
}

static uint8_t lead_write_pick_leading(const lead_facts *facts) {
    uint8_t running = lead_write_pick_running(facts);
    if (running != LEAD_NO_EVENT) return running;
    for (uint8_t index = 0; index < facts->count && index < LEAD_EVENTS_MAX; index++) {
        if (!facts->events[index].is_running && !facts->events[index].is_over) return index;
    }
    return LEAD_NO_EVENT;
}

static void lead_write_more_suffix(const lead_facts *facts, uint8_t leading, core_buf_t *target) {
    uint64_t more = (uint64_t)facts->events_left;
    for (uint32_t index = 0; index < facts->count; index++) {
        if (index != leading && !facts->events[index].is_over) more += 1u;
    }
    if (more == 0) return;
    if (more == 1u) {
        core_buf_put_str(target, core_str_from_cstr(" One more event tonight."));
        return;
    }
    core_buf_put_char(target, ' ');
    core_buf_put_u64(target, more);
    core_buf_put_str(target, core_str_from_cstr(" more events tonight."));
}

static bool lead_write_span(core_buf_t *target, core_str_t from, core_str_t until, bool plain_both) {
    if (from.len > 0 && until.len > 0) {
        core_buf_put_str(target, core_str_from_cstr(plain_both ? "" : ", "));
        core_buf_put_str(target, from);
        core_buf_put_str(target, core_str_from_cstr(" to "));
        core_buf_put_str(target, until);
        return true;
    }
    if (from.len > 0) {
        core_buf_put_str(target, core_str_from_cstr(plain_both ? "from " : " from "));
        core_buf_put_str(target, from);
        return true;
    }
    if (until.len > 0) {
        core_buf_put_str(target, core_str_from_cstr(plain_both ? "until " : " until "));
        core_buf_put_str(target, until);
        return true;
    }
    return false;
}

static void lead_write_first_event(const lead_facts *facts, uint8_t leading, lead_words *words) {
    char from_buf[LEAD_TIME_BYTES];
    char until_buf[LEAD_TIME_BYTES];
    core_buf_t target;
    core_str_t from = lead_text_clean_into(facts->events[leading].from, from_buf, sizeof from_buf);
    core_str_t until = lead_text_clean_into(facts->events[leading].until, until_buf, sizeof until_buf);
    if (!core_buf_init(&target, words->first, sizeof words->first)) return;
    if (lead_write_is_running(&facts->events[leading])) {
        core_buf_put_str(&target, core_str_from_cstr("Open"));
        if (!lead_write_span(&target, (core_str_t){NULL, 0}, until, false)) {
            core_buf_put_str(&target, core_str_from_cstr(" now"));
        }
    } else {
        core_buf_put_str(&target, core_str_from_cstr("Tonight"));
        (void)lead_write_span(&target, from, until, false);
    }
    core_buf_put_char(&target, '.');
    lead_write_more_suffix(facts, leading, &target);
}

static void lead_write_first_empty(const lead_facts *facts, lead_words *words) {
    core_buf_t target;
    const char *text = "The events of tonight are over.";
    if (!core_buf_init(&target, words->first, sizeof words->first)) return;
    if (facts->count == 0) text = "No event tonight.";
    else if (facts->count == 1u) text = "The event of tonight is over.";
    core_buf_put_str(&target, core_str_from_cstr(text));
}

static bool lead_write_shift_times(core_buf_t *target, const lead_shift_parts *parts) {
    core_str_t from = parts->state == LEAD_SHIFT_RUNNING ? (core_str_t){NULL, 0} : parts->from;
    return lead_write_span(target, from, parts->until, true);
}

static void lead_write_other_event(core_buf_t *target, core_str_t other_name) {
    size_t mark = core_buf_len(target);
    size_t after_prefix = 0;
    if (other_name.len == 0 || mark + 10u >= LEAD_LINE_BYTES) return;
    core_buf_put_str(target, core_str_from_cstr(", at "));
    after_prefix = core_buf_len(target);
    if (after_prefix >= LEAD_LINE_BYTES - 2u) {
        core_buf_truncate(target, mark);
        return;
    }
    lead_text_put_clean(target, other_name, (LEAD_LINE_BYTES - 2u) - after_prefix);
    if (core_buf_len(target) == after_prefix) core_buf_truncate(target, mark);
}

static void lead_write_shift_body(core_buf_t *target, const lead_shift_parts *parts, core_str_t other_name) {
    size_t mark = 0;
    if (parts->place.len > 0) {
        core_buf_put_str(target, core_str_from_cstr("You: "));
        core_buf_put_str(target, parts->place);
        mark = core_buf_len(target);
        core_buf_put_str(target, core_str_from_cstr(", "));
        if (!lead_write_shift_times(target, parts)) core_buf_truncate(target, mark);
    } else {
        core_buf_put_str(target, core_str_from_cstr("You work "));
        if (!lead_write_shift_times(target, parts)) core_buf_put_str(target, core_str_from_cstr("tonight"));
    }
    lead_write_other_event(target, other_name);
    core_buf_put_char(target, '.');
}

static bool lead_write_shift_fixed(core_buf_t *target, uint8_t state) {
    if (state == LEAD_SHIFT_OVER) {
        core_buf_put_str(target, core_str_from_cstr("Your shift is over."));
        return true;
    }
    if (state == LEAD_SHIFT_NONE) {
        core_buf_put_str(target, core_str_from_cstr("You do not work tonight."));
        return true;
    }
    return state == LEAD_SHIFT_UNKNOWN;
}

static void lead_write_shift_text(const lead_facts *facts, uint8_t leading, lead_words *words) {
    char place_buf[LEAD_PLACE_BYTES];
    char from_buf[LEAD_TIME_BYTES];
    char until_buf[LEAD_TIME_BYTES];
    core_buf_t target;
    lead_shift_parts parts = {.state = lead_write_norm_state(facts->shift.state)};
    core_str_t other = {NULL, 0};
    if (!core_buf_init(&target, words->second, sizeof words->second)) return;
    if (lead_write_shift_fixed(&target, parts.state)) return;
    parts.place = lead_text_clean_into(facts->shift.place, place_buf, sizeof place_buf);
    parts.from = lead_text_clean_into(facts->shift.from, from_buf, sizeof from_buf);
    parts.until = lead_text_clean_into(facts->shift.until, until_buf, sizeof until_buf);
    if (facts->events_known && facts->shift.event != LEAD_NO_EVENT && facts->shift.event != leading) {
        other = facts->events[facts->shift.event].name;
    }
    lead_write_shift_body(&target, &parts, other);
}

static void lead_write_next_text(const lead_facts *facts, lead_words *words) {
    char day_buf[LEAD_DAY_BYTES];
    core_buf_t target;
    core_str_t day = lead_text_clean_into(facts->next.day_words, day_buf, sizeof day_buf);
    size_t after_prefix = 0;
    if (!core_buf_init(&target, words->second, sizeof words->second)) return;
    core_buf_put_str(&target, core_str_from_cstr("Next: "));
    after_prefix = core_buf_len(&target);
    lead_text_put_clean(&target, facts->next.name, (LEAD_LINE_BYTES - 2u) - after_prefix - (day.len > 0 ? day.len + 2u : 0u));
    if (core_buf_len(&target) > after_prefix && day.len > 0) {
        core_buf_put_str(&target, core_str_from_cstr(", "));
        core_buf_put_str(&target, day);
    } else if (day.len > 0) {
        core_buf_put_str(&target, day);
    } else if (core_buf_len(&target) == after_prefix) {
        core_buf_truncate(&target, 0);
        return;
    }
    core_buf_put_char(&target, '.');
}

static void lead_write_known(const lead_facts *facts, lead_words *words) {
    core_buf_t target;
    uint8_t leading = lead_write_pick_leading(facts);
    uint8_t state = lead_write_norm_state(facts->shift.state);
    words->event = leading;
    if (leading != LEAD_NO_EVENT) {
        if (core_buf_init(&target, words->name, sizeof words->name)) {
            lead_text_put_clean(&target, facts->events[leading].name, LEAD_NAME_BYTES - 1u);
        }
        lead_write_first_event(facts, leading, words);
        lead_write_shift_text(facts, leading, words);
        return;
    }
    lead_write_first_empty(facts, words);
    if (lead_write_has_shift(state)) lead_write_shift_text(facts, leading, words);
    else lead_write_next_text(facts, words);
}

static void lead_write_unknown_calendar(const lead_facts *facts, lead_words *words) {
    core_buf_t target;
    if (core_buf_init(&target, words->first, sizeof words->first)) {
        core_buf_put_str(&target, core_str_from_cstr("The events of tonight could not be read just now."));
    }
    if (lead_write_has_shift(lead_write_norm_state(facts->shift.state))) {
        lead_write_shift_text(facts, LEAD_NO_EVENT, words);
    }
}

lead_result lead_write(const lead_facts *facts, lead_words *words) {
    lead_result result = LEAD_DONE;
    if (words == NULL) return LEAD_ERR_NULL;
    lead_write_clear(words, LEAD_DONE);
    if (facts == NULL) {
        words->result = LEAD_ERR_NULL;
        return LEAD_ERR_NULL;
    }
    result = lead_write_validate(facts);
    if (result != LEAD_DONE) {
        words->result = result;
        return result;
    }
    if (!facts->events_known) lead_write_unknown_calendar(facts, words);
    else lead_write_known(facts, words);
    return LEAD_DONE;
}
