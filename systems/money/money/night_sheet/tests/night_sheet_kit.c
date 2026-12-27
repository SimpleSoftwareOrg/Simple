#include "systems/money/money/night_sheet/tests/night_sheet_kit.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "systems/money/foreign/money_foreign.h"

enum { KIT_EVENT_MARK = 0x4D, KIT_TEXT_BYTES = 256, KIT_FIXED_BYTES = 64, KIT_EVENING_S = 22 * 3600, KIT_EVENT_HOURS = 7 };

static money_venue_state venue_state;
static money_sales_shared_sales sales_state;
static money_bank_bank bank_state;
static unsigned char reply_bytes[ROWS_TAIL_MAX];
static char json_text[KIT_JSON_BYTES];

void kit_reset(void) {
    memset(&venue_state, 0, sizeof venue_state);
    memset(&sales_state, 0, sizeof sales_state);
    memset(&bank_state, 0, sizeof bank_state);
}

money_venue_venue *kit_venue(void) {
    return &venue_state.venue;
}

money_sales_shared_sales *kit_sales(void) {
    return &sales_state;
}

money_bank_bank *kit_bank(void) {
    return &bank_state;
}

static bool fold(uint16_t kind, const void *payload, uint32_t length) {
    const ev_selector *selector = &money_venue_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = 1};
    bool folded = false;
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != kind) continue;
        selector->folds[index].fold(&venue_state.venue, &head, payload);
        folded = true;
    }
    return folded;
}

static void event_id(uint32_t number, uint8_t identity[MONEY_VENUE_ID_BYTES]) {
    memset(identity, 0, MONEY_VENUE_ID_BYTES);
    identity[0] = KIT_EVENT_MARK;
    memcpy(identity + 1, &number, sizeof number);
}

bool kit_event(uint32_t number, int32_t night) {
    calendar_event_set core = {0};
    event_id(number, core.event_id);
    core.start_utc = eutime_local_to_utc(night, KIT_EVENING_S, MONEY_VENUE_UTC_OFFSET_S) + (int64_t)number;
    core.end_utc = core.start_utc + (int64_t)KIT_EVENT_HOURS * KIT_HOUR_S;
    core.brand = 1;
    core.status = 1;
    core.kind = 1;
    return fold(MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core) &&
           money_venue_event_of(&venue_state.venue, core.event_id) != NULL;
}

bool kit_position(uint8_t number, const char *name, int32_t pay_cents) {
    staff_position position = {.position = number, .pay_cents = pay_cents};
    strncpy(position.name, name, sizeof position.name - 1);
    return fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &position, sizeof position);
}

bool kit_person(uint32_t person, const char *name) {
    static _Alignas(8) unsigned char bytes[KIT_FIXED_BYTES + KIT_TEXT_BYTES];
    people_added added = {.person = person, .name_bytes = strlen(name) & UINT16_MAX};
    memcpy(bytes, &added, sizeof added);
    memcpy(bytes + sizeof added, name, added.name_bytes);
    return fold(MONEY_FOREIGN_PEOPLE_ADDED, bytes, (sizeof added + added.name_bytes) & UINT32_MAX) &&
           money_venue_person_name(&venue_state.venue, person).len > 0;
}

bool kit_shift(const kit_shift_spec *spec) {
    staff_shift_row row = {.position = spec->position, .slot = spec->slot, .person = spec->person, .flags = STAFF_ROW_ADDED};
    event_id(spec->event, row.event);
    if (spec->pay_cents != KIT_ROW_DEFAULT_PAY) {
        row.flags |= STAFF_ROW_PAY_FIXED;
        row.pay_cents = spec->pay_cents;
    }
    return fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

void kit_drop(uint32_t event, uint8_t position, uint8_t slot) {
    staff_row_drop drop = {.position = position, .slot = slot};
    event_id(event, drop.event);
    (void)fold(MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, &drop, sizeof drop);
}

money_sales_shared_night *kit_night(int32_t night, uint8_t source, const kit_money *money) {
    money_sales_shared_night *record = &sales_state.nights[sales_state.n_nights++];
    *record = (money_sales_shared_night){.night = night, .source = source, .bar_cents = money->bar,
                                         .door_cents = money->door, .other_reg_cents = money->other_register,
                                         .cash_cents = money->cash, .card_cents = money->card,
                                         .other_pay_cents = money->other_pay, .tip_cents = money->tip};
    return record;
}

void kit_taken_up_to(int32_t night) {
    sales_state.taken_up_to_utc = eutime_night_start_utc(night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

void kit_terminal(int32_t night, int64_t tip_cents) {
    bank_state.night[bank_state.n_nights] = (money_bank_night){.night = night, .tip_cents = tip_cents};
    bank_state.n_nights++;
}

night_sheet_read kit_asked(int32_t night) {
    return (night_sheet_read){.sales = &sales_state, .bank = &bank_state, .venue = &venue_state.venue,
                              .now_utc = eutime_night_start_utc(night + 1, MONEY_VENUE_UTC_OFFSET_S), .night = night};
}

static core_str_t shown_as_is(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *written(const rows_table *table, uint32_t bytes) {
    static char place[KIT_TEXT_BYTES];
    rows_data data;
    rows_place row = {0};
    rows_place loose = {0};
    core_buf_t out;
    json_writer_t writer;
    static face_words told = {.base_offset_s = MONEY_VENUE_UTC_OFFSET_S};
    const rows_words words = {.place = place, .capacity = sizeof place, .shown = shown_as_is, .context = &told,
                              .told = face_words_told, .broken = core_str_from_cstr("BROKEN")};
    if (!rows_data_open(&data, reply_bytes, bytes, table) || rows_data_unnamed(&data, &loose)) return "unnamed";
    if (rows_data_idless(&data, &loose) || !rows_data_next(&data, &row)) return "no row";
    if (!core_buf_init(&out, json_text, sizeof json_text - 1) || !json_w_init(&writer, &out)) return "no room";
    if (!rows_data_write(&data, row, &words, &writer) || !json_w_done(&writer)) return "not written";
    json_text[core_buf_str(&out).len] = '\0';
    return rows_data_next(&data, &row) ? "two rows" : json_text;
}

const char *kit_income(const night_sheet_read *read) {
    uint32_t bytes = 0;
    if (!night_sheet_income_collect(read, reply_bytes, sizeof reply_bytes, &bytes)) return "refused";
    return written(&night_sheet_income_table, bytes);
}

const char *kit_shifts(const night_sheet_read *read) {
    uint32_t bytes = 0;
    if (!night_sheet_shifts_collect(read, reply_bytes, sizeof reply_bytes, &bytes)) return "refused";
    return written(&night_sheet_shifts_table, bytes);
}

bool kit_says(const char *json, const char *words) {
    return strstr(json, words) != NULL;
}

uint32_t kit_count(const char *json, const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(json, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}
