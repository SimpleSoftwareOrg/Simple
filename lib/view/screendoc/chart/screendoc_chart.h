#ifndef LIB_VIEW_SCREENDOC_CHART_SCREENDOC_CHART_H
#define LIB_VIEW_SCREENDOC_CHART_SCREENDOC_CHART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screendoc/judge/screendoc_judge.h"

enum {
    SCREENDOC_CHARTS_MAX = 6,
    SCREENDOC_SERIES_MAX = 5,
    SCREENDOC_CHART_VALUES_MAX = 372,
    SCREENDOC_CHART_TOLD_MAX = 5200,
    SCREENDOC_POINTS_MAX = 31,
    SCREENDOC_SLICES_MAX = 8,
    SCREENDOC_POINTS_NAMED = 6,
    SCREENDOC_POINT_BYTES = 24,
    SCREENDOC_UNIT_BYTES = 8,
    SCREENDOC_CHART_DECIMALS_MAX = 3
};

typedef struct screendoc_measure {
    core_str_t path;
    int64_t divisor;
    uint32_t decimals;
    bool money;
    uint8_t reserved[3];
} screendoc_measure;

__attribute__((warn_unused_result)) bool screendoc_chart_is(const json_value_t *part);
__attribute__((warn_unused_result)) const rows_list *screendoc_chart_list(const screendoc_part *part);
__attribute__((warn_unused_result)) bool screendoc_measure_of(const screendoc_part *chart, const json_value_t *given, screendoc_measure *measure);
__attribute__((warn_unused_result)) uint8_t screendoc_rows_shown(const screendoc_source *source);

void screendoc_rows_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_point_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_amount_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_known_judge(const screendoc_spot *spot, const json_value_t *given);
void screendoc_whole_judge(const screendoc_spot *spot);
void screendoc_charts_judge(screendoc_judge *judge);

#endif
