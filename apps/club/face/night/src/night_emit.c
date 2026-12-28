#include "apps/club/face/lead/lead.h"
#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { NIGHT_LINE_UP_WAIT_SECONDS = 7 * 86400 };

static const char night_emit_cal_failed_text[] = "The events of this night could not be read just now. Load the page again.";
static const char night_emit_shift_failed_text[] = "Your own shift could not be read just now. Load the page again.";
static const char night_emit_shift_failed_plain[] = "Your own shift could not be read just now.";
static const char night_emit_missing_text[] = "You have a shift on this night, but its event is no longer in the calendar.";
static const char night_emit_undated_text[] =
    "You have a shift whose event is no longer in the calendar. Its day is not known here. Ask who plans the shifts.";
static const char night_emit_lost_running_text[] = "You have a shift that still runs, but its event is no longer in the calendar.";
static const char night_emit_other_text[] = "You also work at another event of this night: ";
static const char night_emit_running_failed_text[] = "Whether an earlier event is still running could not be read just now. Load the page again.";
static const char night_emit_over_suffix[] = ", over";
static const char night_emit_state_joint[] = " \xc2\xb7 ";
static const char night_emit_no_line_up[] = "Not in the calendar yet";
static const char night_emit_no_dress[] = "Not said";
static const char night_emit_no_text[] = "No text yet";
static const char night_emit_line_up_missing[] = "Line-up missing";

typedef struct night_emit_trouble_log {
    uint32_t counter;
    bool missing_sent;
    bool undated_sent;
    bool running_sent;
    uint8_t reserved[1];
} night_emit_trouble_log;

typedef struct night_emit_copy_pair {
    uint8_t key;
    uint8_t reserved[7];
    const char *name;
} night_emit_copy_pair;

static void night_emit_text(rows *builder, uint8_t key, core_str_t text) {
    if (text.len > 0) rows_text_data(builder, key, text);
}

static void night_emit_copy(rows *builder, const night_ctx *ctx, night_slot slot, night_emit_copy_pair pair) {
    char digits[ROWS_DIGITS_BYTES];
    night_emit_text(builder, pair.key, night_read_cell(ctx, slot, pair.name, digits));
}

void night_emit_put_trouble(rows *builder, uint32_t *counter, core_str_t prefix, core_str_t body) {
    char identity[NIGHT_TROUBLE_ID_BYTES];
    core_buf_t out;
    if (!core_buf_init(&out, identity, sizeof identity)) return;
    *counter += 1;
    core_buf_put_str(&out, core_str_from_cstr("trouble-"));
    core_buf_put_u64(&out, *counter);
    rows_begin(builder, NIGHT_SHAPE_TROUBLE);
    rows_text_data(builder, NIGHT_KEY_ROW, core_buf_str(&out));
    if (body.len == 0) rows_text_data(builder, NIGHT_KEY_TEXT, prefix);
    else night_read_put_prefix_masked(builder, NIGHT_KEY_TEXT, prefix, body);
}

static void night_emit_one_text(rows *builder, uint16_t shape, core_str_t text) {
    rows_begin(builder, shape);
    rows_text_data(builder, NIGHT_KEY_TEXT, text);
}

static void night_emit_lead_lines(rows *builder, const lead_facts *facts, char room[LEAD_LINE_BYTES]) {
    core_str_t text = lead_put_when(facts, room);
    night_emit_one_text(builder, NIGHT_SHAPE_LEAD_LINE, text);
    text = lead_put_name(facts, room);
    if (text.len > 0) night_emit_one_text(builder, NIGHT_SHAPE_LEAD_LINE, text);
    text = lead_put_opens(facts, room);
    if (text.len > 0) night_emit_one_text(builder, NIGHT_SHAPE_LEAD_LINE, text);
}

static void night_emit_lead_card(rows *builder, const lead_facts *facts, core_str_t link, char room[LEAD_LINE_BYTES]) {
    core_str_t text = lead_put_when(facts, room);
    rows_begin(builder, NIGHT_SHAPE_LEAD_OPEN);
    rows_text_data(builder, NIGHT_KEY_ROW, core_str_from_cstr("open"));
    rows_text_data(builder, NIGHT_KEY_LINK, link);
    rows_text_data(builder, NIGHT_KEY_WHEN, text);
    text = lead_put_name(facts, room);
    if (text.len > 0) rows_text_data(builder, NIGHT_KEY_TITLE, text);
    text = lead_put_opens(facts, room);
    if (text.len > 0) rows_text_data(builder, NIGHT_KEY_OPENS, text);
}

static bool night_emit_cancelled_one(rows *builder, const night_ctx *ctx, night_slot slot, char room[LEAD_LINE_BYTES]) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t line = lead_put_cancelled(night_read_cell(ctx, slot, "title", digits), room);
    if (line.len == 0) return false;
    night_emit_one_text(builder, NIGHT_SHAPE_LEAD_LINE, line);
    return true;
}

static void night_emit_lead_cancelled(rows *builder, const night_ctx *ctx, bool skip_first, char room[LEAD_LINE_BYTES]) {
    rows_data events;
    rows_place place = {0};
    uint32_t said = 0;
    bool skipped = false;
    if (!night_join_open_inner((night_slot){&ctx->cal_data, ctx->cal_root}, &night_cal_event_table, &events)) return;
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(&events, &place); index++) {
        char digits[ROWS_DIGITS_BYTES];
        night_slot slot = {&events, place};
        if (said >= NIGHT_CANCELLED_LINES_MAX || !night_join_bit(ctx->event_first_bits, index)) continue;
        if (!core_str_eq(night_read_cell(ctx, slot, "state", digits), core_str_from_cstr("cancelled"))) continue;
        if (skip_first && !skipped) {
            skipped = true;
            continue;
        }
        if (night_emit_cancelled_one(builder, ctx, slot, room)) said++;
    }
}

bool night_emit_lead_row(rows *builder, const lead_facts *facts, core_str_t link, const night_ctx *none_takes_place) {
    char room[LEAD_LINE_BYTES];
    core_str_t text = lead_put_when(facts, room);
    if (text.len == 0) return false;
    rows_begin(builder, NIGHT_SHAPE_LEAD);
    rows_text_data(builder, NIGHT_KEY_ROW, core_str_from_cstr("lead"));
    if (link.len > 0) {
        night_emit_lead_card(builder, facts, link, room);
    } else {
        night_emit_lead_lines(builder, facts, room);
    }
    if (none_takes_place != NULL) night_emit_lead_cancelled(builder, none_takes_place, facts->cancelled_name.len > 0, room);
    text = lead_put_second(facts, room);
    if (text.len > 0) night_emit_one_text(builder, NIGHT_SHAPE_LEAD_LINE, text);
    return true;
}

void night_emit_cal_failed(rows *builder) {
    uint32_t counter = 0;
    night_emit_put_trouble(builder, &counter, core_str_from_cstr(night_emit_cal_failed_text),
                           (core_str_t){NULL, 0});
}

void night_emit_root(rows *builder, const night_ctx *ctx) {
    night_slot slot = {&ctx->cal_data, ctx->cal_root};
    char digits[ROWS_DIGITS_BYTES];
    rows_begin(builder, NIGHT_SHAPE_NIGHT);
    rows_text_data(builder, NIGHT_KEY_ROW, core_str_from_cstr("night"));
    if (ctx->cal_state != NIGHT_READ) return;
    if (ctx->cal_has_night) night_read_put_signed(builder, NIGHT_KEY_NIGHT, ctx->cal_night);
    night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_DAY_WORDS, {0}, "day_words"});
    night_read_put_signed(builder, NIGHT_KEY_COUNT, night_read_cell(ctx, slot, "count", digits));
    night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_EARLIER, {0}, "earlier"});
    night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_LATER, {0}, "later"});
    night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_EARLIER_WORDS, {0}, "earlier_words"});
    night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_LATER_WORDS, {0}, "later_words"});
}

static bool night_emit_skip_calm(const night_view *view, core_str_t text) {
    if (view->lead == NULL || !view->lead->active) return false;
    if (view->lead->omit_full_calm && core_str_starts_with(text, core_str_from_cstr("No event on this night. Next: "))) return true;
    if (view->lead->omit_next && core_str_starts_with(text, core_str_from_cstr("No event on this night."))) return true;
    return view->lead->omit_calm && night_lead_is_calm_same(text);
}

static core_str_t night_emit_calm_rest(const night_view *view, core_str_t text) {
    core_str_t said = core_str_from_cstr("No event on this night. ");
    if (view->lead == NULL || !view->lead->omit_said || !core_str_starts_with(text, said)) return text;
    return (core_str_t){text.ptr + said.len, text.len - said.len};
}

static bool night_emit_skip_shift(const night_view *view, core_str_t shift_id) {
    return view->lead != NULL && view->lead->active && view->lead->has_shift &&
           core_str_eq(shift_id, view->lead->shift_id);
}

static bool night_emit_skip_event(const night_view *view, core_str_t event_id) {
    return view->lead != NULL && view->lead->active && view->lead->has_event && !view->lead->event_running &&
           core_str_eq(event_id, view->lead->event_id);
}

static void night_emit_text_list(rows *builder, const night_view *view, const rows_data *list, uint16_t shape) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0; index < NIGHT_OTHER_ROWS_MAX && rows_data_next(list, &place); index++) {
        core_str_t text = night_read_cell(view->ctx, (night_slot){list, place}, "text", digits);
        if (text.len == 0) continue;
        if (shape == NIGHT_SHAPE_CALM && night_emit_skip_calm(view, text)) continue;
        rows_begin(builder, shape);
        rows_text_data(builder, NIGHT_KEY_TEXT, shape == NIGHT_SHAPE_CALM ? night_emit_calm_rest(view, text) : text);
    }
}

void night_emit_calm(rows *builder, const night_view *view) {
    rows_data calm_data;
    if (!night_join_open_inner((night_slot){&view->ctx->cal_data, view->ctx->cal_root},
                               &night_cal_calm_table, &calm_data)) {
        return;
    }
    night_emit_text_list(builder, view, &calm_data, NIGHT_SHAPE_CALM);
}

static void night_emit_once(rows *builder, night_emit_trouble_log *log, bool *sent, const char *text) {
    if (*sent) return;
    night_emit_put_trouble(builder, &log->counter, core_str_from_cstr(text), (core_str_t){NULL, 0});
    *sent = true;
}

static void night_emit_gone(rows *builder, const night_ctx *ctx, uint32_t index, night_emit_trouble_log *log) {
    if (night_join_bit(ctx->shift_missing_bits, index)) night_emit_once(builder, log, &log->missing_sent, night_emit_missing_text);
    if (night_join_bit(ctx->shift_running_bits, index)) night_emit_once(builder, log, &log->running_sent, night_emit_lost_running_text);
    if (night_join_bit(ctx->shift_undated_bits, index)) night_emit_once(builder, log, &log->undated_sent, night_emit_undated_text);
}

typedef struct night_emit_shift_ref {
    rows_place place;
    uint32_t index;
    uint8_t reserved[4];
} night_emit_shift_ref;

static void night_emit_trouble_other(rows *builder, const night_ctx *ctx, night_emit_shift_ref ref,
                                     night_emit_trouble_log *log) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t title = night_read_cell(ctx, (night_slot){&ctx->shift_data, ref.place}, "title", digits);
    if (!night_join_other_seen(ctx, ref.index, title)) {
        night_emit_put_trouble(builder, &log->counter, core_str_from_cstr(night_emit_other_text), title);
    }
}

static void night_emit_not_read(rows *builder, const night_ctx *ctx, night_emit_trouble_log *log) {
    bool first_failed = ctx->running_state == NIGHT_FAILED;
    if (first_failed) {
        night_emit_put_trouble(builder, &log->counter, core_str_from_cstr(night_emit_running_failed_text), (core_str_t){NULL, 0});
    }
    if (ctx->shift_state == NIGHT_FAILED) {
        const char *shift_text = first_failed ? night_emit_shift_failed_plain : night_emit_shift_failed_text;
        night_emit_put_trouble(builder, &log->counter, core_str_from_cstr(shift_text), (core_str_t){NULL, 0});
    }
}

void night_emit_troubles(rows *builder, const night_ctx *ctx) {
    night_emit_trouble_log log = {.counter = 0};
    rows_place place = {0};
    night_emit_not_read(builder, ctx, &log);
    if (ctx->shift_state != NIGHT_READ) return;
    for (uint32_t index = 0; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shift_data, &place); index++) {
        night_emit_shift_ref ref = {.place = place, .index = index};
        night_emit_gone(builder, ctx, index, &log);
        if (!night_join_bit(ctx->shift_orphan_bits, index)) continue;
        if (ctx->cal_rest > 0) night_emit_trouble_other(builder, ctx, ref, &log);
        else night_emit_once(builder, &log, &log.missing_sent, night_emit_missing_text);
    }
}

void night_emit_work(rows *builder, const night_view *view, core_str_t event_id, uint64_t bits) {
    const night_ctx *ctx = view->ctx;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (ctx->shift_state != NIGHT_READ) return;
    for (uint32_t index = 0; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shift_data, &place); index++) {
        night_slot slot = {&ctx->shift_data, place};
        if (!night_join_bit(bits, index)) continue;
        if (!core_str_eq(night_read_cell(ctx, slot, "event", digits), event_id)) continue;
        if (night_read_cell(ctx, slot, "work_words", digits).len == 0) continue;
        core_str_t shift_id = night_read_cell(ctx, slot, "id", digits);
        if (night_emit_skip_shift(view, shift_id)) continue;
        rows_begin(builder, NIGHT_SHAPE_BEFORE_MINE);
        rows_text_data(builder, NIGHT_KEY_ROW, shift_id);
        night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_TEXT, {0}, "work_words"});
    }
}

static void night_emit_known_text(rows *builder, uint16_t shape, core_str_t text, const char *unknown) {
    if (text.len == 0 || core_str_eq(text, core_str_from_cstr(unknown))) return;
    night_emit_one_text(builder, shape, text);
}

static void night_emit_known_prefixed(rows *builder, uint16_t shape, core_str_t text, const char *prefix) {
    if (text.len == 0) return;
    rows_begin(builder, shape);
    night_read_put_prefix_masked(builder, NIGHT_KEY_TEXT, core_str_from_cstr(prefix), text);
}

static bool night_emit_is_known(core_str_t text, const char *unknown) {
    return text.len > 0 && !core_str_eq(text, core_str_from_cstr(unknown));
}

static bool night_emit_line_up_due(const night_ctx *ctx, night_slot slot) {
    int32_t shown_night = 0;
    int64_t start_utc = 0;
    if (!ctx->has_now || !ctx->cal_has_night || night_read_event_is_over(ctx, slot)) return false;
    if (!night_read_parse_range(ctx->cal_night, WORDS_FIRST_DAY, WORDS_LAST_DAY, &shown_night)) return false;
    if (shown_night < words_shown_day(ctx->now_utc, VENUE_CALENDAR_UTC_OFFSET_S)) return false;
    if (!night_read_start_utc(ctx, slot, shown_night, &start_utc)) return false;
    return start_utc <= ctx->now_utc || (start_utc - ctx->now_utc) <= NIGHT_LINE_UP_WAIT_SECONDS;
}

static core_str_t night_emit_over_word(const night_ctx *ctx, night_slot slot, core_buf_t *out) {
    char digits[ROWS_DIGITS_BYTES];
    if (night_read_takes_place(ctx, slot)) return core_str_from_cstr(night_emit_over_suffix);
    core_str_t words = night_read_cell(ctx, slot, "state_words", digits);
    if (words.len == 0) return (core_str_t){NULL, 0};
    core_buf_put_str(out, core_str_from_cstr(night_emit_state_joint));
    core_buf_put_str(out, words);
    return core_buf_str(out);
}

static void night_emit_over_head(rows *builder, const night_ctx *ctx, night_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    char title_digits[ROWS_DIGITS_BYTES];
    char word[NIGHT_STATE_WORD_BYTES];
    core_buf_t out;
    core_str_t title = night_read_cell(ctx, slot, "title", title_digits);
    core_str_t time_words = night_read_cell(ctx, slot, "time_words", digits);
    if ((title.len == 0 && time_words.len == 0) || !core_buf_init(&out, word, sizeof word)) return;
    rows_begin(builder, NIGHT_SHAPE_BEFORE_HEAD);
    night_emit_text(builder, NIGHT_KEY_TITLE, title);
    if (time_words.len > 0) {
        night_read_put_suffix_cut(builder, NIGHT_KEY_TIME_WORDS, time_words, night_emit_over_word(ctx, slot, &out));
    }
}

static void night_emit_over_row(rows *builder, const night_view *view, night_slot slot) {
    const night_ctx *ctx = view->ctx;
    char digits[ROWS_DIGITS_BYTES];
    char id_digits[ROWS_DIGITS_BYTES];
    core_str_t row_id = night_read_cell(ctx, slot, "id", id_digits);
    rows_begin(builder, NIGHT_SHAPE_BEFORE);
    rows_text_data(builder, NIGHT_KEY_ROW, row_id);
    night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_LINK, {0}, "to"});
    if (!night_emit_skip_event(view, row_id)) night_emit_over_head(builder, ctx, slot);
    core_str_t line_up = night_read_cell(ctx, slot, "line_up", digits);
    if (night_emit_is_known(line_up, night_emit_no_line_up)) {
        night_emit_known_prefixed(builder, NIGHT_SHAPE_BEFORE_LINE_UP, line_up, "Line-up: ");
    }
    night_emit_work(builder, view, row_id, ctx->shift_here_bits);
}

void night_emit_over(rows *builder, const night_view *view) {
    const night_ctx *ctx = view->ctx;
    rows_data events;
    rows_place place = {0};
    if (!night_join_open_inner((night_slot){&ctx->cal_data, ctx->cal_root}, &night_cal_event_table, &events)) return;
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(&events, &place); index++) {
        night_slot slot = {&events, place};
        if (!night_join_bit(ctx->event_first_bits, index)) continue;
        if (!night_read_event_is_over(ctx, slot)) continue;
        night_emit_over_row(builder, view, slot);
    }
}

static bool night_emit_ticket_seen(const night_ctx *ctx, const rows_data *tickets, uint64_t bits, core_str_t row_id) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0; index < NIGHT_OTHER_ROWS_MAX && rows_data_next(tickets, &place); index++) {
        if (!night_join_bit(bits, index)) continue;
        if (core_str_eq(night_read_cell(ctx, (night_slot){tickets, place}, "id", digits), row_id)) return true;
    }
    return false;
}

static void night_emit_tickets(rows *builder, const night_ctx *ctx, night_slot event_slot) {
    rows_data tickets;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint64_t seen = 0;
    if (!night_join_open_inner(event_slot, &night_cal_ticket_table, &tickets)) return;
    for (uint32_t index = 0; index < NIGHT_OTHER_ROWS_MAX && rows_data_next(&tickets, &place); index++) {
        night_slot slot = {&tickets, place};
        core_str_t row_id = night_read_cell(ctx, slot, "id", digits);
        if (row_id.len == 0 || night_emit_ticket_seen(ctx, &tickets, seen, row_id)) continue;
        seen = night_join_with_bit(seen, index);
        rows_begin(builder, NIGHT_SHAPE_TICKET);
        rows_text_data(builder, NIGHT_KEY_ROW, row_id);
        night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_NAME, {0}, "name"});
        night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_PRICE_WORDS, {0}, "price_words"});
    }
}

static bool night_emit_mine(rows *builder, const night_view *view, core_str_t event_id) {
    const night_ctx *ctx = view->ctx;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    bool matched = false;
    if (ctx->shift_state != NIGHT_READ) return false;
    for (uint32_t index = 0; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shift_data, &place); index++) {
        night_slot slot = {&ctx->shift_data, place};
        if (!night_join_bit(ctx->shift_here_bits, index)) continue;
        if (!core_str_eq(night_read_cell(ctx, slot, "event", digits), event_id)) continue;
        matched = true;
        core_str_t shift_id = night_read_cell(ctx, slot, "id", digits);
        if (night_emit_skip_shift(view, shift_id)) continue;
        rows_begin(builder, NIGHT_SHAPE_MINE);
        rows_text_data(builder, NIGHT_KEY_ROW, shift_id);
        night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_TEXT, {0}, "work_words"});
    }
    return matched;
}

static void night_emit_mine_notes(rows *builder, const night_view *view, core_str_t event_id) {
    const night_ctx *ctx = view->ctx;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (ctx->shift_state != NIGHT_READ) return;
    for (uint32_t index = 0; index < NIGHT_SHIFT_ROWS_MAX && rows_data_next(&ctx->shift_data, &place); index++) {
        night_slot slot = {&ctx->shift_data, place};
        rows_data notes;
        if (!night_join_bit(ctx->shift_here_bits, index)) continue;
        if (!core_str_eq(night_read_cell(ctx, slot, "event", digits), event_id)) continue;
        if (night_join_open_inner(slot, &night_shift_note_table, &notes)) {
            night_emit_text_list(builder, view, &notes, NIGHT_SHAPE_MINE_NOTE);
        }
    }
}

static void night_emit_event_line_up(rows *builder, const night_ctx *ctx, night_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t line_up = night_read_cell(ctx, slot, "line_up", digits);
    if (core_str_eq(line_up, core_str_from_cstr(night_emit_no_line_up))) {
        if (night_emit_line_up_due(ctx, slot)) {
            night_emit_one_text(builder, NIGHT_SHAPE_LINE_UP_MISS, core_str_from_cstr(night_emit_line_up_missing));
        }
        return;
    }
    if (line_up.len > 0) {
        rows_begin(builder, NIGHT_SHAPE_FACT);
        night_read_put_prefix_masked(builder, NIGHT_KEY_TEXT, core_str_from_cstr("Line-up: "), line_up);
    }
}

static void night_emit_event_head(rows *builder, const night_ctx *ctx, night_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    char title_digits[ROWS_DIGITS_BYTES];
    core_str_t title = night_read_cell(ctx, slot, "title", title_digits);
    core_str_t time_words = night_read_cell(ctx, slot, "time_words", digits);
    if (title.len == 0 && time_words.len == 0) return;
    rows_begin(builder, NIGHT_SHAPE_EVENT_HEAD);
    night_emit_text(builder, NIGHT_KEY_TITLE, title);
    night_emit_text(builder, NIGHT_KEY_TIME_WORDS, time_words);
}

static void night_emit_event_fields(rows *builder, const night_view *view, night_slot slot, core_str_t row_id) {
    const night_ctx *ctx = view->ctx;
    char digits[ROWS_DIGITS_BYTES];
    rows_begin(builder, NIGHT_SHAPE_EVENT);
    rows_text_data(builder, NIGHT_KEY_ROW, row_id);
    night_emit_copy(builder, ctx, slot, (night_emit_copy_pair){NIGHT_KEY_LINK, {0}, "to"});
    if (!night_emit_skip_event(view, row_id)) night_emit_event_head(builder, ctx, slot);
    if (!ctx->one_night) return;
    night_emit_event_line_up(builder, ctx, slot);
    core_str_t dress = night_read_cell(ctx, slot, "dress", digits);
    if (night_emit_is_known(dress, night_emit_no_dress)) night_emit_known_prefixed(builder, NIGHT_SHAPE_FACT, dress, "Dress: ");
    night_emit_known_text(builder, NIGHT_SHAPE_BEGINNING, night_read_cell(ctx, slot, "beginning", digits), night_emit_no_text);
}

static void night_emit_event_facts(rows *builder, const night_view *view, night_slot slot) {
    rows_data notes;
    if (!view->ctx->one_night) {
        night_facts_emit(builder, view->ctx, slot);
        return;
    }
    night_emit_tickets(builder, view->ctx, slot);
    if (night_join_open_inner(slot, &night_cal_note_table, &notes)) {
        night_emit_text_list(builder, view, &notes, NIGHT_SHAPE_FACT);
    }
}

static void night_emit_event_body(rows *builder, const night_view *view, night_slot slot) {
    const night_ctx *ctx = view->ctx;
    char id_digits[ROWS_DIGITS_BYTES];
    char state_digits[ROWS_DIGITS_BYTES];
    core_str_t row_id = night_read_cell(ctx, slot, "id", id_digits);
    core_str_t state_words;
    night_emit_event_fields(builder, view, slot, row_id);
    night_emit_event_facts(builder, view, slot);
    state_words = night_read_cell(ctx, slot, "state_words", state_digits);
    if (state_words.len > 0) {
        rows_begin(builder, NIGHT_SHAPE_STATE);
        rows_text_data(builder, NIGHT_KEY_TEXT, state_words);
    }
    if (night_emit_mine(builder, view, row_id)) night_emit_mine_notes(builder, view, row_id);
}

void night_emit_events(rows *builder, const night_view *view) {
    const night_ctx *ctx = view->ctx;
    rows_data events;
    rows_place place = {0};
    if (!night_join_open_inner((night_slot){&ctx->cal_data, ctx->cal_root}, &night_cal_event_table, &events)) return;
    for (uint32_t index = 0; index < NIGHT_EVENT_ROWS_MAX && rows_data_next(&events, &place); index++) {
        night_slot slot = {&events, place};
        if (!night_join_bit(ctx->event_first_bits, index)) continue;
        if (night_read_event_is_over(ctx, slot)) continue;
        night_emit_event_body(builder, view, slot);
    }
    rows_rest(builder, NIGHT_SHAPE_EVENT, ctx->cal_rest);
}
