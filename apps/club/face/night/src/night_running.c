#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"

enum { RUNNING_WORDS_BYTES = 80, RUNNING_HOUR_MINUTES = 60, RUNNING_TEN = 10, RUNNING_DAY_MINUTES = 1440, RUNNING_LINK_BYTES = 24 };

typedef struct running_event {
    core_str_t event_id;
    core_str_t title;
    core_str_t start;
    int64_t end;
    char id_digits[ROWS_DIGITS_BYTES];
    char title_digits[ROWS_DIGITS_BYTES];
    char start_digits[ROWS_DIGITS_BYTES];
} running_event;

static bool running_number(const night_ctx *ctx, night_slot slot, const char *name, int64_t *number) {
    char digits[ROWS_DIGITS_BYTES];
    return night_read_parse_i64(night_read_cell(ctx, slot, name, digits), number);
}

static bool running_from_before(const night_ctx *ctx, night_slot slot) {
    int64_t shown = 0;
    int64_t night = 0;
    char digits[ROWS_DIGITS_BYTES];
    core_str_t state = night_read_cell(ctx, slot, "state", digits);
    if (!core_str_eq(state, core_str_from_cstr("open")) && !core_str_eq(state, core_str_from_cstr("sold_out"))) return false;
    return night_read_parse_i64(ctx->cal_night, &shown) && running_number(ctx, slot, "night", &night) && night < shown;
}

static bool running_read(const night_ctx *ctx, night_slot slot, running_event *event) {
    if (!running_from_before(ctx, slot)) return false;
    event->event_id = night_read_cell(ctx, slot, "event", event->id_digits);
    event->title = night_read_cell(ctx, slot, "title", event->title_digits);
    event->start = night_read_cell(ctx, slot, "start", event->start_digits);
    if (event->event_id.len == 0 || event->title.len == 0) return false;
    return running_number(ctx, slot, "end", &event->end) && event->end >= 0 && event->end < RUNNING_DAY_MINUTES;
}

static void running_two_digits(core_buf_t *out, uint64_t number) {
    if (number < RUNNING_TEN) core_buf_put_char(out, '0');
    core_buf_put_u64(out, number);
}

static bool running_skip_head(const night_view *view, core_str_t event_id) {
    return view->lead != NULL && view->lead->active && view->lead->has_event && view->lead->event_running &&
           core_str_eq(event_id, view->lead->event_id);
}

static void running_say(rows *builder, const night_view *view, const running_event *event) {
    char place[RUNNING_WORDS_BYTES];
    core_buf_t words;
    uint64_t minutes = (uint64_t)event->end;
    rows_begin(builder, NIGHT_SHAPE_BEFORE);
    rows_text_data(builder, NIGHT_KEY_ROW, event->event_id);
    if (running_skip_head(view, event->event_id)) return;
    if (!core_buf_init(&words, place, sizeof place)) return;
    core_buf_put_str(&words, core_str_from_cstr("Still running, "));
    core_buf_put_str(&words, event->start);
    core_buf_put_str(&words, core_str_from_cstr(" until "));
    running_two_digits(&words, minutes / RUNNING_HOUR_MINUTES);
    core_buf_put_char(&words, ':');
    running_two_digits(&words, minutes % RUNNING_HOUR_MINUTES);
    if (view->ctx->one_night) rows_begin(builder, NIGHT_SHAPE_BEFORE_HEAD);
    rows_text_data(builder, NIGHT_KEY_TITLE, event->title);
    rows_text_data(builder, NIGHT_KEY_TIME_WORDS, core_buf_str(&words));
}

void night_emit_running(rows *builder, const night_view *view) {
    const night_ctx *ctx = view->ctx;
    rows_place place = {0};
    running_event event;
    if (ctx->running_state != NIGHT_READ || !ctx->cal_has_night) return;
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(ctx->running, &place); index++) {
        if (!running_read(ctx, (night_slot){ctx->running, place}, &event)) continue;
        running_say(builder, view, &event);
        night_emit_work(builder, view, event.event_id, ctx->shift_first_bits);
    }
}

void night_emit_ways(rows *builder, const night_ctx *ctx) {
    char place[RUNNING_LINK_BYTES];
    char date[WORDS_DATE_BYTES];
    core_buf_t link;
    int64_t night = 0;
    if (ctx->event_first_bits == 0 || !night_read_parse_i64(ctx->cal_night, &night)) return;
    if (!core_buf_init(&link, place, sizeof place)) return;
    core_buf_put_str(&link, core_str_from_cstr("night:"));
    core_buf_put_str(&link, (core_str_t){date, words_date_text(night, date, sizeof date)});
    rows_begin(builder, NIGHT_SHAPE_WAY);
    rows_text_data(builder, NIGHT_KEY_ROW, core_str_from_cstr("night"));
    rows_text_data(builder, NIGHT_KEY_LINK, core_buf_str(&link));
}
