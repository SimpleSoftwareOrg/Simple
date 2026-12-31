#include "apps/club/face/month/src/month_internal.h"
#include "lib/base/core/narrow.h"

enum {
    MONTH_DUE_MAX = 40,
    MONTH_DUE_READ_CAP = 80,
    MONTH_DUE_SLOTS = 64,
    MONTH_DUE_MASK = MONTH_DUE_SLOTS - 1
};

static const uint32_t month_fnv_offset_basis = 2166136261u;
static const uint32_t month_fnv_prime = 16777619u;

typedef struct month_due_slot {
    uint16_t start;
    uint16_t end;
} month_due_slot;

typedef struct month_due_table {
    const rows_data *data;
    month_due_slot *slots;
} month_due_table;

static uint32_t month_due_hash(core_str_t text) {
    uint32_t hash = month_fnv_offset_basis;
    for (size_t index = 0; index < text.len; index++) {
        hash ^= (unsigned char)text.ptr[index];
        hash *= month_fnv_prime;
    }
    return hash;
}

static core_str_t month_due_slot_id(const month_due_table *table, month_due_slot slot, char digits[ROWS_DIGITS_BYTES]) {
    rows_place place = {.start = slot.start, .end = slot.end};
    return rows_data_text(table->data, place, core_str_from_cstr("id"), digits);
}

static bool month_due_insert(month_due_table *table, rows_place place, core_str_t row_id) {
    char digits[ROWS_DIGITS_BYTES];
    uint32_t slot_index = month_due_hash(row_id) & MONTH_DUE_MASK;
    for (uint32_t probe = 0; probe < MONTH_DUE_SLOTS; probe++) {
        month_due_slot entry = table->slots[slot_index];
        if (entry.end == 0u) {
            uint16_t start = 0;
            uint16_t end = 0;
            if (!core_narrow_u16(place.start, &start) || !core_narrow_u16(place.end, &end)) return false;
            table->slots[slot_index] = (month_due_slot){.start = start, .end = end};
            return true;
        }
        if (core_str_eq(month_due_slot_id(table, entry, digits), row_id)) return false;
        slot_index = (slot_index + 1u) & MONTH_DUE_MASK;
    }
    return false;
}

static bool month_due_has(const month_due_table *table, core_str_t event_id) {
    char digits[ROWS_DIGITS_BYTES];
    uint32_t slot_index = month_due_hash(event_id) & MONTH_DUE_MASK;
    for (uint32_t probe = 0; probe < MONTH_DUE_SLOTS; probe++) {
        month_due_slot entry = table->slots[slot_index];
        if (entry.end == 0u) return false;
        if (core_str_eq(month_due_slot_id(table, entry, digits), event_id)) return true;
        slot_index = (slot_index + 1u) & MONTH_DUE_MASK;
    }
    return false;
}

static uint32_t month_due_collect(month_due_table *table) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint32_t inserted = 0;
    uint32_t visited = 0;
    while (inserted < MONTH_DUE_MAX && visited < MONTH_DUE_READ_CAP && rows_data_next(table->data, &place)) {
        visited += 1u;
        if (place.end <= place.start || place.start > UINT16_MAX || place.end > UINT16_MAX) continue;
        core_str_t row_id = rows_data_text(table->data, place, core_str_from_cstr("id"), digits);
        if (row_id.len == 0u) continue;
        if (month_due_insert(table, place, row_id)) inserted += 1u;
    }
    return inserted;
}

static void month_due_scan_coming(const month_due_table *table, const month_list *coming, month_coming_head *head) {
    char digits[ROWS_DIGITS_BYTES];
    int32_t last_day = 0;
    for (uint32_t index = 0; index < coming->count && index < MONTH_COMING_MAX; index++) {
        rows_place place = month_place_of(coming->items[index]);
        core_str_t event_id = rows_data_text(coming->data, place, core_str_from_cstr("id"), digits);
        if (!month_due_has(table, event_id)) continue;
        head->due_bits |= UINT64_C(1) << index;
        if (coming->items[index].day != last_day) {
            head->due_nights += 1u;
            last_day = coming->items[index].day;
        }
    }
}

void month_mark_due(const month_ask *ask, const month_list *coming, month_coming_head *head) {
    month_due_slot slots[MONTH_DUE_SLOTS] = {0};
    month_due_table table = {.data = ask->due, .slots = slots};
    head->due_bits = 0u;
    head->due_nights = 0u;
    head->due_read = month_read_ready(ask->due_state, ask->due);
    if (!head->due_read || coming->count == 0u) return;
    if (month_due_collect(&table) == 0u) return;
    month_due_scan_coming(&table, coming, head);
}

bool month_due_is_marked(uint64_t due_bits, uint32_t index) {
    return index < MONTH_COMING_MAX && (due_bits & (UINT64_C(1) << index)) != 0u;
}
