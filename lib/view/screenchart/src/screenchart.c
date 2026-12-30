#include "lib/view/screenchart/screenchart.h"
#include "lib/view/screenchart/src/screenchart_internal.h"
#include "lib/view/screenframe/screenframe_put.h"

enum { SCREENCHART_MORE_DRAWN = 4 };

static const char parts_catalog[] = ",'@catalogId':'io.github.simplesoftwareorg.jui.chart.v1'";

static void parts_open(const screenchart *chart, core_buf_t *json, const char *end) {
    frame_put(json, ",{'id':'~__", chart->key);
    core_buf_put_str(json, chart->part->name);
    core_buf_put_str(json, core_str_from_cstr(end));
}

static const chart_series *parts_series_of(const screenchart *page, chart_set *set) {
    screenchart above = *page;
    above.part = &page->doc->parts[page->part->above - 1];
    chart_set_of(&above, set);
    for (uint32_t index = 0; index < set->count; index++) {
        if (set->series[index].part == page->part) return &set->series[index];
    }
    return NULL;
}

static void parts_unknown(const screenchart *page, const screendoc_part *chart, core_buf_t *json) {
    if (chart_is_pie(page)) frame_put(json, ",'unknown':{'@path':'_unknown'},'unknownLabel':", page->key);
    else frame_put(json, ",'unknown':{'@path':'_u__~'},'unknownLabel':", page->part->name);
    frame_put_string(json, screendoc_text(screendoc_get(chart->value, "unknown")));
}

static void parts_series(const screenchart *page, core_buf_t *json, core_buf_t *text) {
    chart_set set;
    const chart_series *series = parts_series_of(page, &set);
    core_str_t color = screendoc_text(screendoc_get(page->part->value, "color"));
    if (series == NULL) return;
    parts_open(page, json, "\"");
    frame_put(json, ",'component':'Series'", page->key);
    frame_put(json, parts_catalog, page->key);
    frame_put(json, ",'label':", page->key);
    core_buf_truncate(text, 0);
    chart_put_label(text, series);
    frame_put_string(json, core_buf_str(text));
    if (color.len > 0) frame_put(json, ",'color':'~'", color);
    frame_put(json, ",'values':{'@path':'~'}", page->part->name);
    parts_unknown(page, &page->doc->parts[page->part->above - 1], json);
    core_buf_put_char(json, '}');
}

static void parts_children(const screenchart *chart, const chart_set *set, core_buf_t *json) {
    core_buf_put_str(json, core_str_from_cstr(",\"children\":["));
    for (uint32_t index = 0; index < set->count; index++) {
        frame_put(json, index > 0 ? ",'~__" : "'~__", chart->key);
        core_buf_put_str(json, set->series[index].part->name);
        core_buf_put_char(json, '"');
    }
    core_buf_put_char(json, ']');
}

static void parts_drawn(const screenchart *chart, const chart_set *set, core_buf_t *json) {
    parts_open(chart, json, "__drawn\"");
    frame_put(json, ",'component':'Column','children':{'path':'_c__~'", chart->part->name);
    frame_put(json, ",'componentId':'~__", chart->key);
    core_buf_put_str(json, chart->part->name);
    core_buf_put_str(json, core_str_from_cstr("__chart\"}}"));
    parts_open(chart, json, "__chart\"");
    frame_put(json, ",'component':'~'", screendoc_text(screendoc_get(chart->part->value, "component")));
    frame_put(json, parts_catalog, chart->key);
    frame_put(json, ",'labels':{'@path':'_labels'},'@accessibility':{'label':{'@path':'_told'}},'decimals':", chart->key);
    core_buf_put_u64(json, set->series[0].measure.decimals);
    if (chart_is_pie(chart)) {
        frame_put(json, ",'values':{'@path':'_values'}", chart->key);
        parts_unknown(chart, chart->part, json);
    } else {
        parts_children(chart, set, json);
    }
    core_buf_put_char(json, '}');
}

static void parts_weight(const screenchart *chart, core_buf_t *json) {
    int64_t weight = 0;
    if (!json_get_i64(screendoc_get(chart->part->value, "weight"), &weight)) return;
    frame_put(json, ",'weight':", chart->key);
    core_buf_put_u64(json, (uint64_t)weight);
}

static void parts_chart(const screenchart *chart, core_buf_t *json) {
    chart_set set;
    chart_set_of(chart, &set);
    bool told = chart->told || set.count == 0;
    parts_open(chart, json, "\"");
    parts_weight(chart, json);
    frame_put(json, ",'component':'Column','children':[", chart->key);
    if (!told) {
        frame_put(json, "'~__", chart->key);
        core_buf_put_str(json, chart->part->name);
        core_buf_put_str(json, core_str_from_cstr("__drawn\","));
    }
    frame_put(json, "'~__", chart->key);
    core_buf_put_str(json, chart->part->name);
    core_buf_put_str(json, core_str_from_cstr("__said\"]}"));
    parts_open(chart, json, "__said\"");
    frame_put(json, ",'component':'Column','children':{'path':'_t__~','componentId':'_state'}}", chart->part->name);
    if (!told) parts_drawn(chart, &set, json);
}

bool screenchart_parts(const screenchart *page, core_buf_t *json, core_buf_t *text) {
    if (screendoc_chart_is(page->part->value)) parts_chart(page, json);
    else if (!screendoc_is(page->part->value, "Series")) return false;
    else if (!page->told) parts_series(page, json, text);
    return true;
}

static void row_labels(const chart_view *view, screenchart_out *out) {
    frame_put(out->json, "{'_labels':[", (core_str_t){0});
    for (uint32_t point = 0; point < view->count; point++) {
        if (point > 0) core_buf_put_char(out->json, ',');
        core_buf_truncate(out->text, 0);
        if (chart_is_pie(view->chart)) chart_put_slice(out->text, view, point);
        else chart_put_name(out->text, view, point, false);
        frame_put_string(out->json, core_buf_str(out->text));
    }
    core_buf_put_char(out->json, ']');
}

static void row_values(const chart_view *view, const chart_series *series, core_buf_t *json) {
    frame_put(json, ",'~':[", chart_is_pie(view->chart) ? core_str_from_cstr("_values") : series->part->name);
    for (uint32_t point = 0; point < view->count; point++) {
        int64_t value = 0;
        if (point > 0) core_buf_put_char(json, ',');
        if (chart_cell_of(json_at(view->list, point), series, &value) != CHART_KNOWN) value = 0;
        if (value < 0) core_buf_put_char(json, '-');
        core_buf_put_u64(json, (uint64_t)(value < 0 ? -value : value));
    }
    core_buf_put_char(json, ']');
}

static void row_unknown(const chart_view *view, const chart_series *series, core_buf_t *json) {
    uint32_t count = view->count;
    if (chart_is_pie(view->chart)) frame_put(json, ",'_unknown':[", (core_str_t){0});
    else frame_put(json, ",'_u__~':[", series->part->name);
    while (count > 0 && chart_known(view, count - 1, series)) count--;
    for (uint32_t point = 0; point < count; point++) {
        if (point > 0) core_buf_put_char(json, ',');
        core_buf_put_char(json, chart_known(view, point, series) ? '0' : '1');
    }
    core_buf_put_char(json, ']');
}

static void row_drawn(const chart_view *view, screenchart_out *out) {
    if (view->state != CHART_DRAWN) return;
    row_labels(view, out);
    for (uint32_t index = 0; index < view->set->count; index++) {
        row_values(view, &view->set->series[index], out->json);
        row_unknown(view, &view->set->series[index], out->json);
    }
    core_buf_truncate(out->text, 0);
    chart_put_told(out->text, view);
    frame_put(out->json, ",'_told':", (core_str_t){0});
    frame_put_string(out->json, core_buf_str(out->text));
    core_buf_put_char(out->json, '}');
    out->spoken += core_buf_len(out->text);
}

static void row_chart(const screenchart *chart, const json_value_t *row, screenchart_out *out) {
    chart_set set;
    chart_set_of(chart, &set);
    const chart_view view = chart_view_of(chart, &set, row);
    out->drawn += SCREENCHART_MORE_DRAWN;
    if (!chart->told && view.state != CHART_CLOSED) {
        frame_put(out->json, ",'_c__~':[", chart->part->name);
        row_drawn(&view, out);
        core_buf_put_char(out->json, ']');
    }
    core_buf_truncate(out->text, 0);
    chart_put_under(out->text, &view);
    frame_put(out->json, ",'_t__~':[", chart->part->name);
    if (core_buf_len(out->text) > 0) {
        frame_put(out->json, "{'text':", (core_str_t){0});
        frame_put_string(out->json, core_buf_str(out->text));
        core_buf_put_char(out->json, '}');
    }
    core_buf_put_char(out->json, ']');
}

void screenchart_row(const screenchart *page, const json_value_t *row, screenchart_out *out) {
    core_str_t written = core_buf_str(out->json);
    if (written.len == 0 || written.ptr[written.len - 1] != '}') return;
    core_buf_truncate(out->json, written.len - 1);
    for (uint32_t index = 0; index < page->doc->part_count; index++) {
        screenchart chart = *page;
        chart.part = &page->doc->parts[index];
        if (chart.part->source == page->source && screendoc_chart_is(chart.part->value)) row_chart(&chart, row, out);
    }
    core_buf_put_char(out->json, '}');
}
