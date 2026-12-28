#include "apps/club/face/lead/src/lead_internal.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"

enum {
    LEAD_ELLIPSIS_BYTES = 3,
    LEAD_UTF8_WINDOW = 4,
    LEAD_EMOJI_BACK = 8,
    LEAD_EMOJI_WINDOW = 16,
    LEAD_ASCII_SPACE = 0x20,
    LEAD_ASCII_DELETE = 0x7F,
    LEAD_LEAD_MASK = 0x7F,
    LEAD_CONT_BITS = 6,
    LEAD_CONT_MASK = 0x3F,
    LEAD_ZWJ_CODE = 0x200D,
    LEAD_VS16_CODE = 0xFE0F,
    LEAD_KEYCAP_CODE = 0x20E3,
    LEAD_SKIN_FIRST = 0x1F3FB,
    LEAD_SKIN_LAST = 0x1F3FF,
    LEAD_FLAG_FIRST = 0x1F1E6,
    LEAD_FLAG_LAST = 0x1F1FF,
    LEAD_TAG_FIRST = 0xE0020,
    LEAD_TAG_LAST = 0xE007F
};

typedef struct lead_range {
    uint32_t first;
    uint32_t last;
} lead_range;

typedef struct lead_clean_state {
    core_buf_t *target;
    size_t start_len;
    size_t cut_len;
    size_t room;
    uint32_t prev_code;
    bool pending_space;
    bool flag_odd;
    bool truncated;
    uint8_t reserved;
} lead_clean_state;

static const char lead_ellipsis[] = "\xE2\x80\xA6";

static const lead_range lead_comb_ranges[] = {
    {0x0300u, 0x036Fu},
    {0x1AB0u, 0x1AFFu},
    {0x1DC0u, 0x1DFFu},
    {0x20D0u, 0x20FFu},
    {0xFE20u, 0xFE2Fu}
};

static size_t lead_read_window(core_str_t text, size_t place, unsigned char window[LEAD_UTF8_WINDOW]) {
    size_t left = text.len - place;
    size_t take = left < LEAD_UTF8_WINDOW ? left : LEAD_UTF8_WINDOW;
    if (take > 0) memcpy(window, text.ptr + place, take);
    return take;
}

static bool lead_valid_utf8(core_str_t text) {
    unsigned char window[LEAD_UTF8_WINDOW];
    size_t place = 0;
    if (text.len == 0) return true;
    if (text.ptr == NULL) return false;
    while (place < text.len) {
        size_t take = lead_read_window(text, place, window);
        size_t step = json_utf8_seq_len(window, take);
        if (step == 0) return false;
        place += step;
    }
    return true;
}

static bool lead_all_utf8(const lead_facts *facts) {
    core_str_t fields[14] = {
        facts->event.name, facts->event.from, facts->event.until,
        facts->event.day_words, facts->shift.place, facts->shift.from,
        facts->shift.until, facts->shift.other, facts->next.name,
        facts->next.day_words, facts->next.from, facts->next.until,
        facts->next.full_day, facts->cancelled_name
    };
    for (size_t index = 0; index < 14u; index++) {
        if (!lead_valid_utf8(fields[index])) return false;
    }
    return true;
}

static bool lead_in_emoji(core_str_t text, size_t place) {
    unsigned char window[LEAD_EMOJI_WINDOW];
    size_t back = place < LEAD_EMOJI_BACK ? place : LEAD_EMOJI_BACK;
    size_t start = place - back;
    size_t left = text.len - start;
    size_t take = left < LEAD_EMOJI_WINDOW ? left : LEAD_EMOJI_WINDOW;
    memcpy(window, text.ptr + start, take);
    return json_utf8_in_emoji(window, take, back);
}

static uint32_t lead_code_point(const unsigned char bytes[LEAD_UTF8_WINDOW], size_t size) {
    uint32_t value = 0;
    if (size == 1) return (uint32_t)bytes[0];
    value = (uint32_t)(bytes[0] & (LEAD_LEAD_MASK >> size));
    for (size_t step = 1; step < size; step++) {
        value = (value << LEAD_CONT_BITS) | (uint32_t)(bytes[step] & LEAD_CONT_MASK);
    }
    return value;
}

static bool lead_is_space(core_str_t text, size_t place, const unsigned char bytes[LEAD_UTF8_WINDOW], size_t size) {
    if (size == 1) return bytes[0] <= LEAD_ASCII_SPACE || bytes[0] == LEAD_ASCII_DELETE;
    return json_utf8_hidden(bytes, size) && !lead_in_emoji(text, place);
}

static bool lead_in_range(uint32_t code, uint32_t first, uint32_t last) {
    return code >= first && code <= last;
}

static bool lead_is_modifier(uint32_t code) {
    size_t count = sizeof lead_comb_ranges / sizeof lead_comb_ranges[0];
    if (code == LEAD_ZWJ_CODE || code == LEAD_VS16_CODE || code == LEAD_KEYCAP_CODE) return true;
    if (lead_in_range(code, LEAD_SKIN_FIRST, LEAD_SKIN_LAST)) return true;
    if (lead_in_range(code, LEAD_TAG_FIRST, LEAD_TAG_LAST)) return true;
    for (size_t index = 0; index < count; index++) {
        if (lead_in_range(code, lead_comb_ranges[index].first, lead_comb_ranges[index].last)) return true;
    }
    return false;
}

static bool lead_joins(const lead_clean_state *state, uint32_t code) {
    if (state->pending_space || state->prev_code == 0) return false;
    if (state->prev_code == LEAD_ZWJ_CODE || lead_is_modifier(code)) return true;
    return state->flag_odd && lead_in_range(code, LEAD_FLAG_FIRST, LEAD_FLAG_LAST);
}

static bool lead_next_flag(const lead_clean_state *state, uint32_t code) {
    if (!lead_in_range(code, LEAD_FLAG_FIRST, LEAD_FLAG_LAST)) return false;
    return state->pending_space || state->prev_code == 0 || !state->flag_odd;
}

static void lead_step_visible(lead_clean_state *state, const unsigned char bytes[LEAD_UTF8_WINDOW], size_t size) {
    uint32_t code = lead_code_point(bytes, size);
    size_t written = core_buf_len(state->target) - state->start_len;
    bool add_space = state->pending_space && written > 0;
    size_t need = size + (add_space ? 1u : 0u);
    size_t limit = state->room >= LEAD_ELLIPSIS_BYTES ? state->room - LEAD_ELLIPSIS_BYTES : 0;
    if (!lead_joins(state, code) && written <= limit) state->cut_len = written;
    if (need > state->room - written) {
        state->truncated = true;
        return;
    }
    if (add_space) core_buf_put_char(state->target, ' ');
    core_buf_put(state->target, bytes, size);
    state->flag_odd = lead_next_flag(state, code);
    state->prev_code = code;
    state->pending_space = false;
}

void lead_put_clean(core_buf_t *target, core_str_t source, size_t room) {
    unsigned char window[LEAD_UTF8_WINDOW];
    lead_clean_state state = {.target = target, .start_len = core_buf_len(target), .room = room};
    size_t place = 0;
    if (room == 0 || source.len == 0) return;
    while (place < source.len && !state.truncated) {
        size_t take = lead_read_window(source, place, window);
        size_t step = json_utf8_seq_len(window, take);
        if (step == 0) break;
        if (lead_is_space(source, place, window, step)) state.pending_space = true;
        else lead_step_visible(&state, window, step);
        place += step;
    }
    if (state.truncated && room >= LEAD_ELLIPSIS_BYTES) {
        core_buf_truncate(target, state.start_len + state.cut_len);
        core_buf_put(target, lead_ellipsis, LEAD_ELLIPSIS_BYTES);
    }
}

core_str_t lead_clean_into(core_str_t source, char *storage, size_t capacity) {
    core_buf_t buffer;
    if (capacity == 0 || !core_buf_init(&buffer, storage, capacity)) return (core_str_t){NULL, 0};
    lead_put_clean(&buffer, source, capacity - 1u);
    return core_buf_str(&buffer);
}

bool lead_prepare(const lead_facts *facts, char room[LEAD_LINE_BYTES], core_buf_t *target) {
    if (room == NULL || !core_buf_init(target, room, LEAD_LINE_BYTES)) return false;
    return facts != NULL && lead_all_utf8(facts);
}

core_str_t lead_finish(core_buf_t *target) {
    return core_buf_len(target) > 0 ? core_buf_str(target) : (core_str_t){NULL, 0};
}

bool lead_has_event(const lead_event *event) {
    return event->name.len > 0 || event->from.len > 0 || event->until.len > 0 || event->is_running;
}

static bool lead_span(core_buf_t *target, core_str_t from, core_str_t until, bool plain) {
    if (from.len > 0 && until.len > 0) {
        core_buf_put_str(target, core_str_from_cstr(plain ? "" : ", "));
        core_buf_put_str(target, from);
        core_buf_put_str(target, core_str_from_cstr(" to "));
        core_buf_put_str(target, until);
    } else if (from.len > 0 || until.len > 0) {
        bool has_from = from.len > 0;
        const char *join = has_from ? (plain ? "from " : " from ") : (plain ? "until " : " until ");
        core_buf_put_str(target, core_str_from_cstr(join));
        core_buf_put_str(target, has_from ? from : until);
    } else {
        return false;
    }
    return true;
}

static void lead_put_other(core_buf_t *target, core_str_t other) {
    size_t mark = core_buf_len(target);
    size_t after_prefix = 0;
    if (other.len == 0 || mark + 10u >= LEAD_LINE_BYTES) return;
    core_buf_put_str(target, core_str_from_cstr(", at "));
    after_prefix = core_buf_len(target);
    if (after_prefix >= LEAD_LINE_BYTES - 2u) {
        core_buf_truncate(target, mark);
        return;
    }
    lead_put_clean(target, other, (LEAD_LINE_BYTES - 2u) - after_prefix);
    if (core_buf_len(target) == after_prefix) core_buf_truncate(target, mark);
}

static void lead_put_shift_body(core_buf_t *target, core_str_t place, core_str_t from, core_str_t until) {
    if (place.len > 0) {
        size_t mark = 0;
        core_buf_put_str(target, core_str_from_cstr("You: "));
        core_buf_put_str(target, place);
        mark = core_buf_len(target);
        core_buf_put_str(target, core_str_from_cstr(", "));
        if (!lead_span(target, from, until, true)) core_buf_truncate(target, mark);
        return;
    }
    core_buf_put_str(target, core_str_from_cstr("You work "));
    if (!lead_span(target, from, until, true)) core_buf_put_str(target, core_str_from_cstr("tonight"));
}

static void lead_put_shift_line(core_buf_t *target, const lead_shift *shift, bool events_known) {
    char place_buf[LEAD_PLACE_BYTES];
    char from_buf[LEAD_TIME_BYTES];
    char until_buf[LEAD_TIME_BYTES];
    core_str_t place = lead_clean_into(shift->place, place_buf, sizeof place_buf);
    core_str_t from = shift->state == LEAD_SHIFT_RUNNING
                          ? (core_str_t){NULL, 0}
                          : lead_clean_into(shift->from, from_buf, sizeof from_buf);
    core_str_t until = lead_clean_into(shift->until, until_buf, sizeof until_buf);
    lead_put_shift_body(target, place, from, until);
    if (events_known) lead_put_other(target, shift->other);
    core_buf_put_char(target, '.');
}

static void lead_put_next_line(core_buf_t *target, const lead_next *next) {
    char day_buf[LEAD_DAY_BYTES];
    core_str_t day = lead_clean_into(next->day_words, day_buf, sizeof day_buf);
    size_t tail = day.len > 0 ? day.len + 2u : 0u;
    size_t start = 0;
    size_t space = 0;
    core_buf_put_str(target, core_str_from_cstr("Next: "));
    start = core_buf_len(target);
    space = LEAD_LINE_BYTES > start + 2u + tail ? LEAD_LINE_BYTES - 2u - start - tail : 0u;
    lead_put_clean(target, next->name, space);
    if (day.len > 0) {
        if (core_buf_len(target) > start) core_buf_put_str(target, core_str_from_cstr(", "));
        core_buf_put_str(target, day);
    } else if (core_buf_len(target) == start) {
        core_buf_truncate(target, 0);
        return;
    }
    core_buf_put_char(target, '.');
}

core_str_t lead_put_name(const lead_facts *facts, char room[LEAD_LINE_BYTES]) {
    core_buf_t target;
    core_str_t name = {NULL, 0};
    if (!lead_prepare(facts, room, &target) || !facts->events_known) return (core_str_t){NULL, 0};
    if (lead_has_event(&facts->event)) name = facts->event.name;
    else if (lead_next_ready(&facts->next)) name = facts->next.name;
    else return (core_str_t){NULL, 0};
    lead_put_clean(&target, name, LEAD_NAME_BYTES - 1u);
    return lead_finish(&target);
}

void lead_write_more(core_buf_t *target, uint32_t more) {
    if (more == 0) return;
    if (core_buf_len(target) > 0) core_buf_put_char(target, ' ');
    if (more == 1u) {
        core_buf_put_str(target, core_str_from_cstr("One more event tonight."));
        return;
    }
    core_buf_put_u64(target, (uint64_t)more);
    core_buf_put_str(target, core_str_from_cstr(" more events tonight."));
}

static void lead_put_event_first(core_buf_t *target, const lead_facts *facts) {
    char from_buf[LEAD_TIME_BYTES];
    char until_buf[LEAD_TIME_BYTES];
    core_str_t from = lead_clean_into(facts->event.from, from_buf, sizeof from_buf);
    core_str_t until = lead_clean_into(facts->event.until, until_buf, sizeof until_buf);
    if (facts->event.is_running) {
        core_buf_put_str(target, core_str_from_cstr("Open"));
        if (!lead_span(target, (core_str_t){NULL, 0}, until, false)) {
            core_buf_put_str(target, core_str_from_cstr(" now"));
        }
    } else {
        core_buf_put_str(target, core_str_from_cstr("Tonight"));
        (void)lead_span(target, from, until, false);
    }
    core_buf_put_char(target, '.');
    lead_write_more(target, facts->more);
}

core_str_t lead_put_first(const lead_facts *facts, char room[LEAD_LINE_BYTES]) {
    core_buf_t target;
    if (!lead_prepare(facts, room, &target)) return (core_str_t){NULL, 0};
    if (!facts->events_known) {
        core_buf_put_str(&target, core_str_from_cstr("The events of tonight could not be read just now. Load the page again."));
    } else if (!lead_has_event(&facts->event)) {
        const char *text = facts->over == 0 ? "No event tonight."
                           : (facts->over == 1u ? "The event of tonight is over." : "The events of tonight are over.");
        core_buf_put_str(&target, core_str_from_cstr(text));
    } else {
        lead_put_event_first(&target, facts);
    }
    return lead_finish(&target);
}

core_str_t lead_put_cancelled(core_str_t name, char room[LEAD_LINE_BYTES]) {
    core_buf_t target;
    core_str_t said = core_str_from_cstr(" is cancelled.");
    if (room == NULL || !core_buf_init(&target, room, LEAD_LINE_BYTES) || !lead_valid_utf8(name)) return (core_str_t){NULL, 0};
    lead_put_clean(&target, name, LEAD_NAME_BYTES - 1u);
    if (core_buf_len(&target) == 0) return (core_str_t){NULL, 0};
    core_buf_put_str(&target, said);
    return lead_finish(&target);
}

core_str_t lead_put_second(const lead_facts *facts, char room[LEAD_LINE_BYTES]) {
    core_buf_t target;
    uint8_t state = 0;
    if (!lead_prepare(facts, room, &target)) return (core_str_t){NULL, 0};
    state = facts->shift.state;
    if (state == LEAD_SHIFT_BEFORE || state == LEAD_SHIFT_RUNNING) {
        lead_put_shift_line(&target, &facts->shift, facts->events_known);
    } else if (state == LEAD_SHIFT_OVER) {
        core_buf_put_str(&target, core_str_from_cstr("Your shift is over."));
    } else if (!facts->events_known) {
        return (core_str_t){NULL, 0};
    } else if (lead_has_event(&facts->event)) {
        if (state == LEAD_SHIFT_NONE) core_buf_put_str(&target, core_str_from_cstr("You do not work tonight."));
    } else if (!lead_next_ready(&facts->next)) {
        lead_put_next_line(&target, &facts->next);
    }
    return lead_finish(&target);
}
