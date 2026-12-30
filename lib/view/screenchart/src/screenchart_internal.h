#ifndef LIB_VIEW_SCREENCHART_SRC_SCREENCHART_INTERNAL_H
#define LIB_VIEW_SCREENCHART_SRC_SCREENCHART_INTERNAL_H

#include "lib/view/screenchart/screenchart.h"

typedef struct chart_series {
    const screendoc_part *part;
    core_str_t known;
    screendoc_measure measure;
} chart_series;

typedef struct chart_set {
    chart_series series[SCREENDOC_SERIES_MAX];
    uint32_t count;
    uint8_t reserved[4];
} chart_set;

typedef enum { CHART_KNOWN = 0, CHART_UNKNOWN, CHART_BEYOND, CHART_VAST } chart_cell;

typedef enum { CHART_DRAWN = 0, CHART_TOLD, CHART_MANY, CHART_CLOSED } chart_state;

typedef struct chart_view {
    const screenchart *chart;
    const chart_set *set;
    const json_value_t *list;
    uint32_t count;
    chart_state state;
    bool weekdays;
    uint8_t reserved[7];
} chart_view;

__attribute__((warn_unused_result)) bool chart_is_pie(const screenchart *chart);
__attribute__((warn_unused_result)) uint32_t chart_most(const screenchart *chart);
void chart_set_of(const screenchart *chart, chart_set *set);
__attribute__((warn_unused_result)) chart_cell chart_cell_of(const json_value_t *point, const chart_series *series, int64_t *value);
__attribute__((warn_unused_result)) bool chart_known(const chart_view *view, uint32_t point, const chart_series *series);
__attribute__((warn_unused_result)) uint32_t chart_unknown(const chart_view *view, uint32_t point);
__attribute__((warn_unused_result)) chart_view chart_view_of(const screenchart *chart, const chart_set *set, const json_value_t *row);

__attribute__((warn_unused_result)) bool chart_in_a_week(const chart_view *view);
void chart_put_name(core_buf_t *out, const chart_view *view, uint32_t point, bool whole);
void chart_put_label(core_buf_t *out, const chart_series *series);
void chart_put_slice(core_buf_t *out, const chart_view *view, uint32_t point);
void chart_put_told(core_buf_t *out, const chart_view *view);
void chart_put_under(core_buf_t *out, const chart_view *view);

#endif
