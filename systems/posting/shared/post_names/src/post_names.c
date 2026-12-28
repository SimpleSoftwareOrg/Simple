#include "systems/posting/shared/post_names/post_names.h"

#include <stddef.h>
#include <string.h>

_Static_assert(sizeof(post_names_row) == 216, "a post names row is 216 bytes");
_Static_assert(sizeof(post_names_book) == 6912, "a post names book is 6912 bytes");
_Static_assert(sizeof(post_names_list) == 32, "a post names list is 32 bytes");

static bool post_names_id_is_zero(const uint8_t *post_id) {
    for (uint32_t index = 0; index < POST_NAMES_ID_BYTES; index++) {
        if (post_id[index] != 0) return false;
    }
    return true;
}

static bool post_names_id_equals(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, POST_NAMES_ID_BYTES) == 0;
}

static bool post_names_post_id_valid(const uint8_t *post_id) {
    if (post_id == NULL) return false;
    return !post_names_id_is_zero(post_id);
}

static void post_names_row_clear(post_names_row *row) {
    memset(row, 0, sizeof *row);
}

static void post_names_row_store(post_names_row *row, const post_names_list *list) {
    post_names_row_clear(row);
    memcpy(row->post_id, list->post_id, POST_NAMES_ID_BYTES);
    row->count = list->count;
    for (uint32_t index = 0; index < list->count; index++) {
        memcpy(row->event_ids[index], list->event_ids[index], POST_NAMES_ID_BYTES);
        row->end_utc[index] = list->end_utc[index];
    }
}

static bool post_names_list_ids_valid(const post_names_list *list) {
    for (uint32_t index = 0; index < list->count; index++) {
        const uint8_t *event_id = list->event_ids[index];
        if (post_names_id_is_zero(event_id)) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (post_names_id_equals(list->event_ids[earlier], event_id)) return false;
        }
    }
    return true;
}

static bool post_names_list_valid(const post_names_list *list) {
    if (!post_names_post_id_valid(list->post_id)) return false;
    if (list->count > POST_NAMES_MOST) return false;
    if (list->count == 0) return true;
    if (list->event_ids == NULL || list->end_utc == NULL) return false;
    return post_names_list_ids_valid(list);
}

static uint32_t post_names_row_place(const post_names_book *book, const uint8_t *post_id) {
    for (uint32_t index = 0; index < POST_NAMES_ROWS; index++) {
        const post_names_row *row = &book->rows[index];
        if (row->count == 0) continue;
        if (post_names_id_equals(row->post_id, post_id)) return index;
    }
    return POST_NAMES_ROWS;
}

static uint32_t post_names_free_place(const post_names_book *book) {
    for (uint32_t index = 0; index < POST_NAMES_ROWS; index++) {
        if (book->rows[index].count == 0) return index;
    }
    return POST_NAMES_ROWS;
}

static uint32_t post_names_over_place(const post_names_book *book, int64_t now_utc) {
    for (uint32_t index = 0; index < POST_NAMES_ROWS; index++) {
        if (post_names_is_over(&book->rows[index], now_utc)) return index;
    }
    return POST_NAMES_ROWS;
}

static uint32_t post_names_room_place(const post_names_book *book, int64_t now_utc) {
    uint32_t place = post_names_free_place(book);
    if (place < POST_NAMES_ROWS) return place;
    return post_names_over_place(book, now_utc);
}

static bool post_names_row_update(post_names_row *row, const post_names_list *list) {
    if (list->count == 0) {
        post_names_row_clear(row);
        return true;
    }
    post_names_row_store(row, list);
    return true;
}

bool post_names_set(post_names_book *book, const post_names_list *list, int64_t now_utc) {
    uint32_t place;
    if (book == NULL || list == NULL) return false;
    if (!post_names_list_valid(list)) return false;
    place = post_names_row_place(book, list->post_id);
    if (place < POST_NAMES_ROWS) return post_names_row_update(&book->rows[place], list);
    if (list->count == 0) return true;
    place = post_names_room_place(book, now_utc);
    if (place >= POST_NAMES_ROWS) return false;
    post_names_row_store(&book->rows[place], list);
    return true;
}

const post_names_row *post_names_find(const post_names_book *book, const uint8_t post_id[POST_NAMES_ID_BYTES]) {
    uint32_t place;
    if (book == NULL || post_id == NULL) return NULL;
    if (post_names_id_is_zero(post_id)) return NULL;
    place = post_names_row_place(book, post_id);
    if (place >= POST_NAMES_ROWS) return NULL;
    return &book->rows[place];
}

bool post_names_has_room(const post_names_book *book, const uint8_t post_id[POST_NAMES_ID_BYTES], int64_t now_utc) {
    if (book == NULL || post_id == NULL) return false;
    if (!post_names_post_id_valid(post_id)) return false;
    if (post_names_find(book, post_id) != NULL) return true;
    return post_names_room_place(book, now_utc) < POST_NAMES_ROWS;
}

static bool post_names_row_same_ids(const post_names_row *row, const post_names_list *list) {
    if (row->count != list->count) return false;
    for (uint32_t index = 0; index < list->count; index++) {
        if (!post_names_id_equals(row->event_ids[index], list->event_ids[index])) return false;
    }
    return true;
}

bool post_names_same(const post_names_book *book, const post_names_list *list) {
    const post_names_row *row;
    if (book == NULL || list == NULL) return false;
    if (!post_names_post_id_valid(list->post_id)) return false;
    if (list->count > POST_NAMES_MOST) return false;
    if (list->count > 0 && list->event_ids == NULL) return false;
    row = post_names_find(book, list->post_id);
    if (list->count == 0) return row == NULL;
    if (row == NULL) return false;
    return post_names_row_same_ids(row, list);
}

uint32_t post_names_place(const post_names_row *row, const uint8_t event_id[POST_NAMES_ID_BYTES]) {
    uint32_t count;
    if (row == NULL || event_id == NULL) return POST_NAMES_NONE;
    count = row->count;
    if (count > POST_NAMES_MOST) return POST_NAMES_NONE;
    for (uint32_t index = 0; index < count; index++) {
        if (post_names_id_equals(row->event_ids[index], event_id)) return index;
    }
    return POST_NAMES_NONE;
}

bool post_names_is_over(const post_names_row *row, int64_t now_utc) {
    uint32_t count;
    if (row == NULL) return true;
    count = row->count;
    if (count > POST_NAMES_MOST) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (row->end_utc[index] >= now_utc) return false;
    }
    return true;
}

int64_t post_names_last_end(const post_names_row *row) {
    int64_t largest;
    uint32_t count;
    if (row == NULL) return 0;
    count = row->count;
    if (count == 0 || count > POST_NAMES_MOST) return 0;
    largest = row->end_utc[0];
    for (uint32_t index = 1; index < count; index++) {
        if (row->end_utc[index] > largest) largest = row->end_utc[index];
    }
    return largest;
}

static void post_names_row_event_end(post_names_row *row, const uint8_t *event_id, int64_t end_utc) {
    uint32_t count = row->count;
    if (count > POST_NAMES_MOST) return;
    for (uint32_t index = 0; index < count; index++) {
        if (post_names_id_equals(row->event_ids[index], event_id)) row->end_utc[index] = end_utc;
    }
}

void post_names_event_end(post_names_book *book, const uint8_t event_id[POST_NAMES_ID_BYTES], int64_t end_utc) {
    if (book == NULL || event_id == NULL) return;
    for (uint32_t index = 0; index < POST_NAMES_ROWS; index++) {
        post_names_row_event_end(&book->rows[index], event_id, end_utc);
    }
}
