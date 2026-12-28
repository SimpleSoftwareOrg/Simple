#ifndef APPS_CLUB_FACE_MINE_SRC_MINE_LEAD_H
#define APPS_CLUB_FACE_MINE_SRC_MINE_LEAD_H

#include "lib/view/rows/rows.h"

enum { MINE_LEAD_COLUMNS = 23, MINE_LEAD_LISTS = 8, MINE_LEAD_WORDS = 4, MINE_LEAD_LATER_MAX = 20 };
enum {
    MINE_LEAD_SHAPE_SHIFT = 1,
    MINE_LEAD_SHAPE_LEAD = 2,
    MINE_LEAD_SHAPE_LEAD_NOTE = 3,
    MINE_LEAD_SHAPE_HEAD = 4,
    MINE_LEAD_SHAPE_LATER = 5,
    MINE_LEAD_SHAPE_OPEN = 6,
    MINE_LEAD_SHAPE_GONE = 7,
    MINE_LEAD_SHAPE_ERROR = 8,
    MINE_LEAD_SHAPE_WARN = 9
};
enum {
    MINE_LEAD_KEY_ROW = 1,
    MINE_LEAD_KEY_TITLE = 2,
    MINE_LEAD_KEY_DAY_WORDS = 3,
    MINE_LEAD_KEY_TIME_WORDS = 4,
    MINE_LEAD_KEY_POSITION = 5,
    MINE_LEAD_KEY_LINK = 6,
    MINE_LEAD_KEY_TEXT = 7
};

extern const rows_field mine_lead_columns[MINE_LEAD_COLUMNS];
extern const rows_list mine_lead_lists[MINE_LEAD_LISTS];

void mine_lead_fill(rows *builder, const rows_data *shifts);

#endif
