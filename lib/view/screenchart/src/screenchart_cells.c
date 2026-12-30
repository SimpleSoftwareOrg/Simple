#include "lib/base/core/narrow.h"
#include "lib/view/screenchart/src/screenchart_internal.h"

static const int64_t cells_drawn_most = INT64_C(1073741823);
static const int64_t cells_raw_most = INT64_C(1000000000000000);
static const int64_t cells_tens[SCREENDOC_CHART_DECIMALS_MAX + 1] = {1, 10, 100, 1000};

bool chart_is_pie(const screenchart *chart) {
    return screendoc_is(chart->part->value, "PieChart");
}

uint32_t chart_most(const screenchart *chart) {
    return chart_is_pie(chart) ? SCREENDOC_SLICES_MAX : SCREENDOC_POINTS_MAX;
}

static bool cells_open(const screenchart *chart, core_str_t path) {
    const rows_list *list = screendoc_chart_list(chart->part);
    const rows_field *field = list == NULL ? NULL : rows_table_column(chart->part->table, list->shape, path);
    return field != NULL && (chart->classes_left_out >> field->class & 1) == 0;
}

static core_str_t cells_path(const json_value_t *bound) {
    return screendoc_text(screendoc_get(bound, "@path"));
}

static bool cells_named(const screenchart *chart) {
    const json_value_t *label = screendoc_get(chart->part->value, "label");
    const json_value_t *args = screendoc_get(label, "args");
    core_str_t otherwise = cells_path(screendoc_get(args, "otherwise"));
    if (args == NULL) return cells_open(chart, cells_path(label));
    return cells_open(chart, cells_path(screendoc_get(args, "value"))) && (otherwise.len == 0 || cells_open(chart, otherwise));
}

static void cells_add(const screenchart *chart, const screendoc_part *part, chart_set *set) {
    chart_series *series = &set->series[set->count];
    core_str_t known = cells_path(screendoc_get(part->value, "known"));
    if (!screendoc_measure_of(chart->part, screendoc_get(part->value, "value"), &series->measure)) return;
    if (!cells_open(chart, series->measure.path) || (known.len > 0 && !cells_open(chart, known))) return;
    series->part = part;
    series->known = known;
    set->count++;
}

void chart_set_of(const screenchart *chart, chart_set *set) {
    const json_value_t *children = screendoc_get(chart->part->value, "children");
    *set = (chart_set){0};
    if (!cells_named(chart)) return;
    if (chart_is_pie(chart)) cells_add(chart, chart->part, set);
    for (size_t index = 0; index < json_len(children) && index < SCREENDOC_SERIES_MAX; index++) {
        uint32_t place = screendoc_part_named(chart->doc, screendoc_text(json_at(children, index)));
        if (place < chart->doc->part_count) cells_add(chart, &chart->doc->parts[place], set);
    }
}

static int64_t cells_scaled(int64_t raw, const screendoc_measure *measure) {
    int64_t size = (raw < 0 ? -raw : raw) * (measure->money ? 1 : cells_tens[measure->decimals]);
    int64_t scaled = size / measure->divisor;
    if (size % measure->divisor >= measure->divisor - size % measure->divisor) scaled++;
    return raw < 0 ? -scaled : scaled;
}

static bool cells_whole(const json_value_t *point, core_str_t known) {
    bool whole = false;
    return known.len == 0 || (json_get_bool(json_obj_get(point, known), &whole) && whole);
}

chart_cell chart_cell_of(const json_value_t *point, const chart_series *series, int64_t *value) {
    int64_t raw = 0;
    if (!cells_whole(point, series->known) || !json_get_i64(json_obj_get(point, series->measure.path), &raw)) return CHART_UNKNOWN;
    if (raw > cells_raw_most || raw < -cells_raw_most) return CHART_VAST;
    *value = cells_scaled(raw, &series->measure);
    return *value > cells_drawn_most || *value < -cells_drawn_most ? CHART_BEYOND : CHART_KNOWN;
}

bool chart_known(const chart_view *view, uint32_t point, const chart_series *series) {
    int64_t value = 0;
    return chart_cell_of(json_at(view->list, point), series, &value) != CHART_UNKNOWN;
}

uint32_t chart_unknown(const chart_view *view, uint32_t point) {
    uint32_t unknown = 0;
    for (uint32_t index = 0; index < view->set->count; index++) unknown += chart_known(view, point, &view->set->series[index]) ? 0 : 1;
    return unknown;
}

static bool cells_small(const chart_view *view, const chart_series *series, int64_t *sum) {
    for (uint32_t point = 0; point < view->count; point++) {
        int64_t value = 0;
        chart_cell cell = chart_cell_of(json_at(view->list, point), series, &value);
        if (cell == CHART_BEYOND || cell == CHART_VAST || (value < 0 && chart_is_pie(view->chart))) return false;
        *sum += value;
    }
    return true;
}

static bool cells_drawn(const chart_view *view) {
    int64_t sum = 0;
    bool any = false;
    for (uint32_t index = 0; index < view->set->count; index++) {
        if (!cells_small(view, &view->set->series[index], &sum)) return false;
    }
    for (uint32_t point = 0; point < view->count; point++) any = any || chart_unknown(view, point) < view->set->count;
    return any && (!chart_is_pie(view->chart) || (sum > 0 && sum <= cells_drawn_most));
}

chart_view chart_view_of(const screenchart *chart, const chart_set *set, const json_value_t *row) {
    const json_value_t *list = json_obj_get(row, screendoc_text(screendoc_get(screendoc_get(chart->part->value, "rows"), "path")));
    chart_view view = {.chart = chart, .set = set, .list = list, .count = core_at_most_u32(json_len(list), UINT16_MAX), .state = CHART_TOLD};
    view.weekdays = chart_in_a_week(&view);
    if (set->count == 0) view.state = CHART_CLOSED;
    else if (view.count > chart_most(chart)) view.state = CHART_MANY;
    else if (!chart->told && cells_drawn(&view)) view.state = CHART_DRAWN;
    return view;
}
