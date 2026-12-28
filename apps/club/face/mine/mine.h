#ifndef APPS_CLUB_FACE_MINE_MINE_H
#define APPS_CLUB_FACE_MINE_MINE_H

#include <stdint.h>

#include "lib/view/rows/rows.h"

extern const rows_table mine_table;
extern const rows_table mine_next_table;

void mine_fill(rows *builder, const rows_data *shifts);
void mine_next_fill(rows *builder, const rows_data *shifts, int64_t now_utc);

#endif
