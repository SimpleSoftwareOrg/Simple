#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

static const char functions_table[] = "io.github.simplesoftwareorg.jui.table.v1";

const compute_function compute_functions[] = {
    {.name = "formatString", .size = COMPUTE_SIZE_JOINED, .gives = COMPUTE_TEXT, .takes = {{"value", COMPUTE_SHOWN, COMPUTE_NEEDED | COMPUTE_WRITTEN}}},
    {.name = "formatNumber", .size = COMPUTE_SIZE_NUMBER,
     .gives = COMPUTE_TEXT,
     .rule = COMPUTE_BY_FORMAT,
     .takes = {{"value", COMPUTE_NUMBER, COMPUTE_NEEDED}, {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN}, {"grouping", COMPUTE_SWITCH, COMPUTE_WRITTEN}}},
    {.name = "formatMinorUnits", .size = COMPUTE_SIZE_NUMBER,
     .catalog = functions_table,
     .gives = COMPUTE_TEXT,
     .rule = COMPUTE_BY_FORMAT,
     .takes = {{"value", COMPUTE_MONEY, COMPUTE_NEEDED},
               {"currency", COMPUTE_TEXT, COMPUTE_NEEDED | COMPUTE_WRITTEN},
               {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN},
               {"grouping", COMPUTE_SWITCH, COMPUTE_WRITTEN}}},
    {.name = "juiNumber", .size = COMPUTE_SIZE_NUMBER,
     .gives = COMPUTE_TEXT,
     .rule = COMPUTE_BY_FORMAT,
     .takes = {{"value", COMPUTE_NUMBER, COMPUTE_NEEDED}, {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN}, {"grouping", COMPUTE_SWITCH, COMPUTE_WRITTEN}}},
    {.name = "juiMoney", .size = COMPUTE_SIZE_NUMBER,
     .gives = COMPUTE_TEXT,
     .rule = COMPUTE_BY_FORMAT,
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
    {.name = "juiAdd", .size = COMPUTE_SIZE_SUM, .rule = COMPUTE_BY_SUM,
     .takes = {{"a", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"b", COMPUTE_AMOUNT, COMPUTE_NEEDED}}},
    {.name = "juiSubtract", .size = COMPUTE_SIZE_SUM, .rule = COMPUTE_BY_SUM,
     .takes = {{"a", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"b", COMPUTE_AMOUNT, COMPUTE_NEEDED}}},
    {.name = "juiMultiply", .size = COMPUTE_SIZE_TIMES, .rule = COMPUTE_BY_TIMES,
     .takes = {{"a", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"b", COMPUTE_AMOUNT, COMPUTE_NEEDED}}},
    {.name = "juiDivide", .size = COMPUTE_SIZE_PART,
     .rule = COMPUTE_BY_DIVIDE,
     .takes = {{"a", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"b", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN}}},
    {.name = "juiShare", .size = COMPUTE_SIZE_PART,
     .rule = COMPUTE_BY_SHARE,
     .takes = {{"part", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"whole", COMPUTE_AMOUNT, COMPUTE_NEEDED}, {"decimals", COMPUTE_PLAIN, COMPUTE_WRITTEN}}},
    {.name = "juiEqual", .rule = COMPUTE_BY_COMPARE, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiLess", .rule = COMPUTE_BY_COMPARE, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiGreater", .rule = COMPUTE_BY_COMPARE, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiAtLeast", .rule = COMPUTE_BY_COMPARE, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiAtMost", .rule = COMPUTE_BY_COMPARE, .takes = {{"a", COMPUTE_SINGLE, COMPUTE_NEEDED}, {"b", COMPUTE_SINGLE, COMPUTE_NEEDED}}},
    {.name = "juiChoose", .size = COMPUTE_SIZE_LONGEST,
     .rule = COMPUTE_BY_CHOOSE,
     .takes = {{"if", COMPUTE_EITHER, COMPUTE_NEEDED},
               {"then", COMPUTE_SINGLE, COMPUTE_NEEDED},
               {"else", COMPUTE_SINGLE, COMPUTE_NEEDED},
               {"unknown", COMPUTE_SHOWN, COMPUTE_MAY}}},
    {.name = "juiPick", .size = COMPUTE_SIZE_LONGEST,
     .rule = COMPUTE_BY_PICK,
     .takes = {{"value", COMPUTE_STATE, COMPUTE_NEEDED}, {"from", COMPUTE_CASES, COMPUTE_NEEDED}, {"otherwise", COMPUTE_SHOWN, COMPUTE_MAY}}},
    {.name = "juiSum", .size = COMPUTE_SIZE_TOTAL,
     .rule = COMPUTE_BY_LIST,
     .takes = {{"values", COMPUTE_LIST | COMPUTE_SERIES, COMPUTE_NEEDED},
               {"field", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"where", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"is", COMPUTE_SINGLE, COMPUTE_MAY}}},
    {.name = "juiCount", .size = COMPUTE_SIZE_TOTAL,
     .rule = COMPUTE_BY_LIST,
     .gives = COMPUTE_NUMBER,
     .takes = {{"values", COMPUTE_LIST, COMPUTE_NEEDED}, {"where", COMPUTE_TEXT, COMPUTE_WRITTEN}, {"is", COMPUTE_SINGLE, COMPUTE_MAY}}},
    {.name = "juiSmallest", .size = COMPUTE_SIZE_TOTAL,
     .rule = COMPUTE_BY_LIST,
     .takes = {{"values", COMPUTE_LIST | COMPUTE_SERIES, COMPUTE_NEEDED},
               {"field", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"where", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"is", COMPUTE_SINGLE, COMPUTE_MAY}}},
    {.name = "juiLargest", .size = COMPUTE_SIZE_TOTAL,
     .rule = COMPUTE_BY_LIST,
     .takes = {{"values", COMPUTE_LIST | COMPUTE_SERIES, COMPUTE_NEEDED},
               {"field", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"where", COMPUTE_TEXT, COMPUTE_WRITTEN},
               {"is", COMPUTE_SINGLE, COMPUTE_MAY}}},
    {.name = "and", .rule = COMPUTE_BY_ALL, .takes = {{"values", COMPUTE_SERIES, COMPUTE_NEEDED}}},
    {.name = "or", .rule = COMPUTE_BY_ALL, .takes = {{"values", COMPUTE_SERIES, COMPUTE_NEEDED}}},
    {.name = "not", .gives = COMPUTE_SURE, .takes = {{"value", COMPUTE_SURE, COMPUTE_NEEDED}}},
    {.name = "required", .gives = COMPUTE_SURE, .takes = {{"value", COMPUTE_SINGLE | COMPUTE_LINK | COMPUTE_LIST, COMPUTE_NEEDED}}},
};
const uint32_t compute_function_count = sizeof compute_functions / sizeof *compute_functions;
_Static_assert(sizeof compute_functions / sizeof *compute_functions <= SCREENDOC_FUNCTIONS_MAX, "a refusal names every function");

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

screendoc_names compute_names_functions(const compute_job *job) {
    const char **names = job->work->names;
    uint32_t count = 0;
    for (; count < compute_function_count && count < SCREENDOC_FUNCTIONS_MAX; count++) names[count] = compute_functions[count].name;
    return screendoc_names_text(names, count);
}

screendoc_names compute_names_takes(const compute_job *job, const compute_function *function) {
    const char **names = job->work->names;
    uint32_t count = 0;
    for (; count < SCREENDOC_TAKES_MAX && function->takes[count].name != NULL; count++) names[count] = function->takes[count].name;
    return screendoc_names_text(names, count);
}
