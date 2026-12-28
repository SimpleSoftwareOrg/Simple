#ifndef APPS_CLUB_FACE_READING_READING_H
#define APPS_CLUB_FACE_READING_READING_H

#include <stdbool.h>

#include "lib/view/rows/rows.h"

extern const rows_table reading_table;

void reading_fill(rows *builder, const rows_data *unread, bool cut);

#endif
