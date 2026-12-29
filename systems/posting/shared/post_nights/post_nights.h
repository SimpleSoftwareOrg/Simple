#ifndef SYSTEMS_POSTING_SHARED_POST_NIGHTS_POST_NIGHTS_H
#define SYSTEMS_POSTING_SHARED_POST_NIGHTS_POST_NIGHTS_H

#include <stdbool.h>
#include <stdint.h>

enum { POST_NIGHTS_ID_BYTES = 16, POST_NIGHTS_MOST = 8, POST_NIGHTS_ROWS = 32, POST_NIGHTS_NONE = 8, POST_NIGHTS_END_UNKNOWN = 0 };

typedef enum post_nights_use {
    POST_NIGHTS_DRAFT = 0,
    POST_NIGHTS_WAITS = 1,
    POST_NIGHTS_FINISHED = 2
} post_nights_use;

typedef struct post_nights_row {
    int64_t end_utc[POST_NIGHTS_MOST];
    uint8_t event_ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES];
    uint8_t post_id[POST_NIGHTS_ID_BYTES];
    uint8_t count;
    uint8_t use;
    uint8_t reserved[6];
} post_nights_row;

typedef struct post_nights_book {
    post_nights_row rows[POST_NIGHTS_ROWS];
} post_nights_book;

typedef struct post_nights_list {
    const uint8_t (*event_ids)[POST_NIGHTS_ID_BYTES];
    const int64_t *end_utc;
    const uint8_t *post_id;
    uint8_t count;
    uint8_t reserved[7];
} post_nights_list;

__attribute__((warn_unused_result)) bool post_nights_set(post_nights_book *book, const post_nights_list *list, int64_t now_utc);
__attribute__((warn_unused_result)) const post_nights_row *post_nights_find(const post_nights_book *book, const uint8_t post_id[POST_NIGHTS_ID_BYTES]);
__attribute__((warn_unused_result)) bool post_nights_has_room(const post_nights_book *book, const uint8_t post_id[POST_NIGHTS_ID_BYTES], int64_t now_utc);
__attribute__((warn_unused_result)) bool post_nights_same(const post_nights_book *book, const post_nights_list *list);
__attribute__((warn_unused_result)) const post_nights_row *post_nights_gives_way(const post_nights_book *book, const uint8_t post_id[POST_NIGHTS_ID_BYTES],
                                                                                 int64_t now_utc);
void post_nights_note_use(post_nights_book *book, const uint8_t post_id[POST_NIGHTS_ID_BYTES], post_nights_use use);
__attribute__((warn_unused_result)) uint32_t post_nights_place(const post_nights_row *row, const uint8_t event_id[POST_NIGHTS_ID_BYTES]);
__attribute__((warn_unused_result)) bool post_nights_is_over(const post_nights_row *row, int64_t now_utc);
__attribute__((warn_unused_result)) int64_t post_nights_last_end(const post_nights_row *row);
void post_nights_event_end(post_nights_book *book, const uint8_t event_id[POST_NIGHTS_ID_BYTES], int64_t end_utc);

_Static_assert(sizeof(post_nights_row) == 216, "a row is 216 bytes");
_Static_assert(sizeof(post_nights_book) == 6912, "a book is 6912 bytes");
_Static_assert(sizeof(post_nights_list) == 32, "a list is 32 bytes");

#endif
