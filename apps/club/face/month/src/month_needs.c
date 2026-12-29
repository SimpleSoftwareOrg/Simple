#include "apps/club/face/month/src/month_internal.h"
#include "lib/base/core/buf.h"

enum {
    MONTH_DUE_MAX = 40,
    MONTH_DUE_READ_CAP = 80,
    MONTH_DUE_SLOTS = 64,
    MONTH_DUE_MASK = MONTH_DUE_SLOTS - 1,
    MONTH_NEED_BYTES = 32,
    MONTH_STATE_BYTES = 64
};

typedef struct month_due_slot {
    uint16_t start;
    uint16_t end;
} month_due_slot;

typedef struct month_due_table {
    const rows_data *data;
    month_due_slot *slots;
} month_due_table;

static const char month_line_up_missing[] = "Line-up missing";
static const char month_line_up_later_missing[] = "\xc2\xb7 Line-up missing";
static const char month_line_up_suffix[] = ", line-up missing";
static const char month_warning_tone[] = "warning";

static uint32_t month_due_hash(core_str_t text) {
    uint32_t hash = UINT32_C(2166136261);
    for (size_t index = 0; index < text.len; index++) {
        hash ^= (unsigned char)text.ptr[index];
        hash *= UINT32_C(16777619);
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
            table->slots[slot_index] = (month_due_slot){.start = place.start & UINT16_MAX, .end = place.end & UINT16_MAX};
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
        core_str_t event_id = rows_data_text(coming->data, place, core_str_from_cstr("event"), digits);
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
    if (!month_read_ready(ask->due_state, ask->due) || coming->count == 0u) return;
    if (month_due_collect(&table) == 0u) return;
    month_due_scan_coming(&table, coming, head);
}

bool month_due_is_marked(uint64_t due_bits, uint32_t index) {
    return index < MONTH_COMING_MAX && (due_bits & (UINT64_C(1) << index)) != 0u;
}

void month_emit_need(rows *builder, uint32_t due_nights) {
    char place[MONTH_NEED_BYTES];
    core_buf_t out;
    if (due_nights == 0u) return;
    if (!core_buf_init(&out, place, sizeof place)) return;
    core_buf_put_u64(&out, due_nights);
    core_buf_put_str(&out, core_str_from_cstr(due_nights == 1u ? " needs you" : " need you"));
    rows_begin(builder, MONTH_SHAPE_NEED);
    rows_text_data(builder, MONTH_KEY_ROW, core_str_from_cstr("need"));
    rows_text_data(builder, MONTH_KEY_TEXT, core_buf_str(&out));
}

void month_emit_entry_state(rows *builder, core_str_t state_words, bool is_due) {
    char place[MONTH_STATE_BYTES];
    core_buf_t out;
    if (!is_due) {
        rows_text_data(builder, MONTH_KEY_STATE, state_words);
        return;
    }
    if (state_words.len == 0u) {
        rows_text_data(builder, MONTH_KEY_STATE, core_str_from_cstr(month_line_up_missing));
    } else if (core_buf_init(&out, place, sizeof place)) {
        core_buf_put_str(&out, state_words);
        core_buf_put_str(&out, core_str_from_cstr(month_line_up_suffix));
        rows_text_data(builder, MONTH_KEY_STATE, core_buf_str(&out));
    }
    rows_text_data(builder, MONTH_KEY_TONE, core_str_from_cstr(month_warning_tone));
}

void month_emit_later_miss(rows *builder, bool is_due) {
    rows_text_data(builder, MONTH_KEY_MISS,
                   core_str_from_cstr(is_due ? month_line_up_later_missing : ""));
}
