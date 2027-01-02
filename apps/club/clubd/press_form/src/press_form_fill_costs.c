#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/money/money/ask_money/ask_money_sheet.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"
#include "systems/money/money/view_table/view_table_sheet.h"

enum { FILL_MONTH_BYTES = 7, FILL_DATE_BYTES = 16, FILL_KEY_BYTES = 12, FILL_WORDS_CAP = 96, FILL_SHORTEST_MONTH = 28 };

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
    costs_month_input input;
    costs_month month;
    costs_gaps gaps;
    view_table_scratch scratch;
    fill_item items[COSTS_GAPS_SAVE_MAX];
    fill_vat_pick line_vat[VIEW_TABLE_COLUMNS_MAX];
    char month_text[FILL_DATE_BYTES];
    char look_bytes[PRESS_FORM_ARGS_MAX];
    int32_t last;
    uint32_t count;
    uint16_t vat;
    bool has_vat;
    uint8_t reserved;
} fill_state;

static const char FILL_CHANGED[] = "The table has changed. Look again.";
static const char FILL_EMPTY[] = "Nothing changed yet. Please fill this in.";
static const char FILL_MIXED_VAT[] = "Save lines with different VAT one at a time.";
static const char FILL_UNREADABLE[] = "The costs cannot be read now. Nothing changed.";

static bool fill_month_from_lines(const json_value_t *lines, int32_t *first) {
    core_str_t text = {0};
    int32_t day = 0;
    for (size_t index = 0; index < json_len(lines); index++) {
        if (!json_get_str(json_obj_get(json_at(lines, index), core_str_from_cstr("month_day")), &text)) return false;
        if (!eutime_day_from_text(text, &day) || !costs_month_start(day)) return false;
        if (index == 0u) *first = day;
        else if (day != *first) return false;
    }
    return json_len(lines) > 0u;
}

static bool fill_month_from_nights(const json_value_t *nights, int32_t *first) {
    core_str_t text = {0};
    int32_t day = 0;
    if (json_len(nights) == 0u) return false;
    if (!json_get_str(json_obj_get(json_at(nights, 0u), core_str_from_cstr("id")), &text)) return false;
    if (text.len < FILL_MONTH_BYTES || !eutime_day_from_text(text, &day)) return false;
    return eutime_month_from_text((core_str_t){text.ptr, FILL_MONTH_BYTES}, first);
}

static bool fill_find_month(const json_value_t *args, fill_state *state) {
    const json_value_t *lines = json_obj_get(args, core_str_from_cstr("lines"));
    const json_value_t *nights = json_obj_get(args, core_str_from_cstr("nights"));
    int32_t first = 0;
    if (!fill_month_from_lines(lines, &first) && !fill_month_from_nights(nights, &first)) return false;
    size_t written = words_date_text(first, state->month_text, sizeof state->month_text);
    if (written < FILL_MONTH_BYTES) return false;
    state->input.first = first;
    int32_t next = first + FILL_SHORTEST_MONTH;
    while (next - first < COSTS_MONTH_NIGHTS_CAP && !costs_month_start(next)) next++;
    state->last = next - 1;
    return true;
}

static bool fill_load_states(const press_form_looking *looking, fill_state *state) {
    state->input.book = clubd_page_state(looking->ports, "money.costs", sizeof(costs_book));
    state->input.venue = clubd_page_state(looking->ports, "money.venue", sizeof(money_venue_venue));
    state->input.sales = clubd_page_state(looking->ports, "money.sales_shared", sizeof(money_sales_shared_sales));
    state->input.tonight = eutime_night(looking->now_utc, MONEY_VENUE_UTC_OFFSET_S);
    return state->input.book != NULL && state->input.venue != NULL && state->input.sales != NULL;
}

static bool fill_plan_table(fill_state *state) {
    view_table_sheet_read read = {.input = &state->input, .month = &state->month, .gaps = &state->gaps,
                                  .scratch = &state->scratch, .part = VIEW_TABLE_PART_HEAD};
    costs_month_reckon(&state->input, &state->scratch.month_work, &state->month);
    costs_gaps_find(&state->input, &state->scratch.month_work, &state->gaps);
    return view_table_sheet_plan(&read);
}

static bool fill_line_matches(const fill_state *state, const json_value_t *row, uint32_t place) {
    uint32_t line = state->scratch.columns[place - 1u];
    const costs_line *said = &state->input.book->line[line - 1u];
    core_str_t name = {0};
    core_str_t unit = {0};
    if (!json_get_str(json_obj_get(row, core_str_from_cstr("name")), &name)) return false;
    if (!json_get_str(json_obj_get(row, core_str_from_cstr("unit")), &unit)) return false;
    if (!core_str_eq(name, (core_str_t){said->name, said->name_bytes})) return false;
    return core_str_eq(unit, core_str_from_cstr(view_table_unit(state->input.book, line)));
}

static bool fill_record_vat(const json_value_t *row, fill_vat_pick *pick) {
    int64_t value = 0;
    if (!json_get_i64(json_obj_get(row, core_str_from_cstr("vat")), &value)) return true;
    if (value < 0 || value > 100) return false;
    pick->has_vat = true;
    pick->vat = (uint16_t)(value * 100);
    return true;
}

static bool fill_check_columns(const json_value_t *args, fill_state *state) {
    const json_value_t *lines = json_obj_get(args, core_str_from_cstr("lines"));
    bool seen[VIEW_TABLE_COLUMNS_MAX] = {0};
    if (json_len(lines) != state->scratch.column_count) return false;
    for (size_t index = 0; index < json_len(lines); index++) {
        const json_value_t *row = json_at(lines, index);
        int64_t place = 0;
        if (!json_get_i64(json_obj_get(row, core_str_from_cstr("place")), &place)) return false;
        if (place < 1 || (uint64_t)place > state->scratch.column_count || seen[place - 1]) return false;
        if (!fill_line_matches(state, row, (uint32_t)place) || !fill_record_vat(row, &state->line_vat[place - 1])) return false;
        seen[place - 1] = true;
    }
    return true;
}

static void fill_add_night_cell(fill_state *state, core_str_t date, int32_t day, uint32_t col, const json_value_t *value) {
    uint32_t line = state->scratch.columns[col];
    uint32_t slot = state->count++;
    if (slot >= COSTS_GAPS_SAVE_MAX) return;
    state->items[slot] = (fill_item){.value = value, .date = date, .line = line, .day = day,
                                     .vat = state->line_vat[col].vat, .has_vat = state->line_vat[col].has_vat,
                                     .is_money = strcmp(view_table_unit(state->input.book, line), "money") == 0};
}

static bool fill_collect_nights(const json_value_t *args, fill_state *state) {
    const json_value_t *nights = json_obj_get(args, core_str_from_cstr("nights"));
    char key[FILL_KEY_BYTES];
    for (size_t index = 0; index < json_len(nights); index++) {
        const json_value_t *row = json_at(nights, index);
        core_str_t id = {0};
        int32_t day = 0;
        if (!json_get_str(json_obj_get(row, core_str_from_cstr("id")), &id) || !eutime_day_from_text(id, &day)) return false;
        if (day < state->input.first || day > state->last) return false;
        for (uint32_t col = 0; col < state->scratch.column_count; col++) {
            (void)snprintf(key, sizeof key, "number_%u", col + 1u);
            const json_value_t *value = json_obj_get(row, core_str_from_cstr(key));
            if (value != NULL && json_type(value) != JSON_NULL) fill_add_night_cell(state, id, day, col, value);
        }
    }
    return true;
}

static bool fill_parse_bill_id(core_str_t id, uint32_t *line) {
    uint32_t value = 0;
    if (id.len < 6u || memcmp(id.ptr, "bill-", 5u) != 0) return false;
    for (size_t index = 5u; index < id.len; index++) {
        if (id.ptr[index] < '0' || id.ptr[index] > '9' || value > 1000u) return false;
        value = value * 10u + (uint32_t)(id.ptr[index] - '0');
    }
    *line = value;
    return value > 0u;
}

static bool fill_collect_bills(const json_value_t *args, fill_state *state) {
    const json_value_t *bills = json_obj_get(args, core_str_from_cstr("bills"));
    for (size_t index = 0; index < json_len(bills); index++) {
        const json_value_t *row = json_at(bills, index);
        core_str_t id = {0};
        uint32_t line = 0;
        fill_vat_pick pick = {0};
        const json_value_t *amount = json_obj_get(row, core_str_from_cstr("amount"));
        if (!json_get_str(json_obj_get(row, core_str_from_cstr("id")), &id) || !fill_parse_bill_id(id, &line)) return false;
        if (line > state->input.book->n_lines || state->input.book->line[line - 1u].how != MONEY_COSTS_PER_MONTH) return false;
        if (!fill_record_vat(row, &pick)) return false;
        if (amount == NULL || json_type(amount) == JSON_NULL) continue;
        uint32_t slot = state->count++;
        if (slot < COSTS_GAPS_SAVE_MAX) {
            state->items[slot] = (fill_item){.value = amount, .line = line, .day = state->input.first,
                                             .vat = pick.vat, .has_vat = pick.has_vat, .is_bill = true, .is_money = true};
        }
    }
    return true;
}

static bool fill_check_one_vat(fill_state *state, const fill_item *item) {
    costs_fit_ask ask = {.book = state->input.book, .venue = state->input.venue, .line = item->line,
                         .day = item->day, .month_last = state->last};
    uint16_t known_vat = 0;
    bool known = costs_gaps_vat_of(&ask, &known_vat, NULL);
    if (!known && item->has_vat) {
        if (state->has_vat && state->vat != item->vat) return false;
        state->has_vat = true;
        state->vat = item->vat;
    } else if (known && state->has_vat && known_vat != state->vat) {
        return false;
    }
    return true;
}

static bool fill_pick_vat(fill_state *state) {
    for (uint32_t index = 0; index < state->count; index++) {
        if (!fill_check_one_vat(state, &state->items[index])) return false;
    }
    for (uint32_t index = 0; index < state->count; index++) {
        costs_fit_ask ask = {.book = state->input.book, .venue = state->input.venue, .line = state->items[index].line,
                             .day = state->items[index].day, .month_last = state->last};
        uint16_t known_vat = 0;
        if (costs_gaps_vat_of(&ask, &known_vat, NULL) && state->has_vat && known_vat != state->vat) return false;
    }
    return true;
}

static bool fill_write_row(json_writer_t *writer, const fill_state *state, const fill_item *item) {
    const costs_line *said = &state->input.book->line[item->line - 1u];
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("line"));
    json_w_string(writer, (core_str_t){said->name, said->name_bytes});
    if (!item->is_bill) {
        json_w_key(writer, core_str_from_cstr("date"));
        json_w_string(writer, item->date);
    }
    json_w_key(writer, core_str_from_cstr(item->is_money ? "amount" : "number"));
    core_str_t number = {0};
    if (!json_number_text(item->value, &number)) return false;
    json_w_number_text(writer, number);
    json_w_end_object(writer);
    return json_w_ok(writer);
}

static bool fill_write_payload(const press_form_looking *looking, const fill_state *state, core_buf_t *out, bool confirm, int64_t seen) {
    json_writer_t writer;
    core_str_t reason = {0};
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
    if (state->has_vat) {
        json_w_key(&writer, core_str_from_cstr("vat"));
        json_w_u64(&writer, state->vat / 100u);
    }
    if (json_get_str(json_obj_get(looking->args, core_str_from_cstr("reason")), &reason) && reason.len > 0u) {
        json_w_key(&writer, core_str_from_cstr("reason"));
        json_w_string(&writer, reason);
    }
    if (confirm) {
        json_w_key(&writer, core_str_from_cstr("confirm"));
        json_w_bool(&writer, true);
        json_w_key(&writer, core_str_from_cstr("seen"));
        json_w_u64(&writer, (uint64_t)seen);
    }
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

static bool fill_refuse_too_many(const press_form_looking *looking, uint32_t count) {
    char words[FILL_WORDS_CAP];
    int written = snprintf(words, sizeof words, "One save takes 24. You have filled in %u.", count);
    if (written < 0 || (size_t)written >= sizeof words) return false;
    return press_form_look_refuse(looking, words);
}

static bool fill_run_check(const press_form_looking *looking, fill_state *state) {
    press_form_room *room = looking->room;
    core_buf_t payload;
    ask_money_sheet_gap filled;
    core_buf_start(&payload, state->look_bytes, sizeof state->look_bytes);
    if (!fill_write_payload(looking, state, &payload, false, 0)) return press_form_look_refuse(looking, FILL_UNREADABLE);
    const ask_money_sheet_read read = {.book = state->input.book, .venue = state->input.venue, .sales = state->input.sales,
                                       .arena = &room->arena, .text = &room->words, .arguments = core_buf_str(&payload),
                                       .person = looking->person, .today = state->input.tonight};
    ask_money_sheet_rc found = ask_money_sheet_fill_costs(&read, &filled);
    if (found == ASK_MONEY_SHEET_UNREADABLE) return press_form_look_refuse(looking, FILL_UNREADABLE);
    if (found != ASK_MONEY_SHEET_STANDS) return false;
    room->sets_replaces = true;
    return fill_write_payload(looking, state, &room->sets, true, filled.seen);
}

bool press_form_fill_costs_look(const press_form_looking *looking) {
    fill_state *state = core_arena_alloc(&looking->room->arena, sizeof *state, _Alignof(fill_state));
    if (state == NULL) return press_form_look_refuse(looking, FILL_UNREADABLE);
    memset(state, 0, sizeof *state);
    if (!fill_load_states(looking, state)) return press_form_look_refuse(looking, FILL_UNREADABLE);
    if (!fill_find_month(looking->args, state) || !fill_plan_table(state) || !fill_check_columns(looking->args, state)) {
        return press_form_look_refuse(looking, FILL_CHANGED);
    }
    if (!fill_collect_nights(looking->args, state) || !fill_collect_bills(looking->args, state)) {
        return press_form_look_refuse(looking, FILL_CHANGED);
    }
    if (state->count == 0u) return press_form_look_refuse(looking, FILL_EMPTY);
    if (state->count > COSTS_GAPS_SAVE_MAX) return fill_refuse_too_many(looking, state->count);
    if (!fill_pick_vat(state)) return press_form_look_refuse(looking, FILL_MIXED_VAT);
    return fill_run_check(looking, state);
}
