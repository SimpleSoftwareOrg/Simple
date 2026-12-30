#include "lib/base/core/narrow.h"
#include "lib/view/screendoc/chart/screendoc_chart.h"

enum { MEASURE_CALL_KEYS = 2, MEASURE_WORDS = 2, MEASURE_MONEY_DECIMALS = 2 };

static const int64_t measure_divisor_max = INT64_C(1000000000);

bool screendoc_chart_is(const json_value_t *part) {
    return screendoc_is(part, "BarChart") || screendoc_is(part, "PieChart");
}

const rows_list *screendoc_chart_list(const screendoc_part *part) {
    core_str_t path = screendoc_text(screendoc_get(screendoc_get(part->value, "rows"), "path"));
    if (part->scope != SCREENDOC_ROW || part->table == NULL || path.len == 0) return NULL;
    return rows_table_list(part->table, part->shape, path);
}

static bool measure_places(const json_value_t *args, uint32_t *places) {
    const json_value_t *given = screendoc_get(args, "decimals");
    int64_t decimals = 0;
    if (json_len(args) != (given == NULL ? MEASURE_WORDS : MEASURE_WORDS + 1)) return false;
    if (given != NULL && (!json_get_i64(given, &decimals) || decimals < 0 || decimals > SCREENDOC_CHART_DECIMALS_MAX)) return false;
    return core_narrow_u32((uint64_t)decimals, places);
}

static bool measure_divided(const json_value_t *given, screendoc_measure *measure) {
    const json_value_t *args = screendoc_get(given, "args");
    if (!core_str_eq(screendoc_text(screendoc_get(given, "@call")), core_str_from_cstr("juiDivide")) || json_len(given) != MEASURE_CALL_KEYS) return false;
    if (!measure_places(args, &measure->decimals) || !json_get_i64(screendoc_get(args, "b"), &measure->divisor)) return false;
    measure->path = screendoc_text(screendoc_get(screendoc_get(args, "a"), "@path"));
    return measure->divisor >= 1 && measure->divisor <= measure_divisor_max;
}

static const rows_field *measure_field(const screendoc_part *chart, core_str_t path) {
    const rows_list *list = screendoc_chart_list(chart);
    if (list == NULL || path.len == 0) return NULL;
    const rows_field *field = rows_table_column(chart->table, list->shape, path);
    return field == NULL || field->fact == NULL ? NULL : field;
}

bool screendoc_measure_of(const screendoc_part *chart, const json_value_t *given, screendoc_measure *measure) {
    bool bare = screendoc_get(given, "@call") == NULL;
    *measure = (screendoc_measure){.divisor = 1, .path = screendoc_text(screendoc_get(given, "@path"))};
    if (!bare && !measure_divided(given, measure)) return false;
    const rows_field *field = measure_field(chart, measure->path);
    if (field == NULL) return false;
    measure->money = field->kind == ROWS_COLUMN_MONEY;
    if (measure->money) measure->decimals = MEASURE_MONEY_DECIMALS;
    return measure->money ? bare : field->kind == ROWS_COLUMN_NUMBER;
}
