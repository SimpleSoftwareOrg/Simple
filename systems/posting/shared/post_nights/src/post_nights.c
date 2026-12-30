#include "systems/posting/shared/post_nights/post_nights.h"

#include <stddef.h>
#include <string.h>

_Static_assert(sizeof(post_nights_row) == 216, "a post names row is 216 bytes");
_Static_assert(sizeof(post_nights_book) == 6912, "a post names book is 6912 bytes");
_Static_assert(sizeof(post_nights_list) == 32, "a post names list is 32 bytes");

static bool post_nights_id_is_zero(const uint8_t *post_id) {
    for (uint32_t index = 0; index < POST_NIGHTS_ID_BYTES; index++) {
        if (post_id[index] != 0) return false;
    }
    return true;
}

static bool post_nights_id_equals(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, POST_NIGHTS_ID_BYTES) == 0;
}

static bool post_nights_post_id_valid(const uint8_t *post_id) {
    if (post_id == NULL) return false;
    return !post_nights_id_is_zero(post_id);
}

static void post_nights_row_clear(post_nights_row *row) {
    memset(row, 0, sizeof *row);
}

static void post_nights_row_store(post_nights_row *row, const post_nights_list *list) {
    post_nights_row_clear(row);
    memcpy(row->post_id, list->post_id, POST_NIGHTS_ID_BYTES);
    row->count = list->count;
    for (uint32_t index = 0; index < list->count; index++) {
        memcpy(row->event_ids[index], list->event_ids[index], POST_NIGHTS_ID_BYTES);
        row->end_utc[index] = list->end_utc[index];
    }
}

static bool post_nights_list_ids_valid(const post_nights_list *list) {
    for (uint32_t index = 0; index < list->count; index++) {
        const uint8_t *event_id = list->event_ids[index];
        if (post_nights_id_is_zero(event_id)) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (post_nights_id_equals(list->event_ids[earlier], event_id)) return false;
        }
    }
    return true;
}

static bool post_nights_list_valid(const post_nights_list *list) {
    if (!post_nights_post_id_valid(list->post_id)) return false;
    if (list->count > POST_NIGHTS_MOST) return false;
    if (list->count == 0) return true;
    if (list->event_ids == NULL || list->end_utc == NULL) return false;
    return post_nights_list_ids_valid(list);
}

static uint32_t post_nights_row_place(const post_nights_book *book, const uint8_t *post_id) {
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        const post_nights_row *row = &book->rows[index];
        if (row->count == 0) continue;
        if (post_nights_id_equals(row->post_id, post_id)) return index;
    }
    return POST_NIGHTS_ROWS;
}

static uint32_t post_nights_free_place(const post_nights_book *book) {
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        if (book->rows[index].count == 0) return index;
    }
    return POST_NIGHTS_ROWS;
}

static uint32_t post_nights_place_used_as(const post_nights_book *book, uint8_t use) {
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        if (book->rows[index].use == use) return index;
    }
    return POST_NIGHTS_ROWS;
}

static uint32_t post_nights_over_place(const post_nights_book *book, int64_t now_utc) {
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        if (book->rows[index].use != POST_NIGHTS_WAITS && post_nights_is_over(&book->rows[index], now_utc)) return index;
    }
    return POST_NIGHTS_ROWS;
}

static uint32_t post_nights_room_place(const post_nights_book *book, int64_t now_utc) {
    uint32_t place = post_nights_free_place(book);
    if (place < POST_NIGHTS_ROWS) return place;
    place = post_nights_over_place(book, now_utc);
    if (place < POST_NIGHTS_ROWS) return place;
    place = post_nights_place_used_as(book, POST_NIGHTS_STOPPED);
    if (place < POST_NIGHTS_ROWS) return place;
    return post_nights_place_used_as(book, POST_NIGHTS_ONLINE);
}

static bool post_nights_row_update(post_nights_row *row, const post_nights_list *list) {
    const uint8_t use = row->use;
    if (list->count == 0) {
        post_nights_row_clear(row);
        return true;
    }
    post_nights_row_store(row, list);
    row->use = use;
    return true;
}

bool post_nights_set(post_nights_book *book, const post_nights_list *list, int64_t now_utc) {
    uint32_t place;
    if (book == NULL || list == NULL) return false;
    if (!post_nights_list_valid(list)) return false;
    place = post_nights_row_place(book, list->post_id);
    if (place < POST_NIGHTS_ROWS) return post_nights_row_update(&book->rows[place], list);
    if (list->count == 0) return true;
    place = post_nights_room_place(book, now_utc);
    if (place >= POST_NIGHTS_ROWS) return false;
    post_nights_row_store(&book->rows[place], list);
    return true;
}

const post_nights_row *post_nights_find(const post_nights_book *book, const uint8_t post_id[POST_NIGHTS_ID_BYTES]) {
    uint32_t place;
    if (book == NULL || post_id == NULL) return NULL;
    if (post_nights_id_is_zero(post_id)) return NULL;
    place = post_nights_row_place(book, post_id);
    if (place >= POST_NIGHTS_ROWS) return NULL;
    return &book->rows[place];
}

bool post_nights_has_room(const post_nights_book *book, const uint8_t post_id[POST_NIGHTS_ID_BYTES], int64_t now_utc) {
    if (book == NULL || post_id == NULL) return false;
    if (!post_nights_post_id_valid(post_id)) return false;
    if (post_nights_find(book, post_id) != NULL) return true;
    return post_nights_room_place(book, now_utc) < POST_NIGHTS_ROWS;
}

const post_nights_row *post_nights_gives_way(const post_nights_book *book, const uint8_t post_id[POST_NIGHTS_ID_BYTES], int64_t now_utc) {
    uint32_t place;
    if (book == NULL || !post_nights_post_id_valid(post_id)) return NULL;
    if (post_nights_row_place(book, post_id) < POST_NIGHTS_ROWS) return NULL;
    place = post_nights_room_place(book, now_utc);
    return place < POST_NIGHTS_ROWS && book->rows[place].count != 0 ? &book->rows[place] : NULL;
}

void post_nights_note_use(post_nights_book *book, const uint8_t post_id[POST_NIGHTS_ID_BYTES], uint8_t use) {
    uint32_t place;
    if (book == NULL || post_id == NULL) return;
    place = post_nights_row_place(book, post_id);
    if (place < POST_NIGHTS_ROWS) book->rows[place].use = use;
}

static bool post_nights_row_same_ids(const post_nights_row *row, const post_nights_list *list) {
    if (row->count != list->count) return false;
    for (uint32_t index = 0; index < list->count; index++) {
        if (!post_nights_id_equals(row->event_ids[index], list->event_ids[index])) return false;
    }
    return true;
}

bool post_nights_same(const post_nights_book *book, const post_nights_list *list) {
    const post_nights_row *row;
    if (book == NULL || list == NULL) return false;
    if (!post_nights_post_id_valid(list->post_id)) return false;
    if (list->count > POST_NIGHTS_MOST) return false;
    if (list->count > 0 && list->event_ids == NULL) return false;
    row = post_nights_find(book, list->post_id);
    if (list->count == 0) return row == NULL;
    if (row == NULL) return false;
    return post_nights_row_same_ids(row, list);
}

uint32_t post_nights_place(const post_nights_row *row, const uint8_t event_id[POST_NIGHTS_ID_BYTES]) {
    uint32_t count;
    if (row == NULL || event_id == NULL) return POST_NIGHTS_NONE;
    count = row->count;
    if (count > POST_NIGHTS_MOST) return POST_NIGHTS_NONE;
    for (uint32_t index = 0; index < count; index++) {
        if (post_nights_id_equals(row->event_ids[index], event_id)) return index;
    }
    return POST_NIGHTS_NONE;
}

bool post_nights_is_over(const post_nights_row *row, int64_t now_utc) {
    uint32_t count;
    if (row == NULL) return true;
    count = row->count;
    if (count > POST_NIGHTS_MOST) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (row->end_utc[index] >= now_utc) return false;
    }
    return true;
}

int64_t post_nights_last_end(const post_nights_row *row) {
    int64_t largest;
    uint32_t count;
    if (row == NULL) return 0;
    count = row->count;
    if (count == 0 || count > POST_NIGHTS_MOST) return 0;
    largest = row->end_utc[0];
    for (uint32_t index = 1; index < count; index++) {
        if (row->end_utc[index] > largest) largest = row->end_utc[index];
    }
    return largest;
}

static void post_nights_row_event_end(post_nights_row *row, const uint8_t *event_id, int64_t end_utc) {
    uint32_t count = row->count;
    if (count > POST_NIGHTS_MOST) return;
    for (uint32_t index = 0; index < count; index++) {
        if (post_nights_id_equals(row->event_ids[index], event_id)) row->end_utc[index] = end_utc;
    }
}

void post_nights_event_end(post_nights_book *book, const uint8_t event_id[POST_NIGHTS_ID_BYTES], int64_t end_utc) {
    if (book == NULL || event_id == NULL) return;
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        post_nights_row_event_end(&book->rows[index], event_id, end_utc);
    }
}
