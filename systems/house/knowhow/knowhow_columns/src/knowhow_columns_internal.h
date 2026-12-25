#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_COLUMNS_SRC_KNOWHOW_COLUMNS_INTERNAL_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_COLUMNS_SRC_KNOWHOW_COLUMNS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_columns/knowhow_columns.h"

enum {
    KNOWHOW_COLUMNS_KEY_ID = 1,
    KNOWHOW_COLUMNS_KEY_OPEN = 2,
    KNOWHOW_COLUMNS_KEY_TITLE = 3,
    KNOWHOW_COLUMNS_KEY_TAGS = 4,
    KNOWHOW_COLUMNS_KEY_ACCESS = 5,
    KNOWHOW_COLUMNS_KEY_CHANGED = 6,
    KNOWHOW_COLUMNS_KEY_BY = 7,
    KNOWHOW_COLUMNS_KEY_VERSION = 8,
    KNOWHOW_COLUMNS_KEY_CHECK = 9,
    KNOWHOW_COLUMNS_KEY_READ = 10,
    KNOWHOW_COLUMNS_KEY_FOR_WHOM = 11
};

enum {
    KNOWHOW_COLUMNS_KEY_HITS = 4,
    KNOWHOW_COLUMNS_KEY_SNIPPET = 5
};

void knowhow_columns_put_head(rows *builder, uint32_t article, bool has_text, core_str_t title);
void knowhow_columns_put_by(rows *builder, core_str_t editor_name, uint32_t person);

#endif
