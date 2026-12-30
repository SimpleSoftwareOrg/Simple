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

uint32_t chart_series_count(const screenchart *chart) {
    size_t count = json_len(screendoc_get(chart->part->value, "children"));
    if (chart_is_pie(chart)) return 1;
    return count < SCREENDOC_SERIES_MAX ? (uint32_t)count : SCREENDOC_SERIES_MAX;
}

chart_series chart_series_at(const screenchart *chart, uint32_t index) {
    chart_series series = {.part = chart->part->value};
    if (!chart_is_pie(chart)) {
        series.name = screendoc_text(json_at(screendoc_get(chart->part->value, "children"), index));
        uint32_t place = screendoc_part_named(chart->doc, series.name);
        series.part = place < chart->doc->part_count ? chart->doc->parts[place].value : NULL;
        series.label = screendoc_text(screendoc_get(series.part, "label"));
    }
    series.unit = screendoc_text(screendoc_get(series.part, "unit"));
    if (!screendoc_measure_of(chart->part, screendoc_get(series.part, "value"), &series.measure)) series.measure = (screendoc_measure){0};
    return series;
}

static int64_t cells_scaled(int64_t raw, const screendoc_measure *measure) {
    int64_t size = (raw < 0 ? -raw : raw) * (measure->money ? 1 : cells_tens[measure->decimals]);
    int64_t scaled = size / measure->divisor;
    if (size % measure->divisor >= measure->divisor - size % measure->divisor) scaled++;
    return raw < 0 ? -scaled : scaled;
}

chart_cell chart_cell_of(const json_value_t *point, const chart_series *series, int64_t *value) {
    int64_t raw = 0;
    if (series->measure.divisor < 1 || !json_get_i64(json_obj_get(point, series->measure.path), &raw)) return CHART_UNKNOWN;
    if (raw > cells_raw_most || raw < -cells_raw_most) return CHART_UNKNOWN;
    *value = cells_scaled(raw, &series->measure);
    return *value > cells_drawn_most || *value < -cells_drawn_most ? CHART_BEYOND : CHART_KNOWN;
}

uint32_t chart_unknown(const chart_view *view, uint32_t point) {
    uint32_t unknown = 0;
    for (uint32_t index = 0; index < view->series; index++) {
        const chart_series series = chart_series_at(view->chart, index);
        int64_t value = 0;
        unknown += chart_cell_of(json_at(view->list, point), &series, &value) == CHART_UNKNOWN ? 1 : 0;
    }
    return unknown;
}

static bool cells_bars_drawn(const chart_view *view) {
    uint32_t whole = 0;
    for (uint32_t index = 0; index < view->series; index++) {
        const chart_series series = chart_series_at(view->chart, index);
        for (uint32_t point = 0; point < view->count; point++) {
            int64_t value = 0;
            if (chart_cell_of(json_at(view->list, point), &series, &value) == CHART_BEYOND) return false;
        }
    }
    for (uint32_t point = 0; point < view->count; point++) whole += chart_unknown(view, point) == 0 ? 1 : 0;
    return whole > 0;
}

static bool cells_pie_drawn(const chart_view *view) {
    const chart_series series = chart_series_at(view->chart, 0);
    int64_t sum = 0;
    for (uint32_t point = 0; point < view->count; point++) {
        int64_t value = 0;
        if (chart_cell_of(json_at(view->list, point), &series, &value) != CHART_KNOWN || value < 0) return false;
        sum += value;
    }
    return sum > 0 && sum <= cells_drawn_most;
}

chart_view chart_view_of(const screenchart *chart, const json_value_t *row) {
    const json_value_t *list = json_obj_get(row, screendoc_text(screendoc_get(screendoc_get(chart->part->value, "rows"), "path")));
    chart_view view = {.chart = chart, .list = list, .series = chart_series_count(chart), .state = CHART_TOLD};
    size_t count = json_len(list);
    view.count = count < UINT16_MAX ? (uint32_t)count : UINT16_MAX;
    if (view.count > chart_most(chart)) view.state = CHART_MANY;
    else if (!chart->told && (chart_is_pie(chart) ? cells_pie_drawn(&view) : cells_bars_drawn(&view))) view.state = CHART_DRAWN;
    return view;
}
