#include "lib/fmt/eutime/eutime.h"
#include "lib/view/face/face_words.h"
#include "lib/view/screenchart/src/screenchart_internal.h"
#include "lib/view/words/words.h"

enum { WORDS_WEEKDAY = 3, WORDS_WEEK = 7, WORDS_NAMED_MOST = 6 };

static const char words_gap[] = "\xC2\xA0";
static const char words_euro[] = "\xE2\x82\xAC";

static void words_put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static bool words_put_day(core_buf_t *out, const chart_view *view, core_str_t date, bool whole) {
    char place[WORDS_DAY_BYTES];
    int32_t day = 0;
    if (!eutime_day_from_text(date, &day)) return false;
    core_str_t text = {place, words_day_text(day, place, sizeof place)};
    if (text.len <= WORDS_WEEKDAY + 1) return false;
    if (whole) core_buf_put_str(out, text);
    else if (view->count <= WORDS_WEEK) core_buf_put_str(out, (core_str_t){text.ptr, WORDS_WEEKDAY});
    else core_buf_put_str(out, (core_str_t){text.ptr + WORDS_WEEKDAY + 1, text.len - WORDS_WEEKDAY - 1});
    return true;
}

static core_str_t words_picked(const json_value_t *args, const json_value_t *point) {
    core_str_t state = screendoc_text(json_obj_get(point, screendoc_text(screendoc_get(screendoc_get(args, "value"), "@path"))));
    const json_value_t *written = json_obj_get(screendoc_get(args, "from"), state);
    const json_value_t *otherwise = screendoc_get(args, "otherwise");
    if (written != NULL) return screendoc_text(written);
    if (json_type(otherwise) == JSON_STRING) return screendoc_text(otherwise);
    return screendoc_text(json_obj_get(point, screendoc_text(screendoc_get(otherwise, "@path"))));
}

void chart_put_name(core_buf_t *out, const chart_view *view, uint32_t point, bool whole) {
    const json_value_t *part = view->chart->part->value;
    const json_value_t *label = screendoc_get(part, "label");
    const json_value_t *row = json_at(view->list, point);
    const json_value_t *args = screendoc_get(label, "args");
    core_str_t text = args != NULL ? words_picked(args, row) : screendoc_text(json_obj_get(row, screendoc_text(screendoc_get(label, "@path"))));
    if (args == NULL && words_put_day(out, view, text, whole)) return;
    core_buf_put_str(out, text.len > 0 ? text : screendoc_text(screendoc_get(part, "unknown")));
}

void chart_put_label(core_buf_t *out, const chart_series *series) {
    core_buf_put_str(out, series->label);
    if (!series->measure.money && series->unit.len == 0) return;
    words_put(out, " (");
    core_buf_put_str(out, series->measure.money ? core_str_from_cstr(words_euro) : series->unit);
    core_buf_put_char(out, ')');
}

static void words_put_value(core_buf_t *out, const chart_series *series, int64_t value) {
    face_words words = {0};
    if (series->measure.money) {
        core_buf_put_str(out, face_words_money(&words, value));
        return;
    }
    core_buf_put_str(out, face_words_decimal(&words, value, series->measure.decimals));
    if (series->unit.len == 0) return;
    words_put(out, words_gap);
    core_buf_put_str(out, series->unit);
}

static void words_put_cell(core_buf_t *out, const chart_view *view, const chart_series *series, uint32_t point) {
    int64_t value = 0;
    if (chart_cell_of(json_at(view->list, point), series, &value) != CHART_UNKNOWN) words_put_value(out, series, value);
    else core_buf_put_str(out, screendoc_text(screendoc_get(view->chart->part->value, "unknown")));
}

static void words_put_point(core_buf_t *out, const chart_view *view, uint32_t point) {
    chart_put_name(out, view, point, true);
    for (uint32_t index = 0; index < view->series; index++) {
        const chart_series series = chart_series_at(view->chart, index);
        words_put(out, index == 0 ? ": " : ", ");
        if (view->series > 1) {
            core_buf_put_str(out, series.label);
            core_buf_put_char(out, ' ');
        }
        words_put_cell(out, view, &series, point);
    }
}

void chart_put_slice(core_buf_t *out, const chart_view *view, uint32_t point) {
    const chart_series series = chart_series_at(view->chart, 0);
    chart_put_name(out, view, point, false);
    core_buf_put_char(out, ' ');
    words_put_cell(out, view, &series, point);
}

static void words_put_points(core_buf_t *out, const chart_view *view) {
    if (view->count == 0) core_buf_put_str(out, screendoc_text(screendoc_get(view->chart->part->value, "unknown")));
    for (uint32_t point = 0; point < view->count; point++) {
        if (point > 0) words_put(out, "; ");
        words_put_point(out, view, point);
    }
}

void chart_put_told(core_buf_t *out, const chart_view *view) {
    core_buf_put_str(out, screendoc_text(screendoc_get(screendoc_get(view->chart->part->value, "@accessibility"), "label")));
    words_put(out, ". ");
    words_put_points(out, view);
    core_buf_put_char(out, '.');
}

static void words_put_unknown(core_buf_t *out, const chart_view *view) {
    uint32_t named = 0;
    for (uint32_t point = 0; point < view->count; point++) {
        if (chart_unknown(view, point) != view->series) continue;
        named++;
        if (named > WORDS_NAMED_MOST) continue;
        if (named > 1) words_put(out, ", ");
        chart_put_name(out, view, point, false);
    }
    if (named > WORDS_NAMED_MOST) {
        words_put(out, " and ");
        core_buf_put_u64(out, named - WORDS_NAMED_MOST);
        words_put(out, " more");
    }
    if (named == 0) return;
    words_put(out, ": ");
    core_buf_put_str(out, screendoc_text(screendoc_get(view->chart->part->value, "unknown")));
}

static void words_put_partly(core_buf_t *out, const chart_view *view) {
    size_t begun = core_buf_len(out);
    words_put_unknown(out, view);
    for (uint32_t point = 0; point < view->count; point++) {
        uint32_t unknown = chart_unknown(view, point);
        if (unknown == 0 || unknown == view->series) continue;
        if (core_buf_len(out) > begun) words_put(out, "; ");
        words_put_point(out, view, point);
    }
}

void chart_put_under(core_buf_t *out, const chart_view *view) {
    if (view->state == CHART_TOLD) {
        words_put_points(out, view);
    } else if (view->state == CHART_DRAWN) {
        words_put_partly(out, view);
    } else {
        words_put(out, "Too many for one chart: ");
        core_buf_put_u64(out, view->count);
        words_put(out, ", at most ");
        core_buf_put_u64(out, chart_most(view->chart));
        core_buf_put_char(out, '.');
    }
}
