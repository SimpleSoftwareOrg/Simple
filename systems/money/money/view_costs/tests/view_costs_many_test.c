#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/money/money/view_costs/tests/view_costs_kit.h"

enum { MANY_ARENA_BYTES = 1048576, MANY_RATE = 500, MANY_STEP = 7919, MANY_CIRCLE = 9973, MANY_CREDIT = 11 };
typedef enum { MANY_SURE = 0, MANY_GUESSED, MANY_UNKNOWN, MANY_PARTLY, MANY_BELOW, MANY_KINDS } many_kind;
typedef enum { MIX_SURE = 0, MIX_ALL_KINDS, MIX_UNKNOWN, MIX_PARTLY, MIX_BELOW, MIX_UNKNOWN_FIRST, MIX_UNKNOWN_LAST, MIX_GUESSED_LAST, MIXES } many_mix;
typedef enum { LIST_LINES = 0, LIST_MORE, LIST_BELOW, LIST_MORE_BELOW, LIST_GAPS, LISTS } many_list;

static const char *const list_names[LISTS] = {"lines", "more", "below", "more_below", "gaps"};

typedef struct many_told {
    const costs_night *night;
    const json_value_t *row;
    uint32_t times[LISTS][COSTS_LINES_CAP + 1];
    int64_t cents;
    uint32_t guessed;
    bool alike;
} many_told;

static many_kind kind_of(many_mix mix, uint32_t index) {
    static const many_kind early[MIXES] = {[MIX_UNKNOWN] = MANY_UNKNOWN, [MIX_PARTLY] = MANY_PARTLY, [MIX_BELOW] = MANY_BELOW,
                                           [MIX_UNKNOWN_FIRST] = MANY_UNKNOWN};
    static const many_kind late[MIXES] = {[MIX_UNKNOWN] = MANY_UNKNOWN, [MIX_PARTLY] = MANY_PARTLY, [MIX_BELOW] = MANY_BELOW,
                                          [MIX_UNKNOWN_LAST] = MANY_PARTLY, [MIX_GUESSED_LAST] = MANY_GUESSED};
    if (mix == MIX_ALL_KINDS) return (many_kind)(index % MANY_KINDS);
    return index < COSTS_LINES_CAP / 4 ? early[mix] : late[mix];
}

static int64_t cents_of(uint32_t index) {
    int64_t cents = (int64_t)(index + 1) * MANY_STEP % MANY_CIRCLE;
    return index % MANY_CREDIT == MANY_CREDIT - 1 ? -cents : cents;
}

static void add_cost(many_kind kind, uint32_t index) {
    static const uint8_t ways[MANY_KINDS] = {[MANY_SURE] = MONEY_COSTS_PER_NIGHT, [MANY_GUESSED] = MONEY_COSTS_PER_NIGHT,
                                             [MANY_UNKNOWN] = MONEY_COSTS_SHARE_OF_DOOR, [MANY_PARTLY] = MONEY_COSTS_PER_PERSON_EVENT,
                                             [MANY_BELOW] = MONEY_COSTS_PER_NIGHT};
    uint32_t line = costs_night_kit_line(ways[kind], kind == MANY_BELOW ? MONEY_COSTS_IS_INVESTMENT : MONEY_COSTS_IS_COST);
    costs_line *named = &kit_book.line[line - 1];
    const uint8_t state = kind == MANY_GUESSED || index % 2 == 1 ? MONEY_COSTS_ENTRY_ESTIMATED : MONEY_COSTS_ENTRY_REAL;
    int bytes = snprintf(named->name, sizeof named->name, "%u", line);
    named->name_bytes = bytes > 0 ? (uint16_t)bytes : 0;
    (void)kit_rate(line, MANY_RATE, 0);
    if (kind == MANY_UNKNOWN) return;
    (void)kit_entry((kit_said){line, KIT_DAY, kind == MANY_PARTLY ? 1 : 0, 0, state, cents_of(index)});
}

static void night_of(many_mix mix, uint32_t costs) {
    costs_night_kit_reset();
    kit_event(1, KIT_DAY, 1);
    kit_event(2, KIT_DAY, 1);
    (void)kit_vat(2000, 0, MONEY_COSTS_INCOME_BAR);
    kit_sales(KIT_DAY, 120000, 5000, 0);
    for (uint32_t index = 0; index < costs; index++) add_cost(kind_of(mix, index), index);
}

static const json_value_t *night_read(void) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[MANY_ARENA_BYTES];
    static core_arena_t arena;
    const json_value_t *row = NULL;
    if (!core_arena_init(&arena, bytes, sizeof bytes)) return NULL;
    return json_parse(&arena, core_str_from_cstr(sheet_written(KIT_DAY)), NULL, (json_output_t){&row, NULL}) == JSON_OK ? row : NULL;
}

static int64_t whole_at(const json_value_t *row, const char *name) {
    int64_t value = INT64_MIN;
    return json_get_i64(json_obj_get(row, core_str_from_cstr(name)), &value) ? value : INT64_MIN;
}

static bool holds_at(const json_value_t *row, const char *name) {
    bool value = false;
    return json_get_bool(json_obj_get(row, core_str_from_cstr(name)), &value) && value;
}

static uint32_t line_at(const json_value_t *row) {
    core_str_t name = {0};
    uint32_t line = 0;
    if (!json_get_str(json_obj_get(row, core_str_from_cstr("name")), &name)) return 0;
    for (size_t place = 0; place < name.len; place++) line = line * 10 + (uint32_t)(name.ptr[place] - '0');
    return line <= COSTS_LINES_CAP ? line : 0;
}

static const json_value_t *list_of(const many_told *told, many_list list) {
    return json_obj_get(told->row, core_str_from_cstr(list_names[list]));
}

static bool alike(const json_value_t *shown, const costs_night_row *row, bool below) {
    return whole_at(shown, "cents") == row->cents && holds_at(shown, "known") == row->known && row->below == below &&
           (below || holds_at(shown, "estimated") == row->estimated);
}

static void tell_list(many_told *told, many_list list) {
    const json_value_t *rows = list_of(told, list);
    bool below = list == LIST_BELOW || list == LIST_MORE_BELOW;
    for (size_t index = 0; index < json_len(rows); index++) {
        const json_value_t *shown = json_at(rows, index);
        const costs_night_row *row = costs_night_kit_row(told->night, line_at(shown));
        told->times[list][row->line]++;
        if (list == LIST_GAPS) {
            told->alike = told->alike && !row->known && !row->below;
            continue;
        }
        told->alike = told->alike && alike(shown, row, below);
        if (below) continue;
        told->cents += whole_at(shown, "cents");
        told->guessed += row->estimated ? 1u : 0u;
    }
}

static const many_told *night_told(void) {
    static many_told told;
    memset(&told, 0, sizeof told);
    told.night = kit_reckon(KIT_DAY);
    told.row = night_read();
    told.alike = true;
    for (uint32_t list = 0; list < LISTS; list++) tell_list(&told, (many_list)list);
    return &told;
}

static bool named_once(const many_told *told, const costs_night_row *row) {
    uint32_t shown = 0;
    for (uint32_t list = 0; list < LIST_GAPS; list++) shown += told->times[list][row->line];
    if (shown == 0) return told->times[LIST_GAPS][row->line] == 1 && row->cents == 0 && !row->known;
    return shown == 1 && told->times[LIST_GAPS][row->line] <= 1;
}

static bool every_cost_is_named(const many_told *told) {
    for (uint32_t index = 0; index < told->night->n_rows; index++) {
        if (!named_once(told, &told->night->row[index])) return false;
    }
    return told->alike;
}

static uint64_t far_from_nothing(const costs_night_row *row) {
    return (uint64_t)(row->cents < 0 ? -row->cents : row->cents) + (row->known ? 0 : UINT64_C(1) << 40);
}

static bool the_important_stay(const many_told *told, many_list whole, many_list shorter) {
    uint64_t least = UINT64_MAX;
    uint64_t most = 0;
    for (uint32_t index = 0; index < told->night->n_rows; index++) {
        const costs_night_row *row = &told->night->row[index];
        uint64_t weight = far_from_nothing(row);
        if (told->times[whole][row->line] > 0 && weight < least) least = weight;
        if (told->times[shorter][row->line] > 0 && (row->known || row->cents != 0) && weight > most) most = weight;
    }
    return most <= least;
}

static void check_night(ctest_t *test, many_mix mix, uint32_t costs) {
    night_of(mix, costs);
    const many_told *told = night_told();
    CHECK_EQ_U64(test, told->night->n_rows, costs);
    CHECK(test, every_cost_is_named(told));
    CHECK_EQ_I64(test, told->cents, told->night->cost_cents);
    CHECK_EQ_I64(test, whole_at(told->row, "costs_cents"), told->night->cost_cents);
    CHECK_EQ_I64(test, whole_at(told->row, "unknown_count"), told->night->n_unknown);
    CHECK_EQ_I64(test, whole_at(told->row, "estimated_count"), told->night->n_estimated);
    CHECK_EQ_U64(test, told->guessed, told->night->n_estimated);
    CHECK(test, holds_at(told->row, "known") == told->night->left_known);
    CHECK(test, the_important_stay(told, LIST_LINES, LIST_MORE) && the_important_stay(told, LIST_BELOW, LIST_MORE_BELOW));
    CHECK(test, json_len(list_of(told, LIST_LINES)) <= VIEW_COSTS_LINES_MOST && json_len(list_of(told, LIST_BELOW)) <= VIEW_COSTS_BELOW_MOST);
    CHECK(test, json_len(list_of(told, LIST_GAPS)) <= VIEW_COSTS_GAPS_MOST);
}

static void t_no_cost_and_no_sum_is_lost_however_many_there_are(ctest_t *test) {
    for (uint32_t mix = 0; mix < MIXES; mix++) {
        for (uint32_t costs = 0; costs <= COSTS_LINES_CAP; costs++) check_night(test, (many_mix)mix, costs);
    }
}

static void t_fifteen_costs_stay_whole_and_the_least_of_sixteen_is_short(ctest_t *test) {
    night_of(MIX_SURE, VIEW_COSTS_LINES_MOST);
    const many_told *told = night_told();
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_LINES)), VIEW_COSTS_LINES_MOST);
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_MORE)), 0);
    night_of(MIX_SURE, VIEW_COSTS_LINES_MOST + 1);
    told = night_told();
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_LINES)), VIEW_COSTS_LINES_MOST);
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_MORE)), 1);
}

static void t_the_missing_costs_are_counted_beyond_those_named_as_missing(ctest_t *test) {
    night_of(MIX_UNKNOWN, COSTS_LINES_CAP);
    const many_told *told = night_told();
    CHECK_EQ_I64(test, whole_at(told->row, "unknown_count"), COSTS_LINES_CAP);
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_GAPS)), VIEW_COSTS_GAPS_MOST);
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_MORE)), COSTS_LINES_CAP - VIEW_COSTS_GAPS_MOST);
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_LINES)), 0);
}

static void t_a_cost_known_in_part_has_its_amount_and_its_gap(ctest_t *test) {
    night_of(MIX_PARTLY, COSTS_LINES_CAP);
    const many_told *told = night_told();
    CHECK(test, told->night->row[0].cents != 0 && !told->night->row[0].known);
    CHECK_EQ_I64(test, whole_at(told->row, "unknown_count"), COSTS_LINES_CAP);
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_LINES)), VIEW_COSTS_LINES_MOST);
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_MORE)), COSTS_LINES_CAP - VIEW_COSTS_LINES_MOST);
    CHECK_EQ_U64(test, json_len(list_of(told, LIST_GAPS)), VIEW_COSTS_GAPS_MOST);
}

CTEST_SUITE("view_costs_many", {"no_cost_and_no_sum_is_lost", t_no_cost_and_no_sum_is_lost_however_many_there_are},
            {"fifteen_stay_whole", t_fifteen_costs_stay_whole_and_the_least_of_sixteen_is_short},
            {"known_in_part", t_a_cost_known_in_part_has_its_amount_and_its_gap},
            {"the_missing_are_counted", t_the_missing_costs_are_counted_beyond_those_named_as_missing})
