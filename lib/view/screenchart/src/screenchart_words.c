#include "lib/fmt/eutime/eutime.h"
#include "lib/view/face/face_words.h"
#include "lib/view/screenchart/src/screenchart_internal.h"
#include "lib/view/words/words.h"

enum { WORDS_WEEKDAY = 3, WORDS_WEEK = 7, WORDS_NAMED_MOST = 6, WORDS_NAME_BYTES = 21, WORDS_AFTER_FIRST = 0xC0, WORDS_AFTER = 0x80 };

_Static_assert(WORDS_NAME_BYTES + sizeof "\xE2\x80\xA6" - 1 == SCREENDOC_POINT_BYTES, "a name that is cut has the bytes that the checker counts");
_Static_assert((int)WORDS_NAMED_MOST == (int)SCREENDOC_POINTS_NAMED, "the checker counts as many names under a chart as there can be");

static const char words_gap[] = "\xC2\xA0";
static const char words_euro[] = "\xE2\x82\xAC";

static void words_put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static core_str_t words_setting(const screendoc_part *part, const char *name) {
    return screendoc_text(screendoc_get(part->value, name));
}

static core_str_t words_unknown(const chart_view *view) {
    return words_setting(view->chart->part, "unknown");
}

static bool words_day_of(const chart_view *view, uint32_t point, int32_t *day) {
    const json_value_t *label = screendoc_get(view->chart->part->value, "label");
    core_str_t path = screendoc_text(screendoc_get(label, "@path"));
    return path.len > 0 && eutime_day_from_text(screendoc_text(json_obj_get(json_at(view->list, point), path)), day);
}

bool chart_in_a_week(const chart_view *view) {
    int32_t first = INT32_MAX;
    int32_t last = INT32_MIN;
    for (uint32_t point = 0; point < view->count; point++) {
        int32_t day = 0;
        if (!words_day_of(view, point, &day)) continue;
        first = day < first ? day : first;
        last = day > last ? day : last;
    }
    return view->count <= WORDS_WEEK && first <= last && (int64_t)last - first < WORDS_WEEK;
}

static bool words_put_day(core_buf_t *out, const chart_view *view, uint32_t point, bool whole) {
    face_words words = {0};
    int32_t day = 0;
    if (!words_day_of(view, point, &day)) return false;
    if (!eutime_day_from_text(view->chart->today, &words.today)) words.today = day;
    core_str_t text = face_words_day(&words, day);
    if (text.len <= WORDS_WEEKDAY + 1) return false;
    if (whole) core_buf_put_str(out, text);
    else if (view->weekdays) core_buf_put_str(out, (core_str_t){text.ptr, WORDS_WEEKDAY});
    else core_buf_put_str(out, (core_str_t){text.ptr + WORDS_WEEKDAY + 1, text.len - WORDS_WEEKDAY - 1});
    return true;
}

static void words_put_cut(core_buf_t *out, core_str_t text) {
    size_t most = WORDS_NAME_BYTES;
    if (text.len <= SCREENDOC_POINT_BYTES) {
        core_buf_put_str(out, text);
        return;
    }
    while (most > 0 && ((unsigned char)text.ptr[most] & WORDS_AFTER_FIRST) == WORDS_AFTER) most--;
    core_buf_put_str(out, (core_str_t){text.ptr, most});
    words_put(out, "\xE2\x80\xA6");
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
    const json_value_t *label = screendoc_get(view->chart->part->value, "label");
    const json_value_t *row = json_at(view->list, point);
    const json_value_t *args = screendoc_get(label, "args");
    core_str_t text = args != NULL ? words_picked(args, row) : screendoc_text(json_obj_get(row, screendoc_text(screendoc_get(label, "@path"))));
    if (args == NULL && words_put_day(out, view, point, whole)) return;
    words_put_cut(out, text.len > 0 ? text : words_unknown(view));
}

void chart_put_label(core_buf_t *out, const chart_series *series) {
    core_str_t unit = words_setting(series->part, "unit");
    core_buf_put_str(out, words_setting(series->part, "label"));
    if (!series->measure.money && unit.len == 0) return;
    words_put(out, " (");
    core_buf_put_str(out, series->measure.money ? core_str_from_cstr(words_euro) : unit);
    core_buf_put_char(out, ')');
}

static void words_put_value(core_buf_t *out, const chart_series *series, int64_t value) {
    core_str_t unit = words_setting(series->part, "unit");
    face_words words = {0};
    if (series->measure.money) {
        core_buf_put_str(out, face_words_money(&words, value));
        return;
    }
    core_buf_put_str(out, face_words_decimal(&words, value, series->measure.decimals));
    if (unit.len == 0) return;
    words_put(out, words_gap);
    core_buf_put_str(out, unit);
}

static void words_put_cell(core_buf_t *out, const chart_view *view, const chart_series *series, uint32_t point) {
    int64_t value = 0;
    switch (chart_cell_of(json_at(view->list, point), series, &value)) {
    case CHART_UNKNOWN: core_buf_put_str(out, words_unknown(view)); break;
    case CHART_VAST: words_put(out, "too large"); break;
    case CHART_KNOWN:
    case CHART_BEYOND: words_put_value(out, series, value); break;
    }
}

static void words_put_point(core_buf_t *out, const chart_view *view, uint32_t point) {
    chart_put_name(out, view, point, true);
    for (uint32_t index = 0; index < view->set->count; index++) {
        const chart_series *series = &view->set->series[index];
        words_put(out, index == 0 ? ": " : ", ");
        if (view->set->count > 1) {
            core_buf_put_str(out, words_setting(series->part, "label"));
            core_buf_put_char(out, ' ');
        }
        words_put_cell(out, view, series, point);
    }
}

void chart_put_slice(core_buf_t *out, const chart_view *view, uint32_t point) {
    const chart_series *series = &view->set->series[0];
    chart_put_name(out, view, point, false);
    if (!chart_known(view, point, series)) return;
    core_buf_put_char(out, ' ');
    words_put_cell(out, view, series, point);
}

static void words_put_points(core_buf_t *out, const chart_view *view) {
    if (view->count == 0) core_buf_put_str(out, words_unknown(view));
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

static void words_put_partly(core_buf_t *out, const chart_view *view, uint32_t point) {
    bool first = true;
    if (chart_unknown(view, point) == view->set->count) return;
    for (uint32_t index = 0; index < view->set->count; index++) {
        const chart_series *series = &view->set->series[index];
        if (chart_known(view, point, series)) continue;
        words_put(out, first ? " (" : ", ");
        core_buf_put_str(out, words_setting(series->part, "label"));
        first = false;
    }
    core_buf_put_char(out, ')');
}

static void words_put_unknown(core_buf_t *out, const chart_view *view) {
    uint32_t named = 0;
    for (uint32_t point = 0; point < view->count; point++) {
        if (chart_unknown(view, point) == 0) continue;
        named++;
        if (named > WORDS_NAMED_MOST) continue;
        if (named > 1) words_put(out, ", ");
        chart_put_name(out, view, point, false);
        words_put_partly(out, view, point);
    }
    if (named > WORDS_NAMED_MOST) {
        words_put(out, " and ");
        core_buf_put_u64(out, named - WORDS_NAMED_MOST);
        words_put(out, " more");
    }
    if (named == 0) return;
    words_put(out, ": ");
    core_buf_put_str(out, words_unknown(view));
}

void chart_put_under(core_buf_t *out, const chart_view *view) {
    switch (view->state) {
    case CHART_CLOSED: break;
    case CHART_DRAWN: words_put_unknown(out, view); break;
    case CHART_TOLD: words_put_points(out, view); break;
    case CHART_MANY:
        words_put(out, "Too many for one chart: ");
        core_buf_put_u64(out, view->count);
        words_put(out, ", at most ");
        core_buf_put_u64(out, chart_most(view->chart));
        core_buf_put_char(out, '.');
        break;
    }
}
