#ifndef LIB_VIEW_SCREENCHART_SCREENCHART_H
#define LIB_VIEW_SCREENCHART_SCREENCHART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screendoc/chart/screendoc_chart.h"

typedef struct screenchart {
    const screendoc *doc;
    const screendoc_part *part;
    core_str_t key;
    core_str_t today;
    uint32_t source;
    uint32_t classes_left_out;
    bool told;
    uint8_t reserved[7];
} screenchart;

typedef struct screenchart_out {
    core_buf_t *json;
    core_buf_t *text;
    uint64_t spoken;
    uint64_t drawn;
} screenchart_out;

__attribute__((warn_unused_result)) bool screenchart_parts(const screenchart *page, core_buf_t *json, core_buf_t *text);
void screenchart_row(const screenchart *page, const json_value_t *row, screenchart_out *out);

#endif
