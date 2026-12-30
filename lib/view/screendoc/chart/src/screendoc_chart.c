#include "lib/base/core/narrow.h"
#include "lib/view/screendoc/chart/screendoc_chart.h"
#include "lib/view/screendoc/compute/screendoc_compute.h"

enum { CHART_SERIES_LISTS = 2, CHART_BETWEEN = 2, CHART_DAY_BYTES = 15, CHART_NUMBER_BYTES = 16, CHART_MONEY_BYTES = 22, CHART_GAP_BYTES = 2 };

typedef struct chart_sum {
    size_t charts;
    size_t values;
    size_t told;
} chart_sum;

typedef struct chart_point {
    size_t name;
    size_t numbers;
    size_t labels;
} chart_point;

static const char *const chart_binding[] = {"@path"};

static const screendoc_part *chart_of(const screendoc_spot *spot) {
    if (screendoc_chart_is(spot->part->value)) return spot->part;
    return spot->part->above == 0 ? spot->part : &spot->judge->doc->parts[spot->part->above - 1];
}

static bool chart_inner(const screendoc_spot *spot, screendoc_part *inner) {
    const screendoc_part *chart = chart_of(spot);
    const rows_list *list = screendoc_chart_list(chart);
    if (list == NULL) return false;
    *inner = *chart;
    inner->shape = list->shape;
    return true;
}

static bool chart_says(const screendoc_part *part) {
    const json_value_t *spoken = screendoc_get(part->value, "@accessibility");
    return json_len(spoken) == 1 && screendoc_text(screendoc_get(spoken, "label")).len > 0;
}

static void chart_words(const screendoc_spot *spot) {
    screendoc_where where = {.what = "part", .name = spot->part->name};
    if (!chart_says(spot->part)) {
        screendoc_say(spot->judge, where,
                      "needs \"@accessibility\":{\"label\":\"...\"}, written words alone: what the chart shows. The server puts the numbers behind it.");
    }
    if (screendoc_text(screendoc_get(spot->part->value, "unknown")).len > 0) return;
    screendoc_say(spot->judge, where, "needs words in \"unknown\", such as \"not known\": they stand where a number is not known.");
}

void screendoc_rows_judge(const screendoc_spot *spot, const json_value_t *given) {
    static const char *const keys[] = {"path"};
    const screendoc_part *part = spot->part;
    chart_words(spot);
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(keys, 1))) return;
    if (part->scope != SCREENDOC_ROW || part->shape != part->table->shape) {
        screendoc_say(spot->judge, spot->where,
                      "is a list inside a row of a source. Put the chart into the part that is drawn for each row of the source, not deeper.");
        return;
    }
    screendoc_column column = screendoc_column_named(spot, screendoc_text(screendoc_get(given, "path")));
    if (column.known && !column.list) screendoc_say(spot->judge, spot->where, "needs the path of a list. This path is a single value.");
}

static bool point_written(const json_value_t *pick) {
    const json_value_t *args = screendoc_get(pick, "args");
    const json_value_t *from = screendoc_get(args, "from");
    const json_value_t *otherwise = screendoc_get(args, "otherwise");
    bool written = core_str_eq(screendoc_text(screendoc_get(pick, "@call")), core_str_from_cstr("juiPick"));
    for (size_t index = 0; index < json_len(from); index++) written = written && json_type(json_at(from, index)) == JSON_STRING;
    if (otherwise == NULL || json_type(otherwise) == JSON_STRING) return written;
    return written && json_len(otherwise) == 1 && screendoc_get(otherwise, "@path") != NULL;
}

static void point_column(const screendoc_spot *spot, const json_value_t *given) {
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(chart_binding, 1))) return;
    screendoc_column column = screendoc_column_named(spot, screendoc_text(screendoc_get(given, "@path")));
    if (!column.known || (!column.list && (column.kind == ROWS_COLUMN_DAY || column.kind == ROWS_COLUMN_WORDS))) return;
    screendoc_say(spot->judge, spot->where, "names each point: a day or words of the row. A state gets its words with juiPick.");
}

void screendoc_point_judge(const screendoc_spot *spot, const json_value_t *given) {
    screendoc_part inner;
    screendoc_spot row = *spot;
    if (!chart_inner(spot, &inner)) return;
    row.part = &inner;
    if (point_written(given)) {
        screendoc_words(&row, given);
    } else if (screendoc_get(given, "@call") != NULL) {
        screendoc_say(spot->judge, spot->where, "is {\"@path\":\"...\"}, or juiPick with written words. The server writes a day itself, such as Thu.");
    } else {
        point_column(&row, given);
    }
}

static void amount_unit(const screendoc_spot *spot, const screendoc_measure *measure) {
    const json_value_t *unit = screendoc_get(spot->part->value, "unit");
    screendoc_where where = {.what = "part", .name = spot->part->name, .setting = core_str_from_cstr("unit")};
    if (unit != NULL && measure->money) {
        screendoc_say(spot->judge, where, "is left out for money. The server writes \u20ac.");
    } else if (screendoc_text(unit).len > SCREENDOC_UNIT_BYTES) {
        screendoc_say(spot->judge, where, "is at most 8 bytes, such as ms, MB or %.");
    }
}

static void amount_alike(const screendoc_spot *spot, const screendoc_measure *measure) {
    const screendoc *doc = spot->judge->doc;
    const screendoc_part *chart = chart_of(spot);
    screendoc_measure other;
    uint32_t first = screendoc_part_named(doc, screendoc_text(json_at(screendoc_get(chart->value, "children"), 0)));
    if (first == doc->part_count || !screendoc_measure_of(chart, screendoc_get(doc->parts[first].value, "value"), &other)) return;
    if (other.money == measure->money && other.decimals == measure->decimals) return;
    screendoc_say(spot->judge, spot->where, "is of another kind than the first Series of its chart. Money stands with money, and all have the same decimals.");
}

void screendoc_amount_judge(const screendoc_spot *spot, const json_value_t *given) {
    screendoc_part inner;
    screendoc_measure measure;
    screendoc_spot row = *spot;
    if (!chart_inner(spot, &inner)) return;
    row.part = &inner;
    const json_value_t *bound = screendoc_get(given, "@call") == NULL ? given : screendoc_get(screendoc_get(given, "args"), "a");
    bool known = screendoc_column_drawn(&row, screendoc_text(screendoc_get(bound, "@path"))).known;
    if (!known) return;
    if (!screendoc_measure_of(chart_of(spot), given, &measure)) {
        screendoc_say(spot->judge, spot->where,
                      "is a number or money of the row, {\"@path\":\"...\"}, or a number in juiDivide with a written whole b and at most 3 decimals.");
        return;
    }
    amount_unit(spot, &measure);
    if (!screendoc_chart_is(spot->part->value)) amount_alike(spot, &measure);
}

static bool known_good(core_str_t name) {
    static const char *const good[] = {"known", "whole", "final"};
    for (size_t index = 0; index < sizeof good / sizeof *good; index++) {
        core_str_t word = core_str_from_cstr(good[index]);
        if (name.len < word.len || !core_str_eq((core_str_t){name.ptr + (name.len - word.len), word.len}, word)) continue;
        if (name.len == word.len || name.ptr[name.len - word.len - 1] == '_') return true;
    }
    return false;
}

static const rows_field *known_beside(const screendoc_part *chart, const rows_field *amount, uint32_t *count) {
    core_str_t left = core_str_from_cstr(amount->with == NULL ? "" : amount->with);
    core_str_t name = {0};
    const rows_field *good = NULL;
    *count = 0;
    while (rows_state_next(&left, &name)) {
        const rows_field *beside = rows_table_column(chart->table, amount->shape, name);
        if (beside == NULL) continue;
        (*count)++;
        good = beside->kind == ROWS_COLUMN_SWITCH && known_good(name) ? beside : NULL;
    }
    return *count == 1 ? good : NULL;
}

static const rows_field *known_amount(const screendoc_spot *spot) {
    const screendoc_part *chart = chart_of(spot);
    screendoc_measure measure;
    if (!screendoc_measure_of(chart, screendoc_get(spot->part->value, "value"), &measure)) return NULL;
    return rows_table_column(chart->table, screendoc_chart_list(chart)->shape, measure.path);
}

void screendoc_known_judge(const screendoc_spot *spot, const json_value_t *given) {
    const rows_field *amount = known_amount(spot);
    screendoc_part inner;
    uint32_t count = 0;
    screendoc_spot row = *spot;
    if (!chart_inner(spot, &inner) || !screendoc_only(spot->judge, spot->where, given, screendoc_names_text(chart_binding, 1))) return;
    row.part = &inner;
    core_str_t path = screendoc_text(screendoc_get(given, "@path"));
    if (!screendoc_column_drawn(&row, path).known || amount == NULL) return;
    const rows_field *beside = known_beside(chart_of(spot), amount, &count);
    if (count > 1 || (beside != NULL && core_str_eq(path, core_str_from_cstr(beside->name)))) return;
    screendoc_say(spot->judge, spot->where,
                  "names the fact beside the value that is yes when the value is whole, such as known. One that is no when it is whole, such as estimated, "
                  "cannot be shown in a chart yet.");
}

void screendoc_whole_judge(const screendoc_spot *spot) {
    static const char *const none = ". A chart can only look at one fact that is yes when the value is whole, so it cannot show this value yet.";
    const rows_field *amount = known_amount(spot);
    screendoc_where where = {.what = "part", .name = spot->part->name, .setting = core_str_from_cstr("value")};
    uint32_t count = 0;
    if (amount == NULL) return;
    const rows_field *beside = known_beside(chart_of(spot), amount, &count);
    if (count == 0 || (count == 1 && screendoc_get(spot->part->value, "known") != NULL)) return;
    screendoc_reason reason = {.given = core_str_from_cstr(amount->with), .before = "is not always whole; the facts beside it say so: "};
    reason.after = beside == NULL ? none : ". Name in \"known\" of this part: ";
    reason.more = beside == NULL ? NULL : beside->name;
    screendoc_refuse(spot->judge, where, &reason);
}

uint8_t screendoc_rows_shown(const screendoc_source *source) {
    int64_t rows = 0;
    if (!json_get_i64(screendoc_get(source->value, "rows"), &rows) || rows < 0 || rows > SCREENDOC_ROWS_LEAST) return SCREENDOC_ROWS_LEAST;
    return core_at_most_u8((uint64_t)rows, SCREENDOC_ROWS_LEAST);
}

static size_t charts_length(const json_value_t *part, const char *setting) {
    return screendoc_text(screendoc_get(part, setting)).len;
}

static size_t charts_more(size_t one, size_t other) {
    return one > other ? one : other;
}

static size_t charts_name(const screendoc_part *chart) {
    const rows_list *list = screendoc_chart_list(chart);
    core_str_t path = screendoc_text(screendoc_get(screendoc_get(chart->value, "label"), "@path"));
    const rows_field *field = list == NULL || path.len == 0 ? NULL : rows_table_column(chart->table, list->shape, path);
    return field != NULL && field->kind == ROWS_COLUMN_DAY ? CHART_DAY_BYTES : SCREENDOC_POINT_BYTES;
}

static size_t charts_number(const screendoc_part *chart, const json_value_t *part) {
    screendoc_measure measure;
    if (!screendoc_measure_of(chart, screendoc_get(part, "value"), &measure)) return 0;
    size_t unit = charts_length(part, "unit");
    size_t number = measure.money ? CHART_MONEY_BYTES : CHART_NUMBER_BYTES + (unit > 0 ? unit + CHART_GAP_BYTES : 0);
    return CHART_BETWEEN + charts_more(number, charts_length(chart->value, "unknown"));
}

static chart_point charts_point(const screendoc *doc, const screendoc_part *chart) {
    const json_value_t *children = screendoc_get(chart->value, "children");
    chart_point point = {.name = charts_name(chart) + CHART_BETWEEN};
    if (children == NULL) point.numbers = charts_number(chart, chart->value);
    for (size_t index = 0; index < json_len(children); index++) {
        uint32_t place = screendoc_part_named(doc, screendoc_text(json_at(children, index)));
        if (place == doc->part_count) continue;
        point.numbers += charts_number(chart, doc->parts[place].value);
        if (json_len(children) > 1) point.labels += charts_length(doc->parts[place].value, "label") + 1;
    }
    return point;
}

static void charts_add(const screendoc *doc, const screendoc_part *part, chart_sum *sum) {
    if (!screendoc_chart_is(part->value) || part->source >= doc->source_count) return;
    size_t points = screendoc_is(part->value, "PieChart") ? SCREENDOC_SLICES_MAX : SCREENDOC_POINTS_MAX;
    size_t series = screendoc_is(part->value, "PieChart") ? 1 : json_len(screendoc_get(part->value, "children"));
    size_t rows = screendoc_rows_shown(&doc->sources[part->source]);
    const chart_point point = charts_point(doc, part);
    size_t title = charts_length(screendoc_get(part->value, "@accessibility"), "label") + CHART_BETWEEN;
    sum->charts++;
    sum->values += rows * points * (1 + CHART_SERIES_LISTS * series);
    sum->told += rows * (title + points * (point.name + point.numbers + point.labels));
}

void screendoc_charts_judge(screendoc_judge *judge) {
    chart_sum sum = {0};
    for (uint32_t index = 0; index < judge->doc->part_count; index++) charts_add(judge->doc, &judge->doc->parts[index], &sum);
    screendoc_where where = screendoc_at("components");
    if (sum.charts > SCREENDOC_CHARTS_MAX) {
        screendoc_say(judge, where, "hold more than 6 charts. Make a second block.");
    } else if (sum.values > SCREENDOC_CHART_VALUES_MAX) {
        screendoc_say(judge, where, "hold charts with more than 372 values in the rows that a page always shows: 31 for the points of a BarChart and 62 for "
                                    "each Series, 24 for a PieChart. Take some out, or say in \"rows\" of the source that it is one.");
    } else if (sum.told > SCREENDOC_CHART_TOLD_MAX) {
        screendoc_say(judge, where, "hold charts that take more than 5200 bytes to tell with 31 points, in the rows that a page always shows. "
                           "Take a chart or a "
                                    "Series out, write shorter labels, or say in \"rows\" of the source that it is one.");
    }
}
