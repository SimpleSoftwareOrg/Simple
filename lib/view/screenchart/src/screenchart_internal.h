#ifndef LIB_VIEW_SCREENCHART_SRC_SCREENCHART_INTERNAL_H
#define LIB_VIEW_SCREENCHART_SRC_SCREENCHART_INTERNAL_H

#include "lib/view/screenchart/screenchart.h"

typedef struct chart_series {
    const json_value_t *part;
    core_str_t name;
    core_str_t label;
    core_str_t unit;
    screendoc_measure measure;
} chart_series;

typedef enum { CHART_KNOWN = 0, CHART_UNKNOWN, CHART_BEYOND } chart_cell;

typedef enum { CHART_DRAWN = 0, CHART_TOLD, CHART_MANY } chart_state;

typedef struct chart_view {
    const screenchart *chart;
    const json_value_t *list;
    uint32_t count;
    uint32_t series;
    chart_state state;
    uint8_t reserved[4];
} chart_view;

__attribute__((warn_unused_result)) bool chart_is_pie(const screenchart *chart);
__attribute__((warn_unused_result)) uint32_t chart_most(const screenchart *chart);
__attribute__((warn_unused_result)) uint32_t chart_series_count(const screenchart *chart);
__attribute__((warn_unused_result)) chart_series chart_series_at(const screenchart *chart, uint32_t index);
__attribute__((warn_unused_result)) chart_cell chart_cell_of(const json_value_t *point, const chart_series *series, int64_t *value);
__attribute__((warn_unused_result)) uint32_t chart_unknown(const chart_view *view, uint32_t point);
__attribute__((warn_unused_result)) chart_view chart_view_of(const screenchart *chart, const json_value_t *row);

void chart_put_name(core_buf_t *out, const chart_view *view, uint32_t point, bool whole);
void chart_put_label(core_buf_t *out, const chart_series *series);
void chart_put_slice(core_buf_t *out, const chart_view *view, uint32_t point);
void chart_put_told(core_buf_t *out, const chart_view *view);
void chart_put_under(core_buf_t *out, const chart_view *view);

#endif
