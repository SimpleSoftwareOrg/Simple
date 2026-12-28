#include "apps/club/face/evening/src/evening_internal.h"

#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

static const char evening_no_dress[] = "Not said";
static const char evening_work_prefix[] = "You work: ";
static const char evening_dress_prefix[] = "Dress: ";

static const rows_field evening_ticket_cols[] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "name", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_NAME, .kind = ROWS_COLUMN_WORDS},
    {.name = "price_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_PRICE_WORDS, .kind = ROWS_COLUMN_WORDS},
};

static const rows_table evening_ticket_table = {
    .columns = evening_ticket_cols,
    .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET,
    .column_count = sizeof evening_ticket_cols / sizeof evening_ticket_cols[0],
};

static const rows_field evening_shift_note_cols[] = {
    {.name = "text", .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE, .key = VIEW_SHIFTS_KEY_NOTE_TEXT, .kind = ROWS_COLUMN_WORDS},
};

static const rows_table evening_shift_note_table = {
    .columns = evening_shift_note_cols,
    .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE,
    .column_count = sizeof evening_shift_note_cols / sizeof evening_shift_note_cols[0],
};

static core_str_t evening_strip_work(core_str_t text) {
    core_str_t prefix = core_str_from_cstr(evening_work_prefix);
    if (!core_str_starts_with(text, prefix)) return text;
    return (core_str_t){text.ptr + prefix.len, text.len - prefix.len};
}

static bool evening_shift_has_words(const evening_work *work, evening_slot shift_slot) {
    rows_data notes;
    rows_place note_place = {0};
    if (evening_strip_work(evening_cell(shift_slot, "work_words", work->first_digits)).len > 0) return true;
    if (!evening_open_inner(shift_slot, &evening_shift_note_table, &notes)) return false;
    for (uint32_t index = 0; index < EVENING_OTHER_ROWS_MAX && rows_data_next(&notes, &note_place); index++) {
        if (evening_cell((evening_slot){&notes, note_place}, "text", work->first_digits).len > 0) return true;
    }
    return false;
}

static bool evening_has_work(const evening_work *work, core_str_t event_id) {
    rows_place place = {0};
    if (!work->ask->has_shifts || work->ask->shift_data == NULL) return false;
    for (uint32_t index = 0; index < EVENING_SHIFT_ROWS_MAX && rows_data_next(work->ask->shift_data, &place); index++) {
        evening_slot slot = {work->ask->shift_data, place};
        if (!evening_bit(work->ask->shift_here_bits, index)) continue;
        if (core_str_eq(evening_cell(slot, "event", work->first_digits), event_id) && evening_shift_has_words(work, slot)) return true;
    }
    return false;
}

static void evening_emit_work_shifts(const evening_work *work, core_str_t event_id) {
    core_buf_t out;
    rows_place place = {0};
    if (!core_buf_init(&out, work->room, EVENING_JOINED_BYTES)) return;
    for (uint32_t index = 0; index < EVENING_SHIFT_ROWS_MAX && rows_data_next(work->ask->shift_data, &place); index++) {
        evening_slot slot = {work->ask->shift_data, place};
        if (!evening_bit(work->ask->shift_here_bits, index)) continue;
        if (!core_str_eq(evening_cell(slot, "event", work->first_digits), event_id)) continue;
        evening_put_line(&out, evening_strip_work(evening_cell(slot, "work_words", work->first_digits)));
    }
    if (core_buf_len(&out) > 0) rows_text_data(work->builder, EVENING_KEY_TEXT, core_buf_str(&out));
}

static void evening_collect_notes(const evening_work *work, evening_slot shift_slot, core_buf_t *out) {
    rows_data notes;
    rows_place note_place = {0};
    if (!evening_open_inner(shift_slot, &evening_shift_note_table, &notes)) return;
    for (uint32_t index = 0; index < EVENING_OTHER_ROWS_MAX && rows_data_next(&notes, &note_place); index++) {
        evening_put_line(out, evening_cell((evening_slot){&notes, note_place}, "text", work->first_digits));
    }
}

static void evening_emit_work_notes(const evening_work *work, core_str_t event_id) {
    core_buf_t out;
    rows_place place = {0};
    if (!core_buf_init(&out, work->room, EVENING_JOINED_BYTES)) return;
    for (uint32_t index = 0; index < EVENING_SHIFT_ROWS_MAX && rows_data_next(work->ask->shift_data, &place); index++) {
        evening_slot slot = {work->ask->shift_data, place};
        if (!evening_bit(work->ask->shift_here_bits, index)) continue;
        if (!core_str_eq(evening_cell(slot, "event", work->first_digits), event_id)) continue;
        evening_collect_notes(work, slot, &out);
    }
    if (core_buf_len(&out) > 0) rows_text_data(work->builder, EVENING_KEY_NOTES, core_buf_str(&out));
}

void evening_emit_work(const evening_work *work, core_str_t event_id) {
    if (!evening_has_work(work, event_id)) return;
    rows_begin(work->builder, EVENING_SHAPE_WORK);
    rows_text_data(work->builder, EVENING_KEY_HEADING, core_str_from_cstr("You work"));
    evening_emit_work_shifts(work, event_id);
    evening_emit_work_notes(work, event_id);
}

static bool evening_ticket_seen(const evening_work *work, const rows_data *tickets, uint64_t bits, core_str_t row_id) {
    rows_place place = {0};
    for (uint32_t index = 0; index < EVENING_OTHER_ROWS_MAX && rows_data_next(tickets, &place); index++) {
        if (!evening_bit(bits, index)) continue;
        if (core_str_eq(evening_cell((evening_slot){tickets, place}, "id", work->second_digits), row_id)) return true;
    }
    return false;
}

static bool evening_ticket_has_words(const evening_work *work, evening_slot slot) {
    if (evening_cell(slot, "id", work->first_digits).len == 0) return false;
    return evening_cell(slot, "name", work->first_digits).len > 0 || evening_cell(slot, "price_words", work->first_digits).len > 0;
}

static bool evening_has_ticket(const evening_work *work, evening_slot event_slot) {
    rows_data tickets;
    rows_place place = {0};
    if (!evening_open_inner(event_slot, &evening_ticket_table, &tickets)) return false;
    for (uint32_t index = 0; index < EVENING_OTHER_ROWS_MAX && rows_data_next(&tickets, &place); index++) {
        if (evening_ticket_has_words(work, (evening_slot){&tickets, place})) return true;
    }
    return false;
}

static void evening_put_ticket(const evening_work *work, evening_slot slot, core_buf_t *out) {
    core_str_t name = evening_cell(slot, "name", work->first_digits);
    core_str_t price = evening_cell(slot, "price_words", work->second_digits);
    if (name.len == 0 && price.len == 0) return;
    if (core_buf_len(out) > 0 && core_buf_len(out) + 1u < EVENING_JOINED_BYTES) core_buf_put_char(out, '\n');
    evening_put_masked_text(out, name, EVENING_JOINED_BYTES);
    if (name.len > 0 && price.len > 0) evening_put_masked_text(out, core_str_from_cstr("  "), EVENING_JOINED_BYTES);
    evening_put_masked_text(out, price, EVENING_JOINED_BYTES);
}

static void evening_emit_tickets(const evening_work *work, evening_slot event_slot) {
    rows_data tickets;
    rows_place place = {0};
    core_buf_t out;
    uint64_t seen = 0;
    if (!core_buf_init(&out, work->room, EVENING_JOINED_BYTES) || !evening_open_inner(event_slot, &evening_ticket_table, &tickets)) return;
    for (uint32_t index = 0; index < EVENING_OTHER_ROWS_MAX && rows_data_next(&tickets, &place); index++) {
        evening_slot slot = {&tickets, place};
        core_str_t row_id = evening_cell(slot, "id", work->first_digits);
        if (row_id.len == 0 || evening_ticket_seen(work, &tickets, seen, row_id)) continue;
        seen = evening_with_bit(seen, index);
        evening_put_ticket(work, slot, &out);
    }
    if (core_buf_len(&out) > 0) rows_text_data(work->builder, EVENING_KEY_TEXT, core_buf_str(&out));
}

static void evening_emit_dress(const evening_work *work, evening_slot slot) {
    core_buf_t out;
    core_str_t dress = evening_cell(slot, "dress", work->first_digits);
    if (!evening_is_known(dress, evening_no_dress) || !core_buf_init(&out, work->room, EVENING_JOINED_BYTES)) return;
    evening_put_masked_text(&out, core_str_from_cstr(evening_dress_prefix), EVENING_JOINED_BYTES);
    evening_put_masked_text(&out, dress, EVENING_JOINED_BYTES);
    rows_text_data(work->builder, EVENING_KEY_DRESS, core_buf_str(&out));
}

void evening_emit_door(const evening_work *work, evening_slot slot) {
    bool has_dress = evening_is_known(evening_cell(slot, "dress", work->first_digits), evening_no_dress);
    if (!evening_has_ticket(work, slot) && !has_dress) return;
    rows_begin(work->builder, EVENING_SHAPE_DOOR);
    evening_emit_tickets(work, slot);
    evening_emit_dress(work, slot);
}
