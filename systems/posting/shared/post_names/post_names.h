#ifndef SYSTEMS_POSTING_SHARED_POST_NAMES_POST_NAMES_H
#define SYSTEMS_POSTING_SHARED_POST_NAMES_POST_NAMES_H

#include <stdbool.h>
#include <stdint.h>

enum { POST_NAMES_ID_BYTES = 16, POST_NAMES_MOST = 8, POST_NAMES_ROWS = 32, POST_NAMES_NONE = 8 };

typedef struct post_names_row {
    int64_t end_utc[POST_NAMES_MOST];
    uint8_t event_ids[POST_NAMES_MOST][POST_NAMES_ID_BYTES];
    uint8_t post_id[POST_NAMES_ID_BYTES];
    uint8_t count;
    uint8_t reserved[7];
} post_names_row;

typedef struct post_names_book {
    post_names_row rows[POST_NAMES_ROWS];
} post_names_book;

typedef struct post_names_list {
    const uint8_t (*event_ids)[POST_NAMES_ID_BYTES];
    const int64_t *end_utc;
    const uint8_t *post_id;
    uint8_t count;
    uint8_t reserved[7];
} post_names_list;

bool post_names_set(post_names_book *book, const post_names_list *list, int64_t now_utc);
const post_names_row *post_names_find(const post_names_book *book, const uint8_t post_id[POST_NAMES_ID_BYTES]);
bool post_names_has_room(const post_names_book *book, const uint8_t post_id[POST_NAMES_ID_BYTES], int64_t now_utc);
bool post_names_same(const post_names_book *book, const post_names_list *list);
uint32_t post_names_place(const post_names_row *row, const uint8_t event_id[POST_NAMES_ID_BYTES]);
bool post_names_is_over(const post_names_row *row, int64_t now_utc);
int64_t post_names_last_end(const post_names_row *row);
void post_names_event_end(post_names_book *book, const uint8_t event_id[POST_NAMES_ID_BYTES], int64_t end_utc);

_Static_assert(sizeof(post_names_row) == 216, "a row is 216 bytes");
_Static_assert(sizeof(post_names_book) == 6912, "a book is 6912 bytes");
_Static_assert(sizeof(post_names_list) == 32, "a list is 32 bytes");

#endif
