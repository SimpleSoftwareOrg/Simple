#include <string.h>

#include "apps/club/face/evening/src/evening_internal.h"

#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

static const char evening_no_line_up[] = "Not in the calendar yet";
static const char evening_no_about[] = "No text yet";
static const char evening_over_suffix[] = ", over";

bool evening_bit(uint64_t mask, uint32_t index) {
    return (mask & ((uint64_t)1 << index)) != 0;
}

uint64_t evening_with_bit(uint64_t mask, uint32_t index) {
    return mask | ((uint64_t)1 << index);
}

bool evening_open_inner(evening_slot parent, const rows_table *table, rows_data *inner) {
    if (parent.place.end <= parent.place.start || parent.place.end > parent.data->bytes) return false;
    return rows_data_open(inner, parent.data->tail + parent.place.start, parent.place.end - parent.place.start, table);
}

core_str_t evening_cell(evening_slot slot, const char *name, char digits[ROWS_DIGITS_BYTES]) {
    return rows_data_text(slot.data, slot.place, core_str_from_cstr(name), digits);
}

bool evening_is_known(core_str_t text, const char *unknown) {
    return text.len > 0 && !core_str_eq(text, core_str_from_cstr(unknown));
}

static size_t evening_utf8_cut(core_str_t body, size_t room) {
    size_t cut = room;
    if (body.len <= room) return body.len;
    while (cut > 0 && (((unsigned char)body.ptr[cut]) & EVENING_UTF8_CONT_MASK) == EVENING_UTF8_CONT_BITS) cut -= 1;
    return cut;
}

static char evening_safe_char(unsigned char byte) {
    char shown = ' ';
    if (byte >= 0x20u && byte != 0x7Fu) memcpy(&shown, &byte, sizeof shown);
    return shown;
}

void evening_put_masked_text(core_buf_t *out, core_str_t body, size_t limit) {
    size_t room = core_buf_len(out) < limit ? limit - core_buf_len(out) : 0;
    size_t cut = evening_utf8_cut(body, room);
    for (size_t index = 0; index < cut; index++) {
        core_buf_put_char(out, evening_safe_char((unsigned char)body.ptr[index]));
    }
}

void evening_put_two(core_buf_t *out, core_str_t first, const char *between, core_str_t second) {
    core_str_t middle = core_str_from_cstr(between);
    size_t used = core_buf_len(out);
    size_t bytes = first.len + middle.len + second.len;
    size_t edge = used > 0 ? 1u : 0u;
    if (bytes == 0 || used + edge + bytes >= EVENING_JOINED_BYTES) return;
    if (edge > 0) core_buf_put_char(out, '\n');
    evening_put_masked_text(out, first, EVENING_JOINED_BYTES);
    evening_put_masked_text(out, middle, EVENING_JOINED_BYTES);
    evening_put_masked_text(out, second, EVENING_JOINED_BYTES);
}

void evening_put_line(core_buf_t *out, core_str_t body) {
    evening_put_two(out, body, "", (core_str_t){0});
}

static bool evening_takes_place(evening_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t state = evening_cell(slot, "state", digits);
    return core_str_eq(state, core_str_from_cstr("open")) || core_str_eq(state, core_str_from_cstr("sold_out")) ||
           core_str_eq(state, core_str_from_cstr("completed"));
}

static bool evening_is_over(evening_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    return core_str_eq(evening_cell(slot, "over", digits), core_str_from_cstr("1"));
}

static void evening_put_over(core_buf_t *out, evening_slot slot) {
    if (evening_is_over(slot) && evening_takes_place(slot)) evening_put_masked_text(out, core_str_from_cstr(evening_over_suffix), EVENING_JOINED_BYTES);
}

static void evening_put_day_prefix(core_buf_t *out, const evening_events_ask *ask, bool has_time) {
    char day[WORDS_LONG_DAY_BYTES];
    char year[WORDS_YEAR_BYTES];
    if (!ask->has_night) return;
    evening_put_masked_text(out, (core_str_t){day, words_long_day_text(ask->shown_night, day, sizeof day)}, EVENING_JOINED_BYTES);
    if (ask->has_today) {
        evening_put_masked_text(out, (core_str_t){year, words_other_year(ask->shown_night, ask->today, year, sizeof year)}, EVENING_JOINED_BYTES);
    }
    if (has_time) evening_put_masked_text(out, core_str_from_cstr(", "), EVENING_JOINED_BYTES);
}

static void evening_emit_head_first(const evening_work *work, evening_slot slot) {
    core_buf_t out;
    core_str_t time_words = evening_cell(slot, "time_words", work->first_digits);
    if (!core_buf_init(&out, work->room, EVENING_JOINED_BYTES)) return;
    evening_put_day_prefix(&out, work->ask, time_words.len > 0);
    evening_put_masked_text(&out, time_words, EVENING_JOINED_BYTES);
    evening_put_over(&out, slot);
    if (core_buf_len(&out) == 0) return;
    rows_begin(work->builder, EVENING_SHAPE_EVENT_FIRST);
    rows_text_data(work->builder, EVENING_KEY_TIME_WORDS, core_buf_str(&out));
}

static void evening_emit_head_more(const evening_work *work, evening_slot slot) {
    core_buf_t out;
    core_str_t title = evening_cell(slot, "title", work->first_digits);
    core_str_t time_words = evening_cell(slot, "time_words", work->second_digits);
    if (title.len == 0 && time_words.len == 0) return;
    rows_begin(work->builder, EVENING_SHAPE_EVENT_MORE);
    if (title.len > 0) rows_text_data(work->builder, EVENING_KEY_TITLE, title);
    if (time_words.len == 0 || !core_buf_init(&out, work->room, EVENING_JOINED_BYTES)) return;
    evening_put_masked_text(&out, time_words, EVENING_JOINED_BYTES);
    evening_put_over(&out, slot);
    rows_text_data(work->builder, EVENING_KEY_TIME_WORDS, core_buf_str(&out));
}

static void evening_emit_state(const evening_work *work, evening_slot slot) {
    core_str_t words = evening_cell(slot, "state_words", work->first_digits);
    if (words.len == 0) return;
    rows_begin(work->builder, EVENING_SHAPE_STATE);
    rows_text_data(work->builder, EVENING_KEY_TEXT, words);
}

typedef struct evening_card_spec {
    const char *name;
    const char *unknown;
    uint16_t shape;
    uint8_t reserved[6];
} evening_card_spec;

static void evening_emit_single_card(const evening_work *work, evening_slot slot, evening_card_spec spec) {
    core_str_t text = evening_cell(slot, spec.name, work->first_digits);
    if (!evening_is_known(text, spec.unknown)) return;
    rows_begin(work->builder, spec.shape);
    rows_text_masked(work->builder, EVENING_KEY_TEXT, text, ROWS_MASK_SPACE);
}

void evening_emit_one_event(const evening_work *work, evening_slot slot, uint32_t position) {
    char id_digits[ROWS_DIGITS_BYTES];
    core_str_t row_id = evening_cell(slot, "id", id_digits);
    core_str_t link = evening_cell(slot, "to", work->first_digits);
    rows_begin(work->builder, EVENING_SHAPE_EVENT);
    rows_text_data(work->builder, EVENING_KEY_ROW, row_id);
    if (link.len > 0) rows_text_data(work->builder, EVENING_KEY_LINK, link);
    if (position == 0) evening_emit_head_first(work, slot);
    else evening_emit_head_more(work, slot);
    evening_emit_state(work, slot);
    evening_emit_work(work, row_id);
    evening_emit_single_card(work, slot, (evening_card_spec){"line_up", evening_no_line_up, EVENING_SHAPE_LINE_UP, {0}});
    evening_emit_door(work, slot);
    evening_emit_single_card(work, slot, (evening_card_spec){"beginning", evening_no_about, EVENING_SHAPE_ABOUT, {0}});
}
