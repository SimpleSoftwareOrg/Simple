#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"
#include "systems/money/books/monthcheck/tests/monthcheck_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_KINDS = 9, OPS = 14, STORED_FIRST_MAX = 24, OPS_MAX = 96, FULL_FROM = 216, HUGE_FROM = 240, AFTER_S = 20, MICROS = 1000000 };

static model_book model;

static void subject_of(fuzz_cursor *cursor, uint16_t kind, uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    uint8_t shape = monthcheck_fuzz_byte(cursor);
    int32_t month = monthcheck_fuzz_month(cursor);
    uint32_t bits = (uint32_t)month;
    uint32_t start = kind <= BOOKS_NOTIFY_FISCAL_MISSING ? 1u : 0u;
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    if (shape >= 240u) {
        fuzz_bytes(cursor, subject, BOOKS_SUBJECT_BYTES);
        return;
    }
    subject[0] = (uint8_t)(shape % 18u);
    for (uint32_t index = 0; index < sizeof bits; index++) subject[start + index] = (uint8_t)(bits >> (8u * index));
    if (kind == BOOKS_NOTIFY_CLOSED_CHANGED) subject[4] = (uint8_t)(shape % 3u);
}

static uint16_t kind_of(fuzz_cursor *cursor) {
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    if (pick < 250u) return (uint16_t)(BOOKS_NOTIFY_STATEMENT_MISSING + pick % 5u);
    return (uint16_t)(BOOKS_NOTIFY_STATEMENT_MISSING - 1u + pick % 8u);
}

static void compare_book(void) {
    const monthcheck_raises *live = &world_now()->mine.raises;
    uint32_t bits = 0;
    monthcheck_fuzz_require(live->n_ignored == model.ignored && live->n_pending_full == model.full);
    monthcheck_fuzz_require(live->full_until_s == model.full_until_s);
    for (uint32_t slot = 0; slot < MODEL_SLOTS; slot++) {
        monthcheck_pending expected;
        memset(&expected, 0, sizeof expected);
        expected.seq = model.slots[slot].seq;
        expected.kind = model.slots[slot].kind;
        expected.used = model.slots[slot].used;
        memcpy(expected.subject, model.slots[slot].subject, BOOKS_SUBJECT_BYTES);
        monthcheck_fuzz_require(memcmp(&expected, &live->pending[slot], sizeof expected) == 0);
    }
    for (uint32_t word = 0; word < MONTHCHECK_RAISED_WORDS; word++) {
        for (uint64_t value = live->raised[word]; value != 0u; value &= value - 1u) bits++;
    }
    monthcheck_fuzz_require(bits == model.raised_count);
    for (uint32_t index = 0; index < model.raised_count; index++) {
        monthcheck_fuzz_require(monthcheck_raised(live, model.raised[index].kind, model.raised[index].subject));
    }
}

static void fold_raise(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    notify_raise raise = {.kind = kind, .title_bytes = 0, .night = 0, .amount_cents = 0};
    uint64_t seq = world_now()->next_seq;
    memcpy(raise.subject, subject, BOOKS_SUBJECT_BYTES);
    (void)world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_RAISE, &raise, sizeof raise);
    model_raise(&model, seq, kind, subject);
}

static void fold_rejected(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t reason) {
    notify_rejected rejected = {.notification = 1, .kind = kind, .reason = reason, .reserved = 0};
    memcpy(rejected.subject, subject, BOOKS_SUBJECT_BYTES);
    (void)world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_REJECTED, &rejected, sizeof rejected);
    if (monthcheck_model_rejected(&model, kind, subject)) full_list_rejected(&model.full_until_s, reason, world_time_us());
}

static void fold_answer(uint8_t pick, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    notify_opened opened = {.kind = kind, .title_bytes = 0, .night = 0, .amount_cents = 0};
    books_raise_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.kind = kind;
    memcpy(refused.subject, subject, BOOKS_SUBJECT_BYTES);
    memcpy(opened.subject, subject, BOOKS_SUBJECT_BYTES);
    if (pick == 0u) {
        (void)world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_OPENED, &opened, sizeof opened);
        monthcheck_model_opened(&model, kind, subject);
        return;
    }
    (void)world_fold(WORLD_TO_MINE, BOOKS_RAISE_REFUSED, &refused, sizeof refused);
    model_release(&model, kind, subject);
}

static void raise_fold(fuzz_cursor *cursor) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    uint8_t pick = monthcheck_fuzz_byte(cursor) % 4u;
    uint16_t kind = kind_of(cursor);
    const model_slot *held = &model.slots[monthcheck_fuzz_byte(cursor) % MODEL_SLOTS];
    subject_of(cursor, kind, subject);
    if (pick != 3u && held->used != 0u && monthcheck_fuzz_byte(cursor) < 192u) {
        kind = held->kind;
        memcpy(subject, held->subject, BOOKS_SUBJECT_BYTES);
    }
    if (pick == 3u) {
        fold_raise(kind, subject);
        if (monthcheck_fuzz_byte(cursor) % 2u == 0u) fold_rejected(kind, subject, full_list_reason(monthcheck_fuzz_byte(cursor)));
        return;
    }
    if (pick == 1u) {
        fold_rejected(kind, subject, full_list_reason(monthcheck_fuzz_byte(cursor)));
        return;
    }
    fold_answer(pick, kind, subject);
}

static void time_after(fuzz_cursor *cursor) {
    world_clock_us(world_time_us() + (int64_t)monthcheck_fuzz_byte(cursor) * AFTER_S * MICROS);
}

static void tick(fuzz_cursor *cursor) {
    const world_output *output;
    notify_raise raise;
    clock_tick event = {.missed = 0, .reserved = 0};
    bool may = model_has_room(&model);
    uint32_t count;
    if (monthcheck_fuzz_byte(cursor) % 2u == 0u) time_after(cursor);
    else monthcheck_fuzz_time(cursor);
    may = may && full_list_left(model.full_until_s, world_time_us()) == 0u;
    count = world_send(BOOKS_CLOCK_TICK, &event, sizeof event);
    monthcheck_fuzz_require(count <= 1u && (may || count == 0u));
    if (count == 0u) return;
    output = world_output_at(0);
    monthcheck_fuzz_require(output->kind == MONTHCHECK_SLOT_NOTIFY_RAISE && output->length >= sizeof raise);
    memcpy(&raise, output->bytes, sizeof raise);
    monthcheck_fuzz_require(output->length == sizeof raise + raise.title_bytes && raise.title_bytes <= NOTIFY_TITLE_MAX);
    monthcheck_fuzz_require(model_books_kind(raise.kind) && model_free_pair(&model, raise.kind, raise.subject));
    fold_raise(raise.kind, raise.subject);
}

static void refusal(fuzz_cursor *cursor) {
    ev_step_refused event = {.at_seq = 40, .reason = EV_REFUSED_UNDECLARED_EMIT, .kind = 9, .emit_kind = 9};
    const model_slot *held = &model.slots[monthcheck_fuzz_byte(cursor) % MODEL_SLOTS];
    const model_slot *expected;
    books_raise_refused refused;
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    event.origin_seq = pick < 200u ? held->seq : monthcheck_fuzz_word(cursor);
    event.origin_system = pick % 16u == 0u ? (uint16_t)(MODEL_SYSTEM + 1u) : MODEL_SYSTEM;
    expected = event.origin_seq == 0u || event.origin_system != MODEL_SYSTEM ? NULL
                                                                              : model_slot_by_seq(&model, event.origin_seq);
    if (world_send(EV_KIND_STEP_REFUSED, &event, sizeof event) == 0u) {
        monthcheck_fuzz_require(expected == NULL);
        return;
    }
    monthcheck_fuzz_require(expected != NULL && world_output_at(0)->kind == BOOKS_RAISE_REFUSED);
    monthcheck_fuzz_require(world_output_at(1) == NULL && world_output_at(0)->length == sizeof refused);
    memcpy(&refused, world_output_at(0)->bytes, sizeof refused);
    monthcheck_fuzz_require(refused.kind == expected->kind && memcmp(refused.subject, expected->subject, BOOKS_SUBJECT_BYTES) == 0);
    fold_answer(2, refused.kind, refused.subject);
}

static void add_view_shifts(const monthcheck_scope *scope, const money_venue_shifts_event *event, int32_t night,
                            monthcheck_staffing *expected) {
    static money_venue_shifts_shift shown[MONEY_VENUE_PER_EVENT];
    size_t count = money_venue_shifts_view(scope->inputs->venue, event, shown, MONEY_VENUE_PER_EVENT);
    uint32_t staffed_before = expected->staffed;
    uint32_t unfixed_before = expected->unfixed;
    bool unfixed = false;
    for (size_t index = 0; index < count; index++) {
        if (shown[index].person != 0) {
            expected->staffed++;
            if (shown[index].pay_cents > 0) expected->pay_cents += shown[index].pay_cents;
        }
        if ((shown[index].flags & STAFF_ROW_TIMES_FIXED) == 0) {
            expected->unfixed++;
            unfixed = true;
        }
    }
    if (expected->staffed != staffed_before) expected->staffed_nights |= (uint32_t)1 << (night - scope->month);
    if (unfixed && (unfixed_before == 0 || night < expected->unfixed_day)) expected->unfixed_day = night;
}

static void expect_calendar(const monthcheck_scope *scope, monthcheck_staffing *expected) {
    const money_venue_venue *venue = scope->inputs->venue;
    money_venue_shifts_event event;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *known = money_venue_event_at(venue, index);
        int32_t night = money_venue_event_night(known);
        if (night < scope->month || night > scope->last_day) continue;
        if (money_venue_shifts_event_of(venue, known->core.event_id, &event)) add_view_shifts(scope, &event, night, expected);
    }
}

static bool calendar_has(const money_venue_venue *venue, const uint8_t *identity) {
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *known = money_venue_event_at(venue, index);
        if (known == NULL || known->core.brand == 0) continue;
        if (memcmp(known->core.event_id, identity, sizeof known->core.event_id) == 0) return true;
    }
    return false;
}

static void expect_left(const monthcheck_scope *scope, monthcheck_staffing *expected) {
    const money_venue_venue *venue = scope->inputs->venue;
    money_venue_shifts_event event;
    for (uint32_t index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        const money_venue_held *entry = &venue->roster.event[index];
        int32_t night;
        if (entry->state != MONEY_VENUE_ENTRY_FROZEN || calendar_has(venue, entry->identity)) continue;
        night = eutime_night(entry->start_utc, MONTHCHECK_UTC_OFFSET_S);
        if (night < scope->month || night > scope->last_day) continue;
        if (money_venue_shifts_event_of(venue, entry->identity, &event)) add_view_shifts(scope, &event, night, expected);
    }
}

static void expect_staff_month(const monthcheck_scope *scope, monthcheck_staffing *expected) {
    memset(expected, 0, sizeof *expected);
    expect_calendar(scope, expected);
    expect_left(scope, expected);
}

static void check_staffing(const monthcheck_inputs *inputs, int32_t month, const books_month_figures *figures,
                           bool has_figures) {
    monthcheck_scope scope;
    monthcheck_staffing expected;
    monthcheck_staffing actual;
    if (!monthcheck_scope_of(inputs, month, &scope)) return;
    expect_staff_month(&scope, &expected);
    monthcheck_fuzz_require(monthcheck_staffing_of(&scope, &actual));
    monthcheck_fuzz_require(actual.staffed == expected.staffed && actual.staffed_nights == expected.staffed_nights);
    monthcheck_fuzz_require(actual.unfixed == expected.unfixed && actual.unfixed_day == expected.unfixed_day);
    monthcheck_fuzz_require(actual.pay_cents == expected.pay_cents);
    if (has_figures) monthcheck_fuzz_require(figures->shift_pay_cents == expected.pay_cents);
}

static void probe(fuzz_cursor *cursor) {
    monthcheck_inputs inputs = monthcheck_world_inputs();
    static monthcheck_list list;
    static books_month_figures figures;
    int32_t month = monthcheck_fuzz_month(cursor);
    int32_t today = fuzz_day(cursor);
    bool has_figures;
    if (monthcheck_check(&inputs, month, today, &list)) {
        for (uint32_t index = 0; index < MONTHCHECK_ITEMS; index++) {
            monthcheck_fuzz_require(list.items[index].state >= MONTHCHECK_DONE && list.items[index].state <= MONTHCHECK_BEFORE_BOOKS);
        }
        monthcheck_fuzz_require(list.month_day == month && list.ready <= 1u && list.closed <= 1u);
    }
    has_figures = monthcheck_figures(&inputs, month, &figures);
    check_staffing(&inputs, month, &figures, has_figures);
}

static void run_op(fuzz_cursor *cursor, uint8_t operation) {
    if (operation < STORED_KINDS) monthcheck_stored_fold(cursor, operation);
    if (operation == STORED_KINDS) raise_fold(cursor);
    if (operation == STORED_KINDS + 1u) tick(cursor);
    if (operation == STORED_KINDS + 2u) refusal(cursor);
    if (operation == STORED_KINDS + 3u) close_request(cursor);
    if (operation == STORED_KINDS + 4u) probe(cursor);
    compare_book();
}

static void fill_months(void) {
    monthend_months *months = &world_now()->monthend.months;
    int32_t month_day = MODEL_FIRST_DAY;
    for (uint32_t row = 0; row < MODEL_MONTH_ROWS; row++) {
        months->months[row] = (monthend_month_row){.month_day = month_day, .state = MONTHEND_STATE_OPEN};
        month_day = eutime_month_next(month_day);
    }
    months->n_months = MODEL_MONTH_ROWS;
}

static void huge_counts(void) {
    bankbook_book *bank = &world_now()->bankbook.book;
    bank->n_accounts = UINT32_MAX;
    bank->n_statements = UINT32_MAX;
    bank->n_lines = UINT32_MAX;
    bank->n_closed = UINT32_MAX;
    world_now()->monthend.months.n_marks = UINT32_MAX;
    world_now()->monthend.months.n_classes = UINT32_MAX;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_cursor cursor = {.data = data, .size = size, .position = 0};
    uint8_t start = monthcheck_fuzz_byte(&cursor);
    uint8_t stored_first = start % STORED_FIRST_MAX;
    world_use(WORLD_FIRST);
    if (start / STORED_FIRST_MAX % 2u == 0u) world_reset();
    if (start / STORED_FIRST_MAX % 2u == 1u) monthcheck_fuzz_require(world_clean_month());
    if (start >= FULL_FROM) fill_months();
    if (monthcheck_fuzz_byte(&cursor) >= HUGE_FROM) huge_counts();
    monthcheck_model_reset(&model);
    for (uint8_t count = 0; count < stored_first && cursor.position < size; count++) {
        run_op(&cursor, monthcheck_fuzz_byte(&cursor) % STORED_KINDS);
    }
    for (uint32_t count = 0; count < OPS_MAX && cursor.position < size; count++) run_op(&cursor, monthcheck_fuzz_byte(&cursor) % OPS);
    return 0;
}
