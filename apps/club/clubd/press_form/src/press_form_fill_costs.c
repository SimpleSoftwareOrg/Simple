#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/money/money/ask_money/ask_money_sheet.h"

enum {
    FILL_MONTH_BYTES = 7,
    FILL_DAY_BYTES = 10,
    FILL_DATE_BYTES = 16,
    FILL_KEY_BYTES = 12,
    FILL_WORDS_CAP = 160,
    FILL_SHORTEST_MONTH = 28,
    FILL_BILL_PREFIX_BYTES = 5,
    FILL_BILL_ID_MIN = 6,
    FILL_BILL_MAX = 1000,
    FILL_BILL_ID_MAX = 10009,
    FILL_TEN = 10,
    FILL_HUNDRED = 100,
    FILL_MONTHS = 12,
    FILL_HEAD_ID_BYTES = ASK_MONEY_SHEET_HEAD_ID_BYTES - 1,
    FILL_HEAD_TAIL_BYTES = FILL_HEAD_ID_BYTES - FILL_DAY_BYTES,
    FILL_MULTI_EVENT_MIN = 2
};

typedef struct fill_item {
    const json_value_t *value;
    core_str_t date;
    uint32_t line;
    int32_t day;
    uint16_t vat;
    bool is_bill;
    bool is_money;
    bool has_vat;
} fill_item;

typedef struct fill_vat_pick {
    bool has_vat;
    uint16_t vat;
} fill_vat_pick;

typedef struct fill_state {
    ask_money_sheet_read sheet;
    ask_money_sheet_table_plan table;
    fill_item items[ASK_MONEY_SHEET_SAVE_MAX];
    fill_vat_pick line_vat[ASK_MONEY_SHEET_COLUMNS_MAX];
    char month_text[FILL_DATE_BYTES];
    char look_bytes[PRESS_FORM_ARGS_MAX];
    int32_t first;
    int32_t last;
    uint32_t count;
    uint16_t vat;
    bool has_vat;
    uint8_t reserved;
} fill_state;

typedef struct fill_night_spot {
    core_str_t date;
    int32_t day;
    uint32_t col;
} fill_night_spot;

static const char FILL_CHANGED[] = "The table has changed. Look again.";
static const char FILL_EMPTY[] = "Nothing changed yet. Please fill this in.";
static const char FILL_MIXED_VAT[] = "Save lines with different VAT one at a time.";
static const char FILL_UNREADABLE[] = "The costs cannot be read now. Nothing changed.";

static bool fill_month_from_lines(const json_value_t *lines, int32_t *first) {
    core_str_t identity = {0};
    int32_t day = 0;
    if (json_len(lines) != 1u) return false;
    if (!json_get_str(json_obj_get(json_at(lines, 0u), core_str_from_cstr("id")), &identity)) return false;
    if (identity.len < FILL_DAY_BYTES || !eutime_day_from_text((core_str_t){identity.ptr, FILL_DAY_BYTES}, &day)) return false;
    if (!costs_month_start(day)) return false;
    *first = day;
    return true;
}

static bool fill_month_from_nights(const json_value_t *nights, int32_t *first) {
    core_str_t text = {0};
    int32_t day = 0;
    if (json_len(nights) == 0u) return false;
    if (!json_get_str(json_obj_get(json_at(nights, 0u), core_str_from_cstr("id")), &text)) return false;
    if (text.len < FILL_DAY_BYTES || !eutime_day_from_text((core_str_t){text.ptr, FILL_DAY_BYTES}, &day)) return false;
    return eutime_month_from_text((core_str_t){text.ptr, FILL_MONTH_BYTES}, first);
}

static bool fill_find_month(const json_value_t *args, fill_state *state) {
    const json_value_t *lines = json_obj_get(args, core_str_from_cstr("lines"));
    const json_value_t *nights = json_obj_get(args, core_str_from_cstr("nights"));
    int32_t first = 0;
    if (!fill_month_from_lines(lines, &first) && !fill_month_from_nights(nights, &first)) return false;
    size_t written = words_date_text(first, state->month_text, sizeof state->month_text);
    if (written < FILL_MONTH_BYTES) return false;
    state->first = first;
    int32_t next = first + FILL_SHORTEST_MONTH;
    while (next - first < ASK_MONEY_SHEET_NIGHTS_MAX && !costs_month_start(next)) next++;
    state->last = next - 1;
    return true;
}

static bool fill_load_states(const press_form_looking *looking, fill_state *state) {
    state->sheet = (ask_money_sheet_read){
        .book = clubd_page_state(looking->ports, "money.costs", sizeof(costs_book)),
        .venue = clubd_page_state(looking->ports, "money.venue", sizeof(money_venue_venue)),
        .sales = clubd_page_state(looking->ports, "money.sales_shared", sizeof(money_sales_shared_sales)),
        .arena = &looking->room->arena, .text = &looking->room->words,
        .person = looking->person, .today = eutime_night(looking->now_utc, MONEY_VENUE_UTC_OFFSET_S)};
    return state->sheet.book != NULL && state->sheet.venue != NULL && state->sheet.sales != NULL;
}

static bool fill_read_vat_value(const json_value_t *row, const char *key, fill_vat_pick *pick) {
    int64_t value = 0;
    uint16_t hundredths = 0u;
    if (!json_get_i64(json_obj_get(row, core_str_from_cstr(key)), &value)) return true;
    if (value < 0 || value > FILL_HUNDRED) return false;
    if (!core_narrow_u16((uint64_t)value * FILL_HUNDRED, &hundredths)) return false;
    pick->has_vat = true;
    pick->vat = hundredths;
    return true;
}

static bool fill_make_col_key(char out[FILL_KEY_BYTES], const char *prefix, uint32_t col) {
    core_buf_t buf;
    if (!core_buf_init(&buf, out, FILL_KEY_BYTES - 1u)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(prefix));
    core_buf_put_u64(&buf, col + 1u);
    if (core_buf_overflow(&buf)) return false;
    out[core_buf_len(&buf)] = '\0';
    return true;
}

static bool fill_record_vat(const json_value_t *row, fill_vat_pick *pick) {
    return fill_read_vat_value(row, "vat", pick);
}

static bool fill_record_vat_col(const json_value_t *row, uint32_t col, fill_vat_pick *pick) {
    char key[FILL_KEY_BYTES];
    if (!fill_make_col_key(key, "vat_", col)) return false;
    return fill_read_vat_value(row, key, pick);
}

static bool fill_check_columns(const json_value_t *args, fill_state *state) {
    const json_value_t *lines = json_obj_get(args, core_str_from_cstr("lines"));
    core_str_t identity = {0};
    if (json_len(lines) != 1u) return false;
    const json_value_t *row = json_at(lines, 0u);
    if (!json_get_str(json_obj_get(row, core_str_from_cstr("id")), &identity)) return false;
    if (!core_str_eq(identity, core_str_from_cstr(state->table.head_id))) return false;
    for (uint32_t col = 0u; col < ASK_MONEY_SHEET_COLUMNS_MAX; col++) {
        fill_vat_pick pick = {0};
        if (!fill_record_vat_col(row, col, &pick)) return false;
        if (col >= state->table.count && pick.has_vat) return false;
        if (col < state->table.count) state->line_vat[col] = pick;
    }
    return true;
}

static bool fill_flag_true(const json_value_t *row, const char *key) {
    bool shown = false;
    return json_get_bool(json_obj_get(row, core_str_from_cstr(key)), &shown) && shown;
}

static void fill_put_short_day(core_buf_t *out, int32_t day) {
    static const char *const months[FILL_MONTHS] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    eutime_date parts = eutime_date_of_day(day);
    if (parts.day <= 0 || parts.month < 1 || parts.month > FILL_MONTHS) return;
    core_buf_put_u64(out, (uint64_t)parts.day);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(months[parts.month - 1]));
}

static void fill_put_line_name(core_buf_t *out, const costs_book *book, uint32_t line) {
    if (line == 0u || line > book->n_lines || line > COSTS_LINES_CAP) return;
    const costs_line *said = &book->line[line - 1u];
    uint16_t length = said->name_bytes < MONEY_COSTS_NAME_MAX ? said->name_bytes : MONEY_COSTS_NAME_MAX;
    core_buf_put(out, said->name, length);
}

static bool fill_refuse_filled(const press_form_looking *looking, const costs_book *book, uint32_t line, int32_t day) {
    char words[FILL_WORDS_CAP];
    core_buf_t out;
    if (!core_buf_init(&out, words, sizeof words - 1u)) return press_form_look_refuse(looking, FILL_CHANGED);
    fill_put_line_name(&out, book, line);
    core_buf_put_str(&out, core_str_from_cstr(" on "));
    fill_put_short_day(&out, day);
    core_buf_put_str(&out, core_str_from_cstr(" has been filled meanwhile. Nothing changed. Look again."));
    if (core_buf_overflow(&out)) return press_form_look_refuse(looking, FILL_CHANGED);
    words[core_buf_len(&out)] = '\0';
    return press_form_look_refuse(looking, words);
}

static bool fill_cell_missing_now(const fill_state *state, uint32_t col, int32_t day) {
    if (col >= state->table.count || day < state->first || day > state->last) return false;
    uint32_t offset = (uint32_t)(day - state->first);
    if (offset >= ASK_MONEY_SHEET_NIGHTS_MAX) return false;
    return ((state->table.missing_nights[col] >> offset) & UINT32_C(1)) != 0u;
}

static bool fill_bill_missing_now(const fill_state *state, uint32_t line) {
    if (line == 0u || line > state->sheet.book->n_lines || line > COSTS_LINES_CAP) return false;
    if (state->sheet.book->line[line - 1u].how != MONEY_COSTS_PER_MONTH) return false;
    return ((state->table.missing_bills >> (line - 1u)) & UINT64_C(1)) != 0u;
}

static void fill_add_night_cell(fill_state *state, const fill_night_spot *spot, const json_value_t *value) {
    uint32_t slot = state->count;
    state->count++;
    if (slot >= ASK_MONEY_SHEET_SAVE_MAX) return;
    state->items[slot] = (fill_item){.value = value, .date = spot->date, .line = state->table.line[spot->col], .day = spot->day,
                                     .vat = state->line_vat[spot->col].vat, .has_vat = state->line_vat[spot->col].has_vat,
                                     .is_money = strcmp(state->table.unit[spot->col], "money") == 0};
}

static bool fill_refuse_events(const press_form_looking *looking, int32_t day, uint8_t events) {
    char words[FILL_WORDS_CAP];
    core_buf_t out;
    if (!core_buf_init(&out, words, sizeof words - 1u)) return press_form_look_refuse(looking, FILL_CHANGED);
    fill_put_short_day(&out, day);
    core_buf_put_str(&out, core_str_from_cstr(" has "));
    core_buf_put_u64(&out, events);
    core_buf_put_str(&out, core_str_from_cstr(" events: enter it on the page of the event."));
    if (core_buf_overflow(&out)) return press_form_look_refuse(looking, FILL_CHANGED);
    words[core_buf_len(&out)] = '\0';
    return press_form_look_refuse(looking, words);
}

static bool fill_multi_event_cell(const fill_state *state, uint32_t col, int32_t day, uint8_t *events) {
    uint32_t line = state->table.line[col];
    uint32_t offset = (uint32_t)(day - state->first);
    if (line == 0u || line > state->sheet.book->n_lines || offset >= ASK_MONEY_SHEET_NIGHTS_MAX) return false;
    if (state->sheet.book->line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) return false;
    *events = state->table.live_events[offset];
    return *events >= FILL_MULTI_EVENT_MIN;
}

static bool fill_night_cell(const press_form_looking *looking, fill_state *state, const json_value_t *row, const fill_night_spot *spot) {
    char num_key[FILL_KEY_BYTES];
    char flag_key[FILL_KEY_BYTES];
    uint8_t events = 0u;
    if (!fill_make_col_key(num_key, "number_", spot->col) || !fill_make_col_key(flag_key, "missing_", spot->col)) {
        return press_form_look_refuse(looking, FILL_CHANGED);
    }
    const json_value_t *value = json_obj_get(row, core_str_from_cstr(num_key));
    if (value == NULL || json_type(value) == JSON_NULL || !fill_flag_true(row, flag_key)) return true;
    if (spot->col >= state->table.count) return press_form_look_refuse(looking, FILL_CHANGED);
    if (!fill_cell_missing_now(state, spot->col, spot->day)) {
        return fill_refuse_filled(looking, state->sheet.book, state->table.line[spot->col], spot->day);
    }
    if (fill_multi_event_cell(state, spot->col, spot->day, &events)) return fill_refuse_events(looking, spot->day, events);
    fill_add_night_cell(state, spot, value);
    return true;
}

static bool fill_parse_night_id(core_str_t identity, const char head_id[ASK_MONEY_SHEET_HEAD_ID_BYTES], int32_t *day) {
    if (identity.len != FILL_HEAD_ID_BYTES) return false;
    if (memcmp(identity.ptr + FILL_DAY_BYTES, head_id + FILL_DAY_BYTES, FILL_HEAD_TAIL_BYTES) != 0) return false;
    return eutime_day_from_text((core_str_t){identity.ptr, FILL_DAY_BYTES}, day);
}

static bool fill_night_row(const press_form_looking *looking, fill_state *state, const json_value_t *row) {
    core_str_t identity = {0};
    int32_t day = 0;
    if (!json_get_str(json_obj_get(row, core_str_from_cstr("id")), &identity) ||
        !fill_parse_night_id(identity, state->table.head_id, &day)) {
        return press_form_look_refuse(looking, FILL_CHANGED);
    }
    if (day < state->first || day > state->last) return press_form_look_refuse(looking, FILL_CHANGED);
    for (uint32_t col = 0u; col < ASK_MONEY_SHEET_COLUMNS_MAX; col++) {
        fill_night_spot spot = {.date = (core_str_t){identity.ptr, FILL_DAY_BYTES}, .day = day, .col = col};
        if (!fill_night_cell(looking, state, row, &spot)) return false;
    }
    return true;
}

static bool fill_collect_nights(const press_form_looking *looking, fill_state *state) {
    const json_value_t *nights = json_obj_get(looking->args, core_str_from_cstr("nights"));
    for (size_t index = 0u; index < json_len(nights); index++) {
        if (!fill_night_row(looking, state, json_at(nights, index))) return false;
    }
    return true;
}

static bool fill_parse_bill_id(core_str_t identity, uint32_t *line) {
    uint64_t value = 0u;
    if (identity.len < FILL_BILL_ID_MIN || memcmp(identity.ptr, "bill-", FILL_BILL_PREFIX_BYTES) != 0) return false;
    core_str_t digits = {identity.ptr + FILL_BILL_PREFIX_BYTES, identity.len - FILL_BILL_PREFIX_BYTES};
    if (!core_parse_u64(digits, &value) || value == 0u || value > FILL_BILL_ID_MAX) return false;
    return core_narrow_u32(value, line);
}

static void fill_add_bill(fill_state *state, uint32_t line, const json_value_t *amount, const fill_vat_pick *pick) {
    uint32_t slot = state->count;
    state->count++;
    if (slot >= ASK_MONEY_SHEET_SAVE_MAX) return;
    state->items[slot] = (fill_item){.value = amount, .line = line, .day = state->first,
                                     .vat = pick->vat, .has_vat = pick->has_vat, .is_bill = true, .is_money = true};
}

static bool fill_bill_row(const press_form_looking *looking, fill_state *state, const json_value_t *row) {
    core_str_t identity = {0};
    uint32_t line = 0u;
    fill_vat_pick pick = {0};
    if (!json_get_str(json_obj_get(row, core_str_from_cstr("id")), &identity) || !fill_parse_bill_id(identity, &line)) {
        return press_form_look_refuse(looking, FILL_CHANGED);
    }
    if (line > state->sheet.book->n_lines) return press_form_look_refuse(looking, FILL_CHANGED);
    if (!fill_flag_true(row, "missing")) return true;
    const json_value_t *amount = json_obj_get(row, core_str_from_cstr("amount"));
    if (amount == NULL || json_type(amount) == JSON_NULL) return true;
    if (!fill_bill_missing_now(state, line)) return fill_refuse_filled(looking, state->sheet.book, line, state->first);
    if (!fill_record_vat(row, &pick)) return press_form_look_refuse(looking, FILL_CHANGED);
    fill_add_bill(state, line, amount, &pick);
    return true;
}

static bool fill_collect_bills(const press_form_looking *looking, fill_state *state) {
    const json_value_t *bills = json_obj_get(looking->args, core_str_from_cstr("bills"));
    for (size_t index = 0u; index < json_len(bills); index++) {
        if (!fill_bill_row(looking, state, json_at(bills, index))) return false;
    }
    return true;
}

static bool fill_pick_vat(fill_state *state) {
    for (uint32_t index = 0; index < state->count; index++) {
        uint16_t known_vat = 0;
        bool known = ask_money_sheet_line_vat(&state->sheet, state->items[index].line, state->items[index].day, &known_vat);
        if (!known && state->items[index].has_vat) {
            if (state->has_vat && state->vat != state->items[index].vat) return false;
            state->has_vat = true;
            state->vat = state->items[index].vat;
        }
    }
    for (uint32_t index = 0; index < state->count; index++) {
        uint16_t known_vat = 0;
        if (ask_money_sheet_line_vat(&state->sheet, state->items[index].line, state->items[index].day, &known_vat) &&
            state->has_vat && known_vat != state->vat) {
            return false;
        }
    }
    return true;
}

static bool fill_write_row(json_writer_t *writer, const fill_state *state, const fill_item *item) {
    const costs_line *said = &state->sheet.book->line[item->line - 1u];
    core_str_t number = {0};
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("line"));
    json_w_string(writer, (core_str_t){said->name, said->name_bytes});
    if (!item->is_bill) {
        json_w_key(writer, core_str_from_cstr("date"));
        json_w_string(writer, item->date);
    }
    json_w_key(writer, core_str_from_cstr(item->is_money ? "amount" : "number"));
    if (!json_number_text(item->value, &number)) return false;
    json_w_number_text(writer, number);
    json_w_end_object(writer);
    return json_w_ok(writer);
}

static void fill_write_tail(const press_form_looking *looking, const fill_state *state, json_writer_t *writer, int64_t seen) {
    core_str_t reason = {0};
    if (state->has_vat) {
        json_w_key(writer, core_str_from_cstr("vat"));
        json_w_u64(writer, state->vat / FILL_HUNDRED);
    }
    if (json_get_str(json_obj_get(looking->args, core_str_from_cstr("reason")), &reason) && reason.len > 0u) {
        json_w_key(writer, core_str_from_cstr("reason"));
        json_w_string(writer, reason);
    }
    if (seen < 0) return;
    json_w_key(writer, core_str_from_cstr("confirm"));
    json_w_bool(writer, true);
    json_w_key(writer, core_str_from_cstr("seen"));
    json_w_u64(writer, (uint64_t)seen);
}

static bool fill_write_payload(const press_form_looking *looking, const fill_state *state, core_buf_t *out, int64_t seen) {
    json_writer_t writer;
    json_w_start(&writer, out);
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("month"));
    json_w_string(&writer, (core_str_t){state->month_text, FILL_MONTH_BYTES});
    json_w_key(&writer, core_str_from_cstr("rows"));
    json_w_begin_array(&writer);
    for (uint32_t index = 0; index < state->count; index++) {
        if (!fill_write_row(&writer, state, &state->items[index])) return false;
    }
    json_w_end_array(&writer);
    fill_write_tail(looking, state, &writer, seen);
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

static bool fill_refuse_too_many(const press_form_looking *looking, uint32_t count) {
    char words[FILL_WORDS_CAP];
    core_buf_t out;
    if (!core_buf_init(&out, words, sizeof words - 1u)) return false;
    core_buf_put_str(&out, core_str_from_cstr("One save takes 24. You have filled in "));
    core_buf_put_u64(&out, count);
    core_buf_put_char(&out, '.');
    if (core_buf_overflow(&out)) return false;
    words[core_buf_len(&out)] = '\0';
    return press_form_look_refuse(looking, words);
}

static bool fill_run_check(const press_form_looking *looking, fill_state *state) {
    core_buf_t payload;
    ask_money_sheet_gap filled;
    core_buf_start(&payload, state->look_bytes, sizeof state->look_bytes);
    if (!fill_write_payload(looking, state, &payload, -1)) return press_form_look_refuse(looking, FILL_UNREADABLE);
    state->sheet.arguments = core_buf_str(&payload);
    ask_money_sheet_rc found = ask_money_sheet_fill_costs(&state->sheet, &filled);
    if (found == ASK_MONEY_SHEET_UNREADABLE) return press_form_look_refuse(looking, FILL_UNREADABLE);
    if (found != ASK_MONEY_SHEET_STANDS) return false;
    looking->room->sets_replaces = true;
    return fill_write_payload(looking, state, &looking->room->sets, filled.seen);
}

static bool fill_prepare_table(const press_form_looking *looking, fill_state *state) {
    if (!fill_find_month(looking->args, state)) return false;
    if (!ask_money_sheet_table_columns(&state->sheet, state->first, &state->table)) return false;
    return fill_check_columns(looking->args, state);
}

bool press_form_fill_costs_look(const press_form_looking *looking) {
    fill_state *state = core_arena_alloc(&looking->room->arena, sizeof *state, _Alignof(fill_state));
    if (state == NULL) return press_form_look_refuse(looking, FILL_UNREADABLE);
    memset(state, 0, sizeof *state);
    if (!fill_load_states(looking, state)) return press_form_look_refuse(looking, FILL_UNREADABLE);
    if (!fill_prepare_table(looking, state)) return press_form_look_refuse(looking, FILL_CHANGED);
    if (!fill_collect_nights(looking, state) || !fill_collect_bills(looking, state)) return false;
    if (state->count == 0u) return press_form_look_refuse(looking, FILL_EMPTY);
    if (state->count > ASK_MONEY_SHEET_SAVE_MAX) return fill_refuse_too_many(looking, state->count);
    if (!fill_pick_vat(state)) return press_form_look_refuse(looking, FILL_MIXED_VAT);
    return fill_run_check(looking, state);
}
