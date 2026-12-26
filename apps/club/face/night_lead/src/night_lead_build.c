#include "apps/club/face/night_lead/src/night_lead_internal.h"

#include "systems/venue/staff/view_shifts/view_shifts.h"

static void night_lead_build_add_left(night_lead_count *counts, uint64_t extra) {
    uint64_t total = (uint64_t)counts->left + extra;
    counts->left = total > UINT32_MAX ? UINT32_MAX : (total & UINT32_MAX);
}

static void night_lead_build_count_running(const night_lead_source *source, night_lead_count *counts) {
    rows_place place = {0};
    int64_t end_minutes = 0;
    if (source->running_state != NIGHT_LEAD_STATE_READ || source->running == NULL || !source->cal_has_night) return;
    for (uint32_t index = 0; index < NIGHT_LEAD_ROWS_MAX && rows_data_next(source->running, &place); index++) {
        if (!night_lead_text_running_ok(source, place, &end_minutes)) continue;
        if (counts->shown < LEAD_EVENTS_MAX) {
            counts->running += 1u;
            counts->shown += 1u;
        } else {
            counts->extra_running = true;
            night_lead_build_add_left(counts, 1u);
        }
    }
}

static void night_lead_build_count_night(const night_lead_source *source, night_lead_count *counts) {
    rows_data events;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!night_lead_text_open_events(source, &events)) return;
    for (uint32_t index = 0; index < NIGHT_LEAD_ROWS_MAX && rows_data_next(&events, &place); index++) {
        bool is_over = false;
        if (!night_lead_text_bit(source->event_first_bits, index)) continue;
        is_over = core_str_eq(rows_data_text(&events, place, core_str_from_cstr("over"), digits),
                              core_str_from_cstr("1"));
        if (counts->shown < LEAD_EVENTS_MAX) {
            counts->night_events += 1u;
            counts->shown += 1u;
        } else if (!is_over) {
            night_lead_build_add_left(counts, 1u);
        }
    }
}

void night_lead_build_count(const night_lead_source *source, night_lead_count *counts) {
    *counts = (night_lead_count){0};
    if (source->cal_state != NIGHT_LEAD_STATE_READ) return;
    night_lead_build_count_running(source, counts);
    night_lead_build_count_night(source, counts);
    night_lead_build_add_left(counts, source->cal_rest);
}

static bool night_lead_build_find_running(const night_lead_source *source, uint32_t target, rows_place *found,
                                          int64_t *end_minutes) {
    rows_place place = {0};
    uint32_t seen = 0;
    if (source->running_state != NIGHT_LEAD_STATE_READ || source->running == NULL || !source->cal_has_night) {
        return false;
    }
    for (uint32_t index = 0; index < NIGHT_LEAD_ROWS_MAX && rows_data_next(source->running, &place); index++) {
        if (!night_lead_text_running_ok(source, place, end_minutes)) continue;
        if (seen == target) {
            *found = place;
            return true;
        }
        seen += 1u;
    }
    return false;
}

static bool night_lead_build_find_night(const night_lead_source *source, uint32_t target, rows_data *events,
                                        rows_place *found) {
    rows_place place = {0};
    uint32_t seen = 0;
    if (!night_lead_text_open_events(source, events)) return false;
    for (uint32_t index = 0; index < NIGHT_LEAD_ROWS_MAX && rows_data_next(events, &place); index++) {
        if (!night_lead_text_bit(source->event_first_bits, index)) continue;
        if (seen == target) {
            *found = place;
            return true;
        }
        seen += 1u;
    }
    return false;
}

static bool night_lead_build_read_running(const night_lead_reader_ctx *reader, uint32_t target_index,
                                          lead_event *event) {
    rows_place place = {0};
    int64_t end_minutes = 0;
    if (!night_lead_build_find_running(reader->source, target_index, &place, &end_minutes)) return false;
    event->name = rows_data_text(reader->source->running, place, core_str_from_cstr("title"),
                                 reader->scratch->name_digits);
    event->from = (core_str_t){NULL, 0};
    event->until = (core_str_t){reader->scratch->end_text,
                                night_lead_text_clock(end_minutes, reader->scratch->end_text)};
    event->is_running = true;
    event->is_over = false;
    return true;
}

static bool night_lead_build_read_night(const night_lead_reader_ctx *reader, uint32_t target_index,
                                        lead_event *event) {
    rows_data events;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!night_lead_build_find_night(reader->source, target_index, &events, &place)) return false;
    event->name = rows_data_text(&events, place, core_str_from_cstr("title"), reader->scratch->name_digits);
    night_lead_text_split_to(rows_data_text(&events, place, core_str_from_cstr("time_words"),
                                            reader->scratch->time_digits),
                             &event->from, &event->until);
    event->is_running = false;
    event->is_over = core_str_eq(rows_data_text(&events, place, core_str_from_cstr("over"), digits),
                                 core_str_from_cstr("1"));
    return true;
}

bool night_lead_build_read_event(const void *context, uint32_t target_index, lead_event *event) {
    const night_lead_reader_ctx *reader = context;
    if (target_index < reader->running_count) return night_lead_build_read_running(reader, target_index, event);
    return night_lead_build_read_night(reader, target_index - reader->running_count, event);
}

bool night_lead_build_read_id(const night_lead_source *source, uint32_t target_index,
                              char digits[ROWS_DIGITS_BYTES], core_str_t *row_id) {
    night_lead_count counts;
    rows_data events;
    rows_place place = {0};
    int64_t end_minutes = 0;
    night_lead_build_count(source, &counts);
    if (target_index < counts.running) {
        if (!night_lead_build_find_running(source, target_index, &place, &end_minutes)) return false;
        *row_id = rows_data_text(source->running, place, core_str_from_cstr("event"), digits);
        return row_id->len > 0;
    }
    if (!night_lead_build_find_night(source, target_index - counts.running, &events, &place)) return false;
    *row_id = rows_data_text(&events, place, core_str_from_cstr("id"), digits);
    return row_id->len > 0;
}

static bool night_lead_build_match_running(const night_lead_source *source, core_str_t event_id,
                                           night_lead_match *match) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    int64_t end_minutes = 0;
    uint8_t seen = 0;
    if (source->running_state != NIGHT_LEAD_STATE_READ || source->running == NULL || !source->cal_has_night) {
        return false;
    }
    for (uint32_t index = 0; index < NIGHT_LEAD_ROWS_MAX && rows_data_next(source->running, &place); index++) {
        if (!night_lead_text_running_ok(source, place, &end_minutes)) continue;
        if (seen >= LEAD_EVENTS_MAX) break;
        if (core_str_eq(rows_data_text(source->running, place, core_str_from_cstr("event"), digits), event_id)) {
            *match = (night_lead_match){.index = seen, .found = true, .is_running = true};
            return true;
        }
        seen += 1u;
    }
    return false;
}

static bool night_lead_build_match_night(const night_lead_source *source, core_str_t event_id, uint32_t running_count,
                                         night_lead_match *match) {
    rows_data events;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint8_t seen = 0;
    if (!night_lead_text_open_events(source, &events)) return false;
    for (uint32_t index = 0; index < NIGHT_LEAD_ROWS_MAX && rows_data_next(&events, &place); index++) {
        if (!night_lead_text_bit(source->event_first_bits, index)) continue;
        if (running_count + seen >= LEAD_EVENTS_MAX) break;
        if (core_str_eq(rows_data_text(&events, place, core_str_from_cstr("id"), digits), event_id)) {
            bool over = core_str_eq(rows_data_text(&events, place, core_str_from_cstr("over"), digits),
                                    core_str_from_cstr("1"));
            uint8_t slot = (running_count + seen) & UINT8_MAX;
            *match = (night_lead_match){.index = slot, .found = true, .is_over = over};
            return true;
        }
        seen += 1u;
    }
    return false;
}

static void night_lead_build_update_pick(night_lead_shift_pick *pick, uint8_t priority, uint8_t state,
                                         rows_place place) {
    if (priority <= pick->priority) return;
    pick->priority = priority;
    pick->state = state;
    pick->place = place;
    pick->has_row = true;
}

static void night_lead_build_consider_night(const night_lead_source *source, core_str_t event_id,
                                            rows_place place, night_lead_shift_pick *pick) {
    night_lead_count counts;
    night_lead_match match = {0};
    night_lead_build_count(source, &counts);
    if (night_lead_build_match_night(source, event_id, counts.running, &match)) {
        uint8_t prio = match.is_over ? NIGHT_LEAD_PRIO_OVER : NIGHT_LEAD_PRIO_BEFORE;
        if (prio <= pick->priority) return;
        pick->event_index = match.index;
        night_lead_build_update_pick(pick, prio, LEAD_SHIFT_BEFORE, place);
    } else if (NIGHT_LEAD_PRIO_EXTRA > pick->priority) {
        pick->event_index = LEAD_NO_EVENT;
        night_lead_build_update_pick(pick, NIGHT_LEAD_PRIO_EXTRA, LEAD_SHIFT_BEFORE, place);
    }
}

static void night_lead_build_consider_shift(const night_lead_source *source, uint32_t index, rows_place place,
                                            night_lead_shift_pick *pick) {
    uint64_t gone = source->shift_missing_bits | source->shift_undated_bits | source->shift_running_bits;
    char digits[ROWS_DIGITS_BYTES];
    core_str_t event_id;
    night_lead_match match = {0};
    if (night_lead_text_bit(gone, index)) return;
    event_id = rows_data_text(source->shift_data, place, core_str_from_cstr("event"), digits);
    if (night_lead_build_match_running(source, event_id, &match)) {
        if (NIGHT_LEAD_PRIO_RUNNING <= pick->priority) return;
        pick->event_index = match.index;
        night_lead_build_update_pick(pick, NIGHT_LEAD_PRIO_RUNNING, LEAD_SHIFT_RUNNING, place);
        return;
    }
    if (!night_lead_text_bit(source->shift_here_bits, index)) return;
    night_lead_build_consider_night(source, event_id, place, pick);
}

static bool night_lead_build_earlier_shift(const night_lead_source *source, rows_place place) {
    char digits[ROWS_DIGITS_BYTES];
    int64_t shown = 0;
    int64_t night = 0;
    if (!source->cal_has_night || !night_lead_text_parse_i64(source->cal_night, &shown)) return false;
    return night_lead_text_parse_i64(rows_data_text(source->shift_data, place, core_str_from_cstr("night"), digits),
                                     &night) &&
           night < shown;
}

static void night_lead_build_finish_shift(const night_lead_source *source, const night_lead_count *counts,
                                          night_lead_shift_pick *pick) {
    uint64_t trouble = source->shift_missing_bits | source->shift_undated_bits |
                       source->shift_running_bits | source->shift_orphan_bits;
    if (pick->priority > NIGHT_LEAD_PRIO_NONE) return;
    if (pick->cut_off || trouble != 0u || counts->extra_running) {
        pick->state = LEAD_SHIFT_UNKNOWN;
        return;
    }
    if (source->running_state == NIGHT_LEAD_STATE_FAILED && pick->earlier_seen) {
        pick->state = LEAD_SHIFT_UNKNOWN;
        return;
    }
    pick->state = LEAD_SHIFT_NONE;
}

void night_lead_build_pick_shift(const night_lead_source *source, const night_lead_count *counts,
                                 night_lead_shift_pick *pick) {
    rows_place place = {0};
    rows_place root = {0};
    uint32_t index = 0;
    *pick = (night_lead_shift_pick){.state = LEAD_SHIFT_UNKNOWN, .event_index = LEAD_NO_EVENT};
    if (source->cal_state != NIGHT_LEAD_STATE_READ || source->shift_state != NIGHT_LEAD_STATE_READ) return;
    if (source->shift_data == NULL) return;
    root = (rows_place){.start = 0, .end = source->shift_data->bytes};
    pick->cut_off = rows_data_rest(source->shift_data, root, VIEW_SHIFTS_SHAPE_MINE) > 0u;
    for (index = 0; index < NIGHT_LEAD_ROWS_MAX && rows_data_next(source->shift_data, &place); index++) {
        if (!night_lead_text_bit(source->shift_first_bits, index)) continue;
        if (night_lead_build_earlier_shift(source, place)) pick->earlier_seen = true;
        night_lead_build_consider_shift(source, index, place, pick);
    }
    if (index == NIGHT_LEAD_ROWS_MAX && rows_data_next(source->shift_data, &place)) pick->cut_off = true;
    night_lead_build_finish_shift(source, counts, pick);
}
