#include "apps/club/face/lead/src/lead_internal.h"

#include <string.h>

typedef struct lead_shift_parts {
    core_str_t place;
    core_str_t from;
    core_str_t until;
    uint8_t state;
    uint8_t reserved[7];
} lead_shift_parts;

static void lead_write_clear_out(lead_output *output, lead_result result) {
    if (output->name != NULL && output->name_bytes > 0) memset(output->name, 0, output->name_bytes);
    if (output->first != NULL && output->first_bytes > 0) memset(output->first, 0, output->first_bytes);
    if (output->second != NULL && output->second_bytes > 0) memset(output->second, 0, output->second_bytes);
    output->event = LEAD_NO_EVENT;
    output->result = result;
}

static bool lead_write_read_event(const lead_input *input, uint32_t index, lead_event *event) {
    if (input->read_event == NULL || index >= input->count) return false;
    *event = (lead_event){.is_running = false, .is_over = false};
    return input->read_event(input->context, index, event);
}

static bool lead_write_all_utf8(const lead_input *input) {
    lead_event event;
    for (uint32_t index = 0; index < input->count; index++) {
        if (!lead_write_read_event(input, index, &event)) return false;
        if (!lead_text_valid_utf8(event.name)) return false;
        if (!lead_text_valid_utf8(event.from) || !lead_text_valid_utf8(event.until)) return false;
    }
    if (!lead_text_valid_utf8(input->shift.place) || !lead_text_valid_utf8(input->shift.from)) return false;
    if (!lead_text_valid_utf8(input->shift.until)) return false;
    return lead_text_valid_utf8(input->next.name) && lead_text_valid_utf8(input->next.day_words);
}

static bool lead_write_output_ready(const lead_output *output) {
    if (output->name == NULL || output->first == NULL || output->second == NULL) return false;
    return output->name_bytes >= 2u && output->first_bytes >= 2u && output->second_bytes >= 2u;
}

static lead_result lead_write_validate(const lead_input *input, const lead_output *output) {
    if (!lead_write_output_ready(output)) return LEAD_ERR_NULL;
    if (input->count > LEAD_EVENTS_MAX) return LEAD_ERR_EVENTS;
    if (input->count > 0 && input->read_event == NULL) return LEAD_ERR_NULL;
    if (input->shift.event != LEAD_NO_EVENT && input->shift.event >= input->count) return LEAD_ERR_SHIFT_EVENT;
    return lead_write_all_utf8(input) ? LEAD_DONE : LEAD_ERR_UTF8;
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

static uint8_t lead_write_pick_running(const lead_input *input) {
    uint8_t first = LEAD_NO_EVENT;
    lead_event event;
    for (uint8_t index = 0; index < input->count && index < LEAD_EVENTS_MAX; index++) {
        if (!lead_write_read_event(input, index, &event) || !lead_write_is_running(&event)) continue;
        if (input->shift.event == index) return index;
        if (first == LEAD_NO_EVENT) first = index;
    }
    return first;
}

static uint8_t lead_write_pick_leading(const lead_input *input) {
    uint8_t running = lead_write_pick_running(input);
    lead_event event;
    if (running != LEAD_NO_EVENT) return running;
    for (uint8_t index = 0; index < input->count && index < LEAD_EVENTS_MAX; index++) {
        if (!lead_write_read_event(input, index, &event)) continue;
        if (!event.is_running && !event.is_over) return index;
    }
    return LEAD_NO_EVENT;
}

static void lead_write_more_suffix(const lead_input *input, uint8_t leading, core_buf_t *target) {
    uint64_t more = (uint64_t)input->events_left;
    lead_event event;
    for (uint32_t index = 0; index < input->count; index++) {
        if (index != leading && lead_write_read_event(input, index, &event) && !event.is_over) more += 1u;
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

static void lead_write_first_body(const lead_event *event, lead_output *output, core_buf_t *target) {
    char from_buf[LEAD_TIME_BYTES];
    char until_buf[LEAD_TIME_BYTES];
    core_str_t from = lead_text_clean_into(event->from, from_buf, sizeof from_buf);
    core_str_t until = lead_text_clean_into(event->until, until_buf, sizeof until_buf);
    if (!core_buf_init(target, output->first, output->first_bytes)) return;
    if (lead_write_is_running(event)) {
        core_buf_put_str(target, core_str_from_cstr("Open"));
        if (!lead_write_span(target, (core_str_t){NULL, 0}, until, false)) {
            core_buf_put_str(target, core_str_from_cstr(" now"));
        }
    } else {
        core_buf_put_str(target, core_str_from_cstr("Tonight"));
        (void)lead_write_span(target, from, until, false);
    }
    core_buf_put_char(target, '.');
}

static void lead_write_first_event(const lead_input *input, uint8_t leading, lead_output *output) {
    core_buf_t target;
    lead_event event;
    if (!lead_write_read_event(input, leading, &event)) return;
    lead_write_first_body(&event, output, &target);
    lead_write_more_suffix(input, leading, &target);
}

static void lead_write_first_empty(const lead_input *input, lead_output *output) {
    core_buf_t target;
    const char *text = "The events of tonight are over.";
    if (!core_buf_init(&target, output->first, output->first_bytes)) return;
    if (input->count == 0) text = "No event tonight.";
    else if (input->count == 1u) text = "The event of tonight is over.";
    core_buf_put_str(&target, core_str_from_cstr(text));
}

static bool lead_write_shift_times(core_buf_t *target, const lead_shift_parts *parts) {
    core_str_t from = parts->state == LEAD_SHIFT_RUNNING ? (core_str_t){NULL, 0} : parts->from;
    return lead_write_span(target, from, parts->until, true);
}

static void lead_write_other_event(core_buf_t *target, core_str_t other_name, size_t line_bytes) {
    size_t mark = core_buf_len(target);
    size_t after_prefix = 0;
    if (other_name.len == 0 || mark + 10u >= line_bytes) return;
    core_buf_put_str(target, core_str_from_cstr(", at "));
    after_prefix = core_buf_len(target);
    if (after_prefix >= line_bytes - 2u) {
        core_buf_truncate(target, mark);
        return;
    }
    lead_text_put_clean(target, other_name, (line_bytes - 2u) - after_prefix);
    if (core_buf_len(target) == after_prefix) core_buf_truncate(target, mark);
}

static void lead_write_shift_body(core_buf_t *target, const lead_shift_parts *parts, core_str_t other_name,
                                  size_t line_bytes) {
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
    lead_write_other_event(target, other_name, line_bytes);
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

static void lead_write_shift_text(const lead_input *input, uint8_t leading, lead_output *output) {
    char place_buf[LEAD_PLACE_BYTES];
    char from_buf[LEAD_TIME_BYTES];
    char until_buf[LEAD_TIME_BYTES];
    core_buf_t target;
    lead_shift_parts parts = {.state = lead_write_norm_state(input->shift.state)};
    lead_event event = {0};
    core_str_t other = {NULL, 0};
    if (!core_buf_init(&target, output->second, output->second_bytes)) return;
    if (lead_write_shift_fixed(&target, parts.state)) return;
    parts.place = lead_text_clean_into(input->shift.place, place_buf, sizeof place_buf);
    parts.from = lead_text_clean_into(input->shift.from, from_buf, sizeof from_buf);
    parts.until = lead_text_clean_into(input->shift.until, until_buf, sizeof until_buf);
    if (input->events_known && input->shift.event != LEAD_NO_EVENT && input->shift.event != leading &&
        lead_write_read_event(input, input->shift.event, &event)) {
        other = event.name;
    }
    lead_write_shift_body(&target, &parts, other, output->second_bytes);
}

static void lead_write_next_finish(core_buf_t *target, size_t after_prefix, core_str_t day) {
    if (core_buf_len(target) > after_prefix && day.len > 0) {
        core_buf_put_str(target, core_str_from_cstr(", "));
        core_buf_put_str(target, day);
    } else if (day.len > 0) {
        core_buf_put_str(target, day);
    } else if (core_buf_len(target) == after_prefix) {
        core_buf_truncate(target, 0);
        return;
    }
    core_buf_put_char(target, '.');
}

static void lead_write_next_text(const lead_input *input, lead_output *output) {
    char day_buf[LEAD_DAY_BYTES];
    core_buf_t target;
    core_str_t day = lead_text_clean_into(input->next.day_words, day_buf, sizeof day_buf);
    size_t after_prefix = 0;
    size_t tail = day.len > 0 ? day.len + 2u : 0u;
    size_t room = 0;
    if (!core_buf_init(&target, output->second, output->second_bytes)) return;
    core_buf_put_str(&target, core_str_from_cstr("Next: "));
    after_prefix = core_buf_len(&target);
    room = output->second_bytes > after_prefix + 2u + tail ? output->second_bytes - 2u - after_prefix - tail : 0u;
    lead_text_put_clean(&target, input->next.name, room);
    lead_write_next_finish(&target, after_prefix, day);
}

static void lead_write_known(const lead_input *input, lead_output *output) {
    core_buf_t target;
    lead_event event = {0};
    uint8_t leading = lead_write_pick_leading(input);
    uint8_t state = lead_write_norm_state(input->shift.state);
    output->event = leading;
    if (leading != LEAD_NO_EVENT && lead_write_read_event(input, leading, &event)) {
        if (core_buf_init(&target, output->name, output->name_bytes)) {
            lead_text_put_clean(&target, event.name, output->name_bytes - 1u);
        }
        lead_write_first_event(input, leading, output);
        lead_write_shift_text(input, leading, output);
        return;
    }
    lead_write_first_empty(input, output);
    if (lead_write_has_shift(state)) lead_write_shift_text(input, leading, output);
    else lead_write_next_text(input, output);
}

static void lead_write_unknown_calendar(const lead_input *input, lead_output *output) {
    core_buf_t target;
    if (core_buf_init(&target, output->first, output->first_bytes)) {
        core_buf_put_str(&target, core_str_from_cstr("The events of tonight could not be read just now."));
    }
    if (lead_write_has_shift(lead_write_norm_state(input->shift.state))) {
        lead_write_shift_text(input, LEAD_NO_EVENT, output);
    }
}

static bool lead_write_array_event(const void *context, uint32_t index, lead_event *event) {
    const lead_facts *facts = context;
    if (facts == NULL || index >= facts->count || index >= LEAD_EVENTS_MAX) return false;
    *event = facts->events[index];
    return true;
}

lead_result lead_write_into(const lead_input *input, lead_output *output) {
    lead_result result = LEAD_DONE;
    if (output == NULL) return LEAD_ERR_NULL;
    lead_write_clear_out(output, LEAD_DONE);
    if (input == NULL) {
        output->result = LEAD_ERR_NULL;
        return LEAD_ERR_NULL;
    }
    result = lead_write_validate(input, output);
    if (result != LEAD_DONE) {
        output->result = result;
        return result;
    }
    if (!input->events_known) lead_write_unknown_calendar(input, output);
    else lead_write_known(input, output);
    return LEAD_DONE;
}

lead_result lead_write(const lead_facts *facts, lead_words *words) {
    lead_output output = {0};
    lead_input input = {0};
    if (words == NULL) return LEAD_ERR_NULL;
    memset(words, 0, sizeof(*words));
    words->event = LEAD_NO_EVENT;
    if (facts == NULL) {
        words->result = LEAD_ERR_NULL;
        return LEAD_ERR_NULL;
    }
    output = (lead_output){.name = words->name, .name_bytes = sizeof words->name, .first = words->first,
                           .first_bytes = sizeof words->first, .second = words->second,
                           .second_bytes = sizeof words->second, .event = LEAD_NO_EVENT};
    input = (lead_input){.read_event = lead_write_array_event, .context = facts,
                         .shift = facts->shift, .next = facts->next, .count = facts->count,
                         .events_left = facts->events_left, .events_known = facts->events_known};
    words->result = lead_write_into(&input, &output);
    words->event = output.event;
    return words->result;
}
