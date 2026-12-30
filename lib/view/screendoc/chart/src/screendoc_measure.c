#include "lib/view/screendoc/chart/screendoc_chart.h"

static const int64_t measure_divisor_max = INT64_C(1000000000);

bool screendoc_chart_is(const json_value_t *part) {
    return screendoc_is(part, "BarChart") || screendoc_is(part, "PieChart");
}

const rows_list *screendoc_chart_list(const screendoc_part *part) {
    core_str_t path = screendoc_text(screendoc_get(screendoc_get(part->value, "rows"), "path"));
    if (part->scope != SCREENDOC_ROW || part->table == NULL || path.len == 0) return NULL;
    return rows_table_list(part->table, part->shape, path);
}

static bool measure_divided(const json_value_t *given, screendoc_measure *measure) {
    const json_value_t *args = screendoc_get(given, "args");
    const json_value_t *decimals = screendoc_get(args, "decimals");
    int64_t places = 0;
    if (!core_str_eq(screendoc_text(screendoc_get(given, "@call")), core_str_from_cstr("juiDivide"))) return false;
    if (json_len(given) != 2 || json_len(args) != (decimals == NULL ? 2 : 3)) return false;
    if (decimals != NULL && !screendoc_within(decimals, 0, SCREENDOC_CHART_DECIMALS_MAX)) return false;
    if (decimals != NULL && !json_get_i64(decimals, &places)) return false;
    if (!json_get_i64(screendoc_get(args, "b"), &measure->divisor)) return false;
    measure->decimals = (uint32_t)places;
    measure->path = screendoc_text(screendoc_get(screendoc_get(args, "a"), "@path"));
    return measure->divisor >= 1 && measure->divisor <= measure_divisor_max;
}

bool screendoc_measure_of(const screendoc_part *chart, const json_value_t *given, screendoc_measure *measure) {
    const rows_list *list = screendoc_chart_list(chart);
    *measure = (screendoc_measure){.divisor = 1, .path = screendoc_text(screendoc_get(given, "@path"))};
    if (measure->path.ptr == NULL && !measure_divided(given, measure)) return false;
    if (list == NULL || measure->path.len == 0) return false;
    const rows_field *field = rows_table_column(chart->table, list->shape, measure->path);
    if (field == NULL || field->fact == NULL) return false;
    measure->money = field->kind == ROWS_COLUMN_MONEY;
    if (measure->money && screendoc_get(given, "@call") != NULL) return false;
    if (measure->money) measure->decimals = 2;
    return measure->money || field->kind == ROWS_COLUMN_NUMBER;
}
