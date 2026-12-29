#ifndef APPS_CLUB_FACE_APPROVAL_APPROVAL_H
#define APPS_CLUB_FACE_APPROVAL_APPROVAL_H

#include "lib/view/rows/rows.h"

extern const rows_table face_approval_table;

void face_approval_fill(rows *builder, const void *subject);

#endif
