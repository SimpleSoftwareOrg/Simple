#include "apps/club/face/night/src/night_internal.h"

static const char night_facts_no_line_up[] = "Not in the calendar yet";
static const char night_facts_no_dress[] = "Not said";
static const char night_facts_no_text[] = "No text yet";

static bool night_facts_known(core_str_t text, const char *unknown) {
    return text.len > 0u && !core_str_eq(text, core_str_from_cstr(unknown));
}

static void night_facts_put_field(rows *builder, const char *label, core_str_t text, const char *unknown) {
    if (!night_facts_known(text, unknown)) return;
    rows_begin(builder, NIGHT_SHAPE_FACT);
    rows_text_data(builder, NIGHT_KEY_LABEL, core_str_from_cstr(label));
    night_read_put_prefix_masked(builder, NIGHT_KEY_TEXT, (core_str_t){NULL, 0}, text);
}

static bool night_facts_ticket_seen(const night_ctx *ctx, const rows_data *tickets, uint64_t bits, core_str_t row_id) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0u; index < NIGHT_OTHER_ROWS_MAX && rows_data_next(tickets, &place); index++) {
        if (!night_join_bit(bits, index)) continue;
        if (core_str_eq(night_read_cell(ctx, (night_slot){tickets, place}, "id", digits), row_id)) return true;
    }
    return false;
}

static void night_facts_put_ticket(rows *builder, const night_ctx *ctx, night_slot slot) {
    char name_digits[ROWS_DIGITS_BYTES];
    char price_digits[ROWS_DIGITS_BYTES];
    core_str_t name = night_read_cell(ctx, slot, "name", name_digits);
    core_str_t price = night_read_cell(ctx, slot, "price_words", price_digits);
    if (name.len == 0u || price.len == 0u) return;
    rows_begin(builder, NIGHT_SHAPE_FACT);
    rows_text_data(builder, NIGHT_KEY_LABEL, name);
    rows_text_data(builder, NIGHT_KEY_TEXT, price);
}

static void night_facts_tickets(rows *builder, const night_ctx *ctx, night_slot event_slot) {
    rows_data tickets;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint64_t seen = 0u;
    if (!night_join_open_inner(event_slot, &night_cal_ticket_table, &tickets)) return;
    for (uint32_t index = 0u; index < NIGHT_OTHER_ROWS_MAX && rows_data_next(&tickets, &place); index++) {
        night_slot slot = {&tickets, place};
        core_str_t row_id = night_read_cell(ctx, slot, "id", digits);
        if (row_id.len == 0u || night_facts_ticket_seen(ctx, &tickets, seen, row_id)) continue;
        seen = night_join_with_bit(seen, index);
        night_facts_put_ticket(builder, ctx, slot);
    }
}

void night_facts_emit(rows *builder, const night_ctx *ctx, night_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    night_facts_put_field(builder, "Line-up", night_read_cell(ctx, slot, "line_up", digits), night_facts_no_line_up);
    night_facts_tickets(builder, ctx, slot);
    night_facts_put_field(builder, "Dress", night_read_cell(ctx, slot, "dress", digits), night_facts_no_dress);
    night_facts_put_field(builder, "Notes", night_read_cell(ctx, slot, "beginning", digits), night_facts_no_text);
}
