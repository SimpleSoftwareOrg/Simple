#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/parse.h"

core_str_t night_read_cell(const night_ctx *ctx, night_slot slot, const char *name, char digits[ROWS_DIGITS_BYTES]) {
    core_str_t column = core_str_from_cstr(name);
    if (ctx->probe != NULL && ctx->probe->read_text != NULL) {
        night_cell_ask ask = {.data = slot.data, .place = slot.place, .name = column, .digits = digits};
        return ctx->probe->read_text(ctx->probe->state, &ask);
    }
    return rows_data_text(slot.data, slot.place, column, digits);
}

static bool read_signed(core_str_t text, int64_t *number) {
    uint64_t magnitude = 0;
    bool below = text.len > 0 && text.ptr[0] == '-';
    core_str_t digits = below ? (core_str_t){text.ptr + 1, text.len - 1} : text;
    if (!core_parse_u64(digits, &magnitude) || magnitude > (uint64_t)INT64_MAX) return false;
    *number = below ? -(int64_t)magnitude : (int64_t)magnitude;
    return true;
}

bool night_read_number(const night_ctx *ctx, night_slot slot, const char *name, int64_t *number) {
    char digits[ROWS_DIGITS_BYTES];
    return read_signed(night_read_cell(ctx, slot, name, digits), number);
}

bool night_read_is(const night_ctx *ctx, night_slot slot, const char *name, const char *word) {
    char digits[ROWS_DIGITS_BYTES];
    return core_str_eq(night_read_cell(ctx, slot, name, digits), core_str_from_cstr(word));
}

bool night_read_open(const night_ctx *ctx, night_slot slot) {
    return night_read_is(ctx, slot, "state", "open") || night_read_is(ctx, slot, "state", "sold_out");
}

bool night_read_takes_place(const night_ctx *ctx, night_slot slot) {
    return night_read_open(ctx, slot) || night_read_is(ctx, slot, "state", "completed");
}

bool night_read_runs_from_before(const night_ctx *ctx, night_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    int64_t night = 0;
    if (!ctx->has_night || !night_read_open(ctx, slot)) return false;
    if (!night_read_number(ctx, slot, "night_day", &night) || night >= ctx->night) return false;
    return night_read_cell(ctx, slot, "id", digits).len > 0 && night_read_cell(ctx, slot, "title", digits).len > 0;
}
