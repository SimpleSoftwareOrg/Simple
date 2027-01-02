#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"
#include "systems/money/foreign/money_foreign.h"

enum {
    RECORDED_AFTER_S = 3600,
    COUNTED_CENTS = 50000,
    EVENT_STARTS_AFTER_S = 36000,
    EVENT_HOURS_S = 21600,
    RECEIPT_AT_S = 39600,
    EVENT_MARK = 0x4D,
    POSITION = 1,
    BYTE_BITS = 8,
    NIGHT_BYTES = 4
};

static const char eik_text[] = "123456789";
static const char supplier_text[] = "Invented Drinks Ltd";
static const char number_text[] = "0000004711";

uint32_t monthcheck_world_cash(const char *night, uint8_t direction, int32_t amount) {
    money_ledger_entry_added entry;
    const money_ledger_shared_ledger *ledger = &world_now()->ledger.ledger;
    memset(&entry, 0, sizeof entry);
    entry.entry = ledger->n_entries + 1u;
    entry.night = world_day(night);
    entry.amount_cents = amount;
    entry.recorded_by = WORLD_PERSON;
    entry.direction = direction;
    entry.kind = direction == LEDGER_SHARED_IN ? LEDGER_SHARED_KIND_INCOME : LEDGER_SHARED_KIND_EXPENSE;
    entry.category = LEDGER_SHARED_CATEGORY_OPERATIONS;
    world_time(world_utc(night, WORLD_NOON + RECORDED_AFTER_S));
    if (!world_fold(WORLD_TO_LEDGER, MONEY_LEDGER_ENTRY_ADDED, &entry, sizeof entry)) return 0;
    return ledger->n_entries == entry.entry ? entry.entry : 0;
}

bool world_count(const char *night) {
    money_ledger_count_recorded count;
    const money_ledger_shared_ledger *ledger = &world_now()->ledger.ledger;
    memset(&count, 0, sizeof count);
    count.count = ledger->n_counts + 1u;
    count.night = world_day(night);
    count.counted_cents = COUNTED_CENTS;
    count.recorded_by = WORLD_PERSON;
    world_time(world_utc(night, WORLD_NOON + 2 * RECORDED_AFTER_S));
    if (!world_fold(WORLD_TO_LEDGER, MONEY_LEDGER_COUNT_RECORDED, &count, sizeof count)) return false;
    return ledger->n_counts == count.count;
}

uint32_t monthcheck_world_invoice(const world_invoice_spec *spec) {
    money_invoices_slice *slice = &world_now()->invoices.invoices;
    money_invoices_record *record;
    if (slice->n_records >= MONEY_INVOICES_CAP) return 0;
    record = &slice->records[slice->n_records];
    memset(record, 0, sizeof *record);
    record->reader_state = spec->state;
    record->kind = spec->kind;
    record->gross_cents = spec->gross;
    record->currency = spec->currency;
    record->method = INVOICES_METHOD_CASH;
    record->issued_day = world_day(spec->tax_day == NULL ? spec->seen_day : spec->tax_day);
    record->tax_day = spec->tax_day == NULL ? 0 : world_day(spec->tax_day);
    record->seen_utc = world_utc(spec->seen_day, WORLD_NOON);
    memcpy(record->eik, eik_text, sizeof eik_text - 1u);
    slice->n_records++;
    return slice->n_records;
}

static void put_text(money_invoices_slice *slice, uint32_t invoice, uint8_t slot, const char *text) {
    uint16_t length = testfit_u16(strlen(text));
    money_invoices_text *ref = &slice->records[invoice - 1u].text[slot];
    memcpy(slice->pool + slice->text_used, text, length);
    *ref = (money_invoices_text){.offset = slice->text_used, .length = length, .capacity = length};
    slice->text_used += length;
}

bool world_invoice_texts(uint32_t invoice) {
    money_invoices_slice *slice = &world_now()->invoices.invoices;
    if (invoice == 0 || invoice > slice->n_records) return false;
    put_text(slice, invoice, MONEY_INVOICES_SLOT_SUPPLIER, supplier_text);
    put_text(slice, invoice, MONEY_INVOICES_SLOT_NUMBER, number_text);
    return true;
}

bool world_receipt(const char *night, uint8_t reg, int32_t cash, int32_t card) {
    money_sales_receipt receipt;
    const money_sales_shared_sales *sales = &world_now()->sales.sales;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = sales->kept_next + sales->n_kept + 1u;
    receipt.night = world_day(night);
    receipt.complete_utc = eutime_night_start_utc(receipt.night, MONTHCHECK_UTC_OFFSET_S) + RECEIPT_AT_S;
    receipt.cash_cents = cash;
    receipt.card_cents = card;
    receipt.reg = reg;
    receipt.status = MONEY_RECEIPT_COMPLETE;
    receipt.kind = MONEY_RECEIPT_SALE;
    if (!world_fold(WORLD_TO_SALES, MONEY_SALES_RECEIPT_SET, &receipt, sizeof receipt)) return false;
    return money_sales_shared_receipt(sales, receipt.receipt) != NULL;
}

static void event_id(int32_t night, uint8_t event, uint8_t identity[MONEY_VENUE_ID_BYTES]) {
    memset(identity, 0, MONEY_VENUE_ID_BYTES);
    identity[NIGHT_BYTES] = event;
    for (uint32_t index = 0; index < NIGHT_BYTES; index++) {
        identity[index] = ((uint32_t)night >> (BYTE_BITS * index)) & UINT8_MAX;
    }
    identity[MONEY_VENUE_ID_BYTES - 1u] = EVENT_MARK;
}

static bool ensure_event(int32_t night, uint8_t event) {
    calendar_event_set core;
    memset(&core, 0, sizeof core);
    event_id(night, event, core.event_id);
    if (money_venue_event_of(&world_now()->venue.venue, core.event_id) != NULL) return true;
    core.start_utc = eutime_night_start_utc(night, MONTHCHECK_UTC_OFFSET_S) + EVENT_STARTS_AFTER_S;
    core.end_utc = core.start_utc + EVENT_HOURS_S;
    core.brand = 1;
    core.status = 1;
    core.kind = 1;
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core) &&
           money_venue_event_of(&world_now()->venue.venue, core.event_id) != NULL;
}

bool world_shift(const world_shift_spec *spec) {
    staff_shift_row row;
    int32_t night = world_day(spec->night);
    if (!ensure_event(night, spec->event)) return false;
    memset(&row, 0, sizeof row);
    event_id(night, spec->event, row.event);
    row.position = POSITION;
    row.slot = spec->slot;
    row.flags = spec->flags | STAFF_ROW_ADDED;
    row.person = spec->person;
    row.pay_cents = spec->pay;
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

bool world_event_starts_and_leaves(const char *night, uint8_t event) {
    int32_t day = world_day(night);
    int64_t begin = eutime_night_start_utc(day, MONTHCHECK_UTC_OFFSET_S) + EVENT_STARTS_AFTER_S;
    staff_frozen frozen = {.start_utc = begin, .end_utc = begin + EVENT_HOURS_S};
    calendar_drop_event left = {.event_id = {0}};
    event_id(day, event, frozen.event);
    event_id(day, event, left.event_id);
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &frozen, sizeof frozen) &&
           world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &left, sizeof left) &&
           money_venue_event_of(&world_now()->venue.venue, left.event_id) == NULL;
}

bool world_event_moves(const char *from, const char *target, uint8_t event) {
    int64_t moved = eutime_night_start_utc(world_day(target), MONTHCHECK_UTC_OFFSET_S) + EVENT_STARTS_AFTER_S;
    calendar_event_set core;
    memset(&core, 0, sizeof core);
    event_id(world_day(from), event, core.event_id);
    core.start_utc = moved;
    core.end_utc = moved + EVENT_HOURS_S;
    core.brand = 1;
    core.status = 1;
    core.kind = 1;
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core);
}

bool world_event_starts_and_moves(const char *from, const char *target, uint8_t event) {
    int32_t day = world_day(from);
    int64_t begin = eutime_night_start_utc(day, MONTHCHECK_UTC_OFFSET_S) + EVENT_STARTS_AFTER_S;
    staff_frozen frozen = {.start_utc = begin, .end_utc = begin + EVENT_HOURS_S};
    event_id(day, event, frozen.event);
    return world_fold(WORLD_TO_VENUE, MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &frozen, sizeof frozen) &&
           world_event_moves(from, target, event);
}

bool world_till_day(const char *night, uint8_t state) {
    money_costs_day_set fact = {.fact = world_now()->till_days.table.last_fact + 1u, .person = WORLD_PERSON,
                                .day = world_day(night), .state = state};
    return world_fold(WORLD_TO_TILL_DAYS, MONEY_COSTS_DAY_SET, &fact, sizeof fact);
}
