#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

static const char functions_table[] = "io.github.simplesoftwareorg.jui.table.v1";

const compute_function compute_functions[] = {
    {.name = "formatString", .size = COMPUTE_SIZE_JOINED, .gives = COMPUTE_TEXT, .takes = {{"value", COMPUTE_SHOWN, COMPUTE_NEEDED | COMPUTE_WRITTEN}}},
    {.name = "formatNumber", .size = COMPUTE_SIZE_NUMBER,
     .gives = COMPUTE_TEXT,
     .rule = compute_rule_format,
     .takes = {{"value", COMPUTE_NUMBER, COMPUTE_NEEDED}, {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN}, {"grouping", COMPUTE_SWITCH, COMPUTE_WRITTEN}}},
    {.name = "formatMinorUnits", .size = COMPUTE_SIZE_NUMBER,
     .catalog = functions_table,
     .gives = COMPUTE_TEXT,
     .rule = compute_rule_format,
     .takes = {{"value", COMPUTE_MONEY, COMPUTE_NEEDED},
               {"currency", COMPUTE_TEXT, COMPUTE_NEEDED | COMPUTE_WRITTEN},
               {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN},
               {"grouping", COMPUTE_SWITCH, COMPUTE_WRITTEN}}},
    {.name = "juiNumber", .size = COMPUTE_SIZE_NUMBER,
     .gives = COMPUTE_TEXT,
     .rule = compute_rule_format,
     .takes = {{"value", COMPUTE_NUMBER, COMPUTE_NEEDED}, {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN}, {"grouping", COMPUTE_SWITCH, COMPUTE_WRITTEN}}},
    {.name = "juiMoney", .size = COMPUTE_SIZE_NUMBER,
     .gives = COMPUTE_TEXT,
     .rule = compute_rule_format,
     .takes = {{"value", COMPUTE_MONEY, COMPUTE_NEEDED},
               {"currency", COMPUTE_TEXT, COMPUTE_NEEDED | COMPUTE_WRITTEN},
               {"grouping", COMPUTE_SWITCH, COMPUTE_WRITTEN}}},
    {.name = "formatDate", .size = COMPUTE_SIZE_DATE,
     .gives = COMPUTE_TEXT,
     .takes = {{"value", COMPUTE_DAY | COMPUTE_MOMENT, COMPUTE_NEEDED}, {"format", COMPUTE_TEXT, COMPUTE_NEEDED | COMPUTE_WRITTEN}}},
    {.name = "pluralize", .size = COMPUTE_SIZE_LONGEST,
     .gives = COMPUTE_TEXT,
     .takes = {{"value", COMPUTE_NUMBER, COMPUTE_NEEDED},
               {"other", COMPUTE_SHOWN, COMPUTE_NEEDED},
               {"zero", COMPUTE_SHOWN, COMPUTE_MAY},
               {"one", COMPUTE_SHOWN, COMPUTE_MAY},
               {"two", COMPUTE_SHOWN, COMPUTE_MAY},
               {"few", COMPUTE_SHOWN, COMPUTE_MAY},
               {"many", COMPUTE_SHOWN, COMPUTE_MAY}}},
    {.name = "juiKnown", .size = COMPUTE_SIZE_LONGEST, .gives = COMPUTE_TEXT,
     .takes = {{"value", COMPUTE_SHOWN, COMPUTE_NEEDED}, {"otherwise", COMPUTE_SHOWN, COMPUTE_NEEDED}}},
    {.name = "juiAdd", .size = COMPUTE_SIZE_SUM, .rule = compute_rule_sum,
     .takes = {{"a", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"b", COMPUTE_AMOUNT, COMPUTE_NEEDED}}},
    {.name = "juiSubtract", .size = COMPUTE_SIZE_SUM, .rule = compute_rule_sum,
     .takes = {{"a", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"b", COMPUTE_AMOUNT, COMPUTE_NEEDED}}},
    {.name = "juiMultiply", .size = COMPUTE_SIZE_TIMES, .rule = compute_rule_times,
     .takes = {{"a", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"b", COMPUTE_AMOUNT, COMPUTE_NEEDED}}},
    {.name = "juiDivide", .size = COMPUTE_SIZE_PART,
     .rule = compute_rule_divide,
     .takes = {{"a", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"b", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN}}},
    {.name = "juiShare", .size = COMPUTE_SIZE_PART,
     .rule = compute_rule_share,
     .takes = {{"part", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"whole", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN}}},
    {.name = "juiEqual", .rule = compute_rule_compare, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiLess", .rule = compute_rule_compare, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiGreater", .rule = compute_rule_compare, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiAtLeast", .rule = compute_rule_compare, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiAtMost", .rule = compute_rule_compare, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiChoose", .size = COMPUTE_SIZE_LONGEST,
     .rule = compute_rule_choose,
     .takes = {{"if", COMPUTE_EITHER, COMPUTE_NEEDED},
               {"then", COMPUTE_SINGLE, COMPUTE_NEEDED},
               {"else", COMPUTE_SINGLE, COMPUTE_NEEDED},
               {"unknown", COMPUTE_SHOWN, COMPUTE_MAY}}},
    {.name = "juiPick", .size = COMPUTE_SIZE_LONGEST,
     .rule = compute_rule_pick,
     .takes = {{"value", COMPUTE_STATE, COMPUTE_NEEDED}, {"from", COMPUTE_CASES, COMPUTE_NEEDED}, {"otherwise", COMPUTE_SHOWN, COMPUTE_MAY}}},
    {.name = "juiSum", .size = COMPUTE_SIZE_TOTAL,
     .rule = compute_rule_list,
     .takes = {{"values", COMPUTE_LIST | COMPUTE_SERIES, COMPUTE_NEEDED},
               {"field", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"where", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"is", COMPUTE_SINGLE, COMPUTE_MAY}}},
    {.name = "juiCount", .size = COMPUTE_SIZE_TOTAL,
     .rule = compute_rule_list,
     .gives = COMPUTE_NUMBER,
     .takes = {{"values", COMPUTE_LIST, COMPUTE_NEEDED}, {"where", COMPUTE_TEXT, COMPUTE_WRITTEN}, {"is", COMPUTE_SINGLE, COMPUTE_MAY}}},
    {.name = "juiSmallest", .size = COMPUTE_SIZE_TOTAL,
     .rule = compute_rule_list,
     .takes = {{"values", COMPUTE_LIST | COMPUTE_SERIES, COMPUTE_NEEDED},
               {"field", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"where", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"is", COMPUTE_SINGLE, COMPUTE_MAY}}},
    {.name = "juiLargest", .size = COMPUTE_SIZE_TOTAL,
     .rule = compute_rule_list,
     .takes = {{"values", COMPUTE_LIST | COMPUTE_SERIES, COMPUTE_NEEDED},
               {"field", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"where", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"is", COMPUTE_SINGLE, COMPUTE_MAY}}},
    {.name = "and", .rule = compute_rule_all, .takes = {{"values", COMPUTE_SERIES, COMPUTE_NEEDED}}},
    {.name = "or", .rule = compute_rule_all, .takes = {{"values", COMPUTE_SERIES, COMPUTE_NEEDED}}},
    {.name = "not", .gives = COMPUTE_SURE, .takes = {{"value", COMPUTE_SURE, COMPUTE_NEEDED}}},
    {.name = "required", .gives = COMPUTE_SURE, .takes = {{"value", COMPUTE_SINGLE | COMPUTE_LINK | COMPUTE_LIST, COMPUTE_NEEDED}}},
};
const uint32_t compute_function_count = sizeof compute_functions / sizeof *compute_functions;

const compute_function *compute_function_named(core_str_t name) {
    for (uint32_t index = 0; index < compute_function_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(compute_functions[index].name))) return &compute_functions[index];
    }
    return NULL;
}

const compute_take *compute_take_named(const compute_function *function, core_str_t name) {
    for (uint32_t index = 0; index < SCREENDOC_TAKES_MAX && function->takes[index].name != NULL; index++) {
        if (core_str_eq(name, core_str_from_cstr(function->takes[index].name))) return &function->takes[index];
    }
    return NULL;
}

static core_str_t functions_name_at(const void *list, uint32_t index) {
    const compute_function *functions = list;
    return core_str_from_cstr(functions[index].name);
}

static core_str_t functions_take_at(const void *list, uint32_t index) {
    const compute_function *function = list;
    return core_str_from_cstr(function->takes[index].name);
}

screendoc_names compute_names_functions(void) {
    return (screendoc_names){.named = functions_name_at, .list = compute_functions, .count = compute_function_count};
}

screendoc_names compute_names_takes(const compute_function *function) {
    uint32_t count = 0;
    while (count < SCREENDOC_TAKES_MAX && function->takes[count].name != NULL) count++;
    return (screendoc_names){.named = functions_take_at, .list = function, .count = count};
}
