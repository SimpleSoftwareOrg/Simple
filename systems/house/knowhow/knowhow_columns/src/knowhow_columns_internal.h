#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_COLUMNS_SRC_KNOWHOW_COLUMNS_INTERNAL_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_COLUMNS_SRC_KNOWHOW_COLUMNS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_columns/knowhow_columns.h"
#include "systems/house/knowhow/knowhow_pieces/knowhow_pieces.h"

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
    KNOWHOW_COLUMNS_KEY_STATE = 12,
    KNOWHOW_COLUMNS_KEY_CHECKED_ON = 13,
    KNOWHOW_COLUMNS_KEY_CHECKED_VERSION = 14,
    KNOWHOW_COLUMNS_KEY_CHECKED_BY = 15,
    KNOWHOW_COLUMNS_KEY_READERS = 16,
    KNOWHOW_COLUMNS_KEY_MAY_CHANGE = 17,
    KNOWHOW_COLUMNS_KEY_PIECES = 18,
    KNOWHOW_COLUMNS_KEY_NEXT = 19,
    KNOWHOW_COLUMNS_KEY_ACCESS_WORDS = 20,
    KNOWHOW_COLUMNS_KEY_CHECK_WORDS = 21,
    KNOWHOW_COLUMNS_KEY_READ_WORDS = 22,
    KNOWHOW_COLUMNS_KEY_STATE_WORDS = 23
};

enum {
    KNOWHOW_COLUMNS_KEY_WORDS = 2,
    KNOWHOW_COLUMNS_KEY_LINK_STATE = 4,
    KNOWHOW_COLUMNS_KEY_LINK_STATE_WORDS = 5
};

enum {
    KNOWHOW_COLUMNS_KEY_HITS = 4,
    KNOWHOW_COLUMNS_KEY_SNIPPET = 5
};

enum {
    KNOWHOW_COLUMNS_KEY_ON = 24,
    KNOWHOW_COLUMNS_KEY_FIRST = 25
};

typedef enum knowhow_columns_state_choice {
    KNOWHOW_COLUMNS_STATE_STAFF = 0,
    KNOWHOW_COLUMNS_STATE_OWNERS_ONLY = 1,
    KNOWHOW_COLUMNS_STATE_CHECKED = 2,
    KNOWHOW_COLUMNS_STATE_NOT_CHECKED = 3,
    KNOWHOW_COLUMNS_STATE_READ = 4,
    KNOWHOW_COLUMNS_STATE_MUST_READ = 5,
    KNOWHOW_COLUMNS_STATE_ARCHIVED = 6,
    KNOWHOW_COLUMNS_STATE_COUNT = 7
} knowhow_columns_state_choice;

void knowhow_columns_put_head(rows *builder, uint32_t article, bool has_text, core_str_t title);
void knowhow_columns_put_tags(rows *builder, core_str_t tags);
void knowhow_columns_put_whom(rows *builder, const knowhow_columns_article *article);
void knowhow_columns_put_link_to(rows *builder, uint8_t key, uint32_t article, uint32_t line);
bool knowhow_columns_format_piece(const knowhow_columns_detail *detail, const knowhow_piece *piece, core_str_t *words);
void knowhow_columns_put_by(rows *builder, core_str_t editor_name, uint32_t person);
void knowhow_columns_put_id_value(rows *builder, uint32_t number);
void knowhow_columns_put_named_key(rows *builder, uint8_t key, core_str_t name, uint32_t person);
void knowhow_columns_put_state(rows *builder, uint8_t state_key, uint8_t words_key, uint32_t state);

#endif
