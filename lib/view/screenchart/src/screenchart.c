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

static void parts_series(const screenchart *chart, core_buf_t *json, core_buf_t *text) {
    const screenchart above = {.doc = chart->doc, .part = &chart->doc->parts[chart->part->above - 1], .key = chart->key};
    uint32_t index = 0;
    while (index + 1 < chart_series_count(&above) && !core_str_eq(chart_series_at(&above, index).name, chart->part->name)) index++;
    const chart_series series = chart_series_at(&above, index);
    core_str_t color = screendoc_text(screendoc_get(chart->part->value, "color"));
    parts_open(chart, json, "\"");
    frame_put(json, ",'component':'Series'", chart->key);
    frame_put(json, parts_catalog, chart->key);
    frame_put(json, ",'label':", chart->key);
    core_buf_truncate(text, 0);
    chart_put_label(text, &series);
    frame_put_string(json, core_buf_str(text));
    if (color.len > 0) frame_put(json, ",'color':'~'", color);
    frame_put(json, ",'values':{'@path':'~'}}", chart->part->name);
}

static void parts_children(const screenchart *chart, core_buf_t *json) {
    core_buf_put_str(json, core_str_from_cstr(",\"children\":["));
    for (uint32_t index = 0; index < chart_series_count(chart); index++) {
        frame_put(json, index > 0 ? ",'~__" : "'~__", chart->key);
        core_buf_put_str(json, chart_series_at(chart, index).name);
        core_buf_put_char(json, '"');
    }
    core_buf_put_char(json, ']');
}

static void parts_drawn(const screenchart *chart, core_buf_t *json) {
    parts_open(chart, json, "__drawn\"");
    frame_put(json, ",'component':'Column','children':{'path':'_c__~'", chart->part->name);
    frame_put(json, ",'componentId':'~__", chart->key);
    core_buf_put_str(json, chart->part->name);
    core_buf_put_str(json, core_str_from_cstr("__chart\"}}"));
    parts_open(chart, json, "__chart\"");
    frame_put(json, ",'component':'~'", screendoc_text(screendoc_get(chart->part->value, "component")));
    frame_put(json, parts_catalog, chart->key);
    frame_put(json, ",'labels':{'@path':'_labels'},'@accessibility':{'label':{'@path':'_told'}},'decimals':", chart->key);
    core_buf_put_u64(json, chart_series_at(chart, 0).measure.decimals);
    if (chart_is_pie(chart)) frame_put(json, ",'values':{'@path':'_values'}", chart->key);
    else parts_children(chart, json);
    core_buf_put_char(json, '}');
}

static void parts_chart(const screenchart *chart, core_buf_t *json) {
    int64_t weight = 0;
    parts_open(chart, json, "\"");
    if (json_get_i64(screendoc_get(chart->part->value, "weight"), &weight)) {
        frame_put(json, ",'weight':", chart->key);
        core_buf_put_u64(json, (uint64_t)weight);
    }
    frame_put(json, ",'component':'Column','children':[", chart->key);
    if (!chart->told) {
        frame_put(json, "'~__", chart->key);
        core_buf_put_str(json, chart->part->name);
        core_buf_put_str(json, core_str_from_cstr("__drawn\","));
    }
    frame_put(json, "'~__", chart->key);
    core_buf_put_str(json, chart->part->name);
    core_buf_put_str(json, core_str_from_cstr("__said\"]}"));
    parts_open(chart, json, "__said\"");
    frame_put(json, ",'component':'Column','children':{'path':'_t__~','componentId':'_state'}}", chart->part->name);
    if (!chart->told) parts_drawn(chart, json);
}

bool screenchart_parts(const screenchart *page, core_buf_t *json, core_buf_t *text) {
    if (screendoc_chart_is(page->part->value)) parts_chart(page, json);
    else if (!screendoc_is(page->part->value, "Series")) return false;
    else if (!page->told) parts_series(page, json, text);
    return true;
}

static void row_labels(const chart_view *view, screenchart_out *out) {
    bool first = true;
    frame_put(out->json, "{'_labels':[", (core_str_t){0});
    for (uint32_t point = 0; point < view->count; point++) {
        if (chart_unknown(view, point) > 0) continue;
        if (!first) core_buf_put_char(out->json, ',');
        first = false;
        core_buf_truncate(out->text, 0);
        if (chart_is_pie(view->chart)) chart_put_slice(out->text, view, point);
        else chart_put_name(out->text, view, point, false);
        frame_put_string(out->json, core_buf_str(out->text));
    }
    core_buf_put_char(out->json, ']');
}

static void row_values(const chart_view *view, uint32_t index, core_buf_t *json) {
    const chart_series series = chart_series_at(view->chart, index);
    bool first = true;
    frame_put(json, ",'~':[", chart_is_pie(view->chart) ? core_str_from_cstr("_values") : series.name);
    for (uint32_t point = 0; point < view->count; point++) {
        int64_t value = 0;
        if (chart_unknown(view, point) > 0 || chart_cell_of(json_at(view->list, point), &series, &value) != CHART_KNOWN) continue;
        if (!first) core_buf_put_char(json, ',');
        first = false;
        if (value < 0) core_buf_put_char(json, '-');
        core_buf_put_u64(json, (uint64_t)(value < 0 ? -value : value));
    }
    core_buf_put_char(json, ']');
}

static void row_drawn(const chart_view *view, screenchart_out *out) {
    if (view->state != CHART_DRAWN) return;
    row_labels(view, out);
    for (uint32_t index = 0; index < view->series; index++) row_values(view, index, out->json);
    core_buf_truncate(out->text, 0);
    chart_put_told(out->text, view);
    frame_put(out->json, ",'_told':", (core_str_t){0});
    frame_put_string(out->json, core_buf_str(out->text));
    core_buf_put_char(out->json, '}');
    out->spoken += core_buf_len(out->text);
}

static void row_chart(const screenchart *chart, const json_value_t *row, screenchart_out *out) {
    const chart_view view = chart_view_of(chart, row);
    out->drawn += SCREENCHART_MORE_DRAWN;
    if (!chart->told) {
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
