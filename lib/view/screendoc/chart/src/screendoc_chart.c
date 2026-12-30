#include "lib/view/screendoc/chart/screendoc_chart.h"
#include "lib/view/screendoc/compute/screendoc_compute.h"

enum { CHART_POINT_BYTES = 14, CHART_NUMBER_BYTES = 13, CHART_SLICE_BYTES = 48, CHART_PIE_LISTS = 2 };

typedef struct chart_sum {
    size_t charts;
    size_t lists;
    size_t told;
} chart_sum;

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
    bool known = screendoc_column_named(&row, screendoc_text(screendoc_get(bound, "@path"))).known;
    if (!known) return;
    if (!screendoc_measure_of(chart_of(spot), given, &measure)) {
        screendoc_say(spot->judge, spot->where,
                      "is a number or money of the row, {\"@path\":\"...\"}, or a number in juiDivide with a written whole b and at most 3 decimals.");
        return;
    }
    amount_unit(spot, &measure);
    if (!screendoc_chart_is(spot->part->value)) amount_alike(spot, &measure);
}

static size_t charts_length(const json_value_t *part, const char *setting) {
    return screendoc_text(screendoc_get(part, setting)).len;
}

static size_t charts_series(const screendoc *doc, const json_value_t *chart) {
    const json_value_t *children = screendoc_get(chart, "children");
    size_t point = CHART_POINT_BYTES;
    for (size_t index = 0; index < json_len(children); index++) {
        uint32_t place = screendoc_part_named(doc, screendoc_text(json_at(children, index)));
        point += CHART_NUMBER_BYTES;
        if (place == doc->part_count) continue;
        point += charts_length(doc->parts[place].value, "unit");
        if (json_len(children) > 1) point += charts_length(doc->parts[place].value, "label");
    }
    return point;
}

static void charts_add(const screendoc *doc, const json_value_t *part, chart_sum *sum) {
    if (!screendoc_chart_is(part)) return;
    bool pie = screendoc_is(part, "PieChart");
    sum->charts++;
    sum->lists += pie ? CHART_PIE_LISTS : 1 + json_len(screendoc_get(part, "children"));
    sum->told += pie ? SCREENDOC_SLICES_MAX * (CHART_SLICE_BYTES + charts_length(part, "unit")) : SCREENDOC_POINTS_MAX * charts_series(doc, part);
}

void screendoc_charts_judge(screendoc_judge *judge) {
    chart_sum sum = {0};
    for (uint32_t index = 0; index < judge->doc->part_count; index++) charts_add(judge->doc, judge->doc->parts[index].value, &sum);
    screendoc_where where = screendoc_at("components");
    if (sum.charts > SCREENDOC_CHARTS_MAX) {
        screendoc_say(judge, where, "hold more than 6 charts. Make a second block.");
    } else if (sum.lists > SCREENDOC_CHART_LISTS_MAX) {
        screendoc_say(judge, where, "hold charts with more than 12 lists: one for the points of a chart, one for each of its Series. Take some out.");
    } else if (sum.told > SCREENDOC_CHART_TOLD_MAX) {
        screendoc_say(judge, where, "hold charts that take more than 5200 bytes to tell with 31 points. Take a Series out, or write shorter labels.");
    }
}
