#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/shared/post_nights/post_nights.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    POST_NIGHTS_FUZZ_STEP_BYTES = 21,
    POST_NIGHTS_FUZZ_IDS = 6,
    POST_NIGHTS_FUZZ_TIMES = 6,
    POST_NIGHTS_FUZZ_CALL_SET = 0,
    POST_NIGHTS_FUZZ_CALL_END = 1,
    POST_NIGHTS_FUZZ_CALL_FIND = 2,
    POST_NIGHTS_FUZZ_CALL_USE = 3,
    POST_NIGHTS_FUZZ_CALLS = 4,
    POST_NIGHTS_FUZZ_EARLIER = 30,
    POST_NIGHTS_FUZZ_EARLIER_FIRST = 100
};

static const uint8_t post_nights_fuzz_posts[POST_NIGHTS_FUZZ_IDS][POST_NIGHTS_ID_BYTES] = {
    {1}, {2}, {3}, {4}, {5}, {6}
};

static const uint8_t post_nights_fuzz_events[POST_NIGHTS_FUZZ_IDS][POST_NIGHTS_ID_BYTES] = {
    {11}, {12}, {13}, {14}, {15}, {16}
};

static const uint8_t post_nights_fuzz_counts[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};

static const int64_t post_nights_fuzz_times[POST_NIGHTS_FUZZ_TIMES] = {
    INT64_MIN, 0, 100, 200, 300, INT64_MAX
};

typedef struct post_nights_fuzz_row {
    int64_t end_utc[POST_NIGHTS_MOST];
    uint8_t event_ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES];
    uint8_t post_id[POST_NIGHTS_ID_BYTES];
    uint8_t count;
    uint8_t use;
    uint8_t reserved[6];
} post_nights_fuzz_row;

typedef struct post_nights_fuzz_book {
    post_nights_fuzz_row rows[POST_NIGHTS_ROWS];
} post_nights_fuzz_book;

_Static_assert(sizeof(post_nights_fuzz_row) == 216, "the model row has the same bytes as a post names row");

static void post_nights_fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool post_nights_fuzz_model_id_zero(const uint8_t *post_id) {
    for (uint32_t index = 0; index < POST_NIGHTS_ID_BYTES; index++) {
        if (post_id[index] != 0) return false;
    }
    return true;
}

static void post_nights_fuzz_model_row_clear(post_nights_fuzz_row *row) {
    memset(row, 0, sizeof *row);
}

static void post_nights_fuzz_model_row_store(post_nights_fuzz_row *row, const post_nights_list *list) {
    post_nights_fuzz_model_row_clear(row);
    memcpy(row->post_id, list->post_id, POST_NIGHTS_ID_BYTES);
    row->count = list->count;
    for (uint32_t index = 0; index < list->count; index++) {
        memcpy(row->event_ids[index], list->event_ids[index], POST_NIGHTS_ID_BYTES);
        row->end_utc[index] = list->end_utc[index];
    }
}

static bool post_nights_fuzz_model_events_valid(const post_nights_list *list) {
    for (uint32_t index = 0; index < list->count; index++) {
        if (post_nights_fuzz_model_id_zero(list->event_ids[index])) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (memcmp(list->event_ids[earlier], list->event_ids[index], POST_NIGHTS_ID_BYTES) == 0) return false;
        }
    }
    return true;
}

static bool post_nights_fuzz_model_list_valid(const post_nights_list *list) {
    if (list->post_id == NULL || post_nights_fuzz_model_id_zero(list->post_id)) return false;
    if (list->count > POST_NIGHTS_MOST) return false;
    if (list->count == 0) return true;
    if (list->event_ids == NULL || list->end_utc == NULL) return false;
    return post_nights_fuzz_model_events_valid(list);
}

static uint32_t post_nights_fuzz_model_row_place(const post_nights_fuzz_book *book, const uint8_t *post_id) {
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        const post_nights_fuzz_row *row = &book->rows[index];
        if (row->count == 0) continue;
        if (memcmp(row->post_id, post_id, POST_NIGHTS_ID_BYTES) == 0) return index;
    }
    return POST_NIGHTS_ROWS;
}

static const post_nights_fuzz_row *post_nights_fuzz_model_find(const post_nights_fuzz_book *book, const uint8_t *post_id) {
    uint32_t place;
    if (post_id == NULL || post_nights_fuzz_model_id_zero(post_id)) return NULL;
    place = post_nights_fuzz_model_row_place(book, post_id);
    if (place >= POST_NIGHTS_ROWS) return NULL;
    return &book->rows[place];
}

static bool post_nights_fuzz_model_is_over(const post_nights_fuzz_row *row, int64_t now_utc) {
    uint32_t count;
    if (row == NULL) return true;
    count = row->count;
    if (count > POST_NIGHTS_MOST) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (row->end_utc[index] >= now_utc) return false;
    }
    return true;
}

static uint32_t post_nights_fuzz_model_free_place(const post_nights_fuzz_book *book) {
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        if (book->rows[index].count == 0) return index;
    }
    return POST_NIGHTS_ROWS;
}

static uint32_t post_nights_fuzz_model_over_place(const post_nights_fuzz_book *book, int64_t now_utc) {
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        if (book->rows[index].use != POST_NIGHTS_WAITS && post_nights_fuzz_model_is_over(&book->rows[index], now_utc)) return index;
    }
    return POST_NIGHTS_ROWS;
}

static uint32_t post_nights_fuzz_model_place_used_as(const post_nights_fuzz_book *book, uint8_t use) {
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        if (book->rows[index].count != 0 && book->rows[index].use == use) return index;
    }
    return POST_NIGHTS_ROWS;
}

static uint32_t post_nights_fuzz_model_room_place(const post_nights_fuzz_book *book, int64_t now_utc) {
    uint32_t place = post_nights_fuzz_model_free_place(book);
    if (place < POST_NIGHTS_ROWS) return place;
    place = post_nights_fuzz_model_over_place(book, now_utc);
    if (place < POST_NIGHTS_ROWS) return place;
    place = post_nights_fuzz_model_place_used_as(book, POST_NIGHTS_STOPPED);
    if (place < POST_NIGHTS_ROWS) return place;
    return post_nights_fuzz_model_place_used_as(book, POST_NIGHTS_ONLINE);
}

static bool post_nights_fuzz_model_row_update(post_nights_fuzz_row *row, const post_nights_list *list) {
    const uint8_t use = row->use;
    if (list->count == 0) {
        post_nights_fuzz_model_row_clear(row);
        return true;
    }
    post_nights_fuzz_model_row_store(row, list);
    row->use = use;
    return true;
}

static bool post_nights_fuzz_model_set(post_nights_fuzz_book *book, const post_nights_list *list, int64_t now_utc) {
    uint32_t place;
    if (!post_nights_fuzz_model_list_valid(list)) return false;
    place = post_nights_fuzz_model_row_place(book, list->post_id);
    if (place < POST_NIGHTS_ROWS) return post_nights_fuzz_model_row_update(&book->rows[place], list);
    if (list->count == 0) return true;
    place = post_nights_fuzz_model_room_place(book, now_utc);
    if (place >= POST_NIGHTS_ROWS) return false;
    post_nights_fuzz_model_row_store(&book->rows[place], list);
    return true;
}

static bool post_nights_fuzz_model_same_ids(const post_nights_fuzz_row *row, const post_nights_list *list) {
    if (row->count != list->count) return false;
    for (uint32_t index = 0; index < list->count; index++) {
        if (memcmp(row->event_ids[index], list->event_ids[index], POST_NIGHTS_ID_BYTES) != 0) return false;
    }
    return true;
}

static bool post_nights_fuzz_model_same(const post_nights_fuzz_book *book, const post_nights_list *list) {
    const post_nights_fuzz_row *row;
    if (list->post_id == NULL || post_nights_fuzz_model_id_zero(list->post_id)) return false;
    if (list->count > POST_NIGHTS_MOST) return false;
    if (list->count > 0 && list->event_ids == NULL) return false;
    row = post_nights_fuzz_model_find(book, list->post_id);
    if (list->count == 0) return row == NULL;
    if (row == NULL) return false;
    return post_nights_fuzz_model_same_ids(row, list);
}

static bool post_nights_fuzz_model_has_room(const post_nights_fuzz_book *book, const uint8_t *post_id, int64_t now_utc) {
    if (post_id == NULL || post_nights_fuzz_model_id_zero(post_id)) return false;
    if (post_nights_fuzz_model_find(book, post_id) != NULL) return true;
    return post_nights_fuzz_model_room_place(book, now_utc) < POST_NIGHTS_ROWS;
}

static void post_nights_fuzz_model_row_event_end(post_nights_fuzz_row *row, const uint8_t *event_id, int64_t end_utc) {
    uint32_t count = row->count;
    if (count > POST_NIGHTS_MOST) return;
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(row->event_ids[index], event_id, POST_NIGHTS_ID_BYTES) == 0) row->end_utc[index] = end_utc;
    }
}

static void post_nights_fuzz_model_event_end(post_nights_fuzz_book *book, const uint8_t *event_id, int64_t end_utc) {
    if (event_id == NULL) return;
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        post_nights_fuzz_model_row_event_end(&book->rows[index], event_id, end_utc);
    }
}

static void post_nights_fuzz_model_note_use(post_nights_fuzz_book *book, const uint8_t *post_id, uint8_t use) {
    const uint32_t place = post_nights_fuzz_model_row_place(book, post_id);
    if (place < POST_NIGHTS_ROWS) book->rows[place].use = use;
}

static const uint8_t *post_nights_fuzz_model_gives_way(const post_nights_fuzz_book *book, const uint8_t *post_id, int64_t now_utc) {
    uint32_t place;
    if (post_nights_fuzz_model_find(book, post_id) != NULL) return NULL;
    place = post_nights_fuzz_model_room_place(book, now_utc);
    return place < POST_NIGHTS_ROWS && book->rows[place].count != 0 ? book->rows[place].post_id : NULL;
}

static void post_nights_fuzz_build_list(uint8_t list_event_ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES],
                                       int64_t list_ends[POST_NIGHTS_MOST], post_nights_list *list, const uint8_t *step) {
    memset(list, 0, sizeof *list);
    list->event_ids = list_event_ids;
    list->end_utc = list_ends;
    list->post_id = post_nights_fuzz_posts[step[1] % POST_NIGHTS_FUZZ_IDS];
    list->count = post_nights_fuzz_counts[step[3] % 10u];
    for (uint32_t index = 0; index < POST_NIGHTS_MOST; index++) {
        memcpy(list_event_ids[index], post_nights_fuzz_events[step[5u + index] % POST_NIGHTS_FUZZ_IDS], POST_NIGHTS_ID_BYTES);
        list_ends[index] = post_nights_fuzz_times[step[13u + index] % POST_NIGHTS_FUZZ_TIMES];
    }
}

static void post_nights_fuzz_check_find(const post_nights_book *book, const post_nights_fuzz_book *model, const uint8_t *post_id) {
    const post_nights_row *library_row = post_nights_find(book, post_id);
    const post_nights_fuzz_row *model_row = post_nights_fuzz_model_find(model, post_id);
    if (library_row == NULL || model_row == NULL) {
        post_nights_fuzz_require(library_row == NULL && model_row == NULL);
        return;
    }
    post_nights_fuzz_require(memcmp(library_row, model_row, sizeof *library_row) == 0);
}

static void post_nights_fuzz_check_way(const post_nights_book *book, const post_nights_fuzz_book *model, const uint8_t *post_id,
                                       int64_t now_utc) {
    const post_nights_row *library_row = post_nights_gives_way(book, post_id, now_utc);
    const uint8_t *model_id = post_nights_fuzz_model_gives_way(model, post_id, now_utc);
    post_nights_fuzz_require((library_row == NULL) == (model_id == NULL));
    if (library_row == NULL || model_id == NULL) return;
    post_nights_fuzz_require(memcmp(library_row->post_id, model_id, POST_NIGHTS_ID_BYTES) == 0);
}

static void post_nights_fuzz_check_post(const post_nights_book *book, const post_nights_fuzz_book *model,
                                       const uint8_t *post_id, int64_t now_utc) {
    const post_nights_row *library_row;
    const post_nights_fuzz_row *model_row;
    post_nights_fuzz_check_find(book, model, post_id);
    post_nights_fuzz_check_way(book, model, post_id, now_utc);
    post_nights_fuzz_require(post_nights_has_room(book, post_id, now_utc) ==
                            post_nights_fuzz_model_has_room(model, post_id, now_utc));
    library_row = post_nights_find(book, post_id);
    model_row = post_nights_fuzz_model_find(model, post_id);
    post_nights_fuzz_require(post_nights_is_over(library_row, now_utc) ==
                            post_nights_fuzz_model_is_over(model_row, now_utc));
}

static void post_nights_fuzz_check_rows(const post_nights_book *book, const post_nights_fuzz_book *model, int64_t now_utc) {
    for (uint32_t index = 0; index < POST_NIGHTS_ROWS; index++) {
        post_nights_fuzz_require(post_nights_is_over(&book->rows[index], now_utc) ==
                                post_nights_fuzz_model_is_over(&model->rows[index], now_utc));
        post_nights_fuzz_require(memcmp(&book->rows[index], &model->rows[index], sizeof book->rows[index]) == 0);
    }
}

static void post_nights_fuzz_check_posts(const post_nights_book *book, const post_nights_fuzz_book *model, int64_t now_utc) {
    post_nights_fuzz_check_rows(book, model, now_utc);
    for (uint32_t index = 0; index < POST_NIGHTS_FUZZ_IDS; index++) {
        post_nights_fuzz_check_post(book, model, post_nights_fuzz_posts[index], now_utc);
    }
}

static void post_nights_fuzz_check_same(const post_nights_book *book, const post_nights_fuzz_book *model, const post_nights_list *list) {
    post_nights_fuzz_require(post_nights_same(book, list) == post_nights_fuzz_model_same(model, list));
}

static void post_nights_fuzz_earlier_id(uint8_t post_id[POST_NIGHTS_ID_BYTES], uint32_t index) {
    const uint32_t number = POST_NIGHTS_FUZZ_EARLIER_FIRST + index % POST_NIGHTS_FUZZ_EARLIER;
    memset(post_id, 0, POST_NIGHTS_ID_BYTES);
    memcpy(post_id, &number, sizeof number);
}

static void post_nights_fuzz_fill(post_nights_book *book, post_nights_fuzz_book *model) {
    for (uint32_t index = 0; index < POST_NIGHTS_FUZZ_EARLIER; index++) {
        uint8_t post_id[POST_NIGHTS_ID_BYTES];
        const post_nights_list list = {.event_ids = &post_nights_fuzz_events[index % POST_NIGHTS_FUZZ_IDS],
                                       .end_utc = &post_nights_fuzz_times[2u + index % 3u], .post_id = post_id, .count = 1u};
        post_nights_fuzz_earlier_id(post_id, index);
        post_nights_fuzz_require(post_nights_set(book, &list, 0) && post_nights_fuzz_model_set(model, &list, 0));
    }
}

static void post_nights_fuzz_note_use(post_nights_book *book, post_nights_fuzz_book *model, const uint8_t *step) {
    static const uint8_t uses[] = {POST_NIGHTS_DRAFT, POST_NIGHTS_WAITS, POST_NIGHTS_ONLINE, POST_NIGHTS_STOPPED};
    const uint8_t use = uses[step[3] % 4u];
    uint8_t post_id[POST_NIGHTS_ID_BYTES];
    post_nights_fuzz_earlier_id(post_id, step[2]);
    if (step[1] % 2u == 0u) memcpy(post_id, post_nights_fuzz_posts[step[2] % POST_NIGHTS_FUZZ_IDS], sizeof post_id);
    post_nights_note_use(book, post_id, use);
    post_nights_fuzz_model_note_use(model, post_id, use);
}

static void post_nights_fuzz_step(post_nights_book *book, post_nights_fuzz_book *model, const uint8_t *step) {
    uint8_t list_event_ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES];
    int64_t list_ends[POST_NIGHTS_MOST];
    post_nights_list list;
    uint32_t action = step[0] % POST_NIGHTS_FUZZ_CALLS;
    uint32_t event_pick = step[2] % POST_NIGHTS_FUZZ_IDS;
    int64_t now_utc = post_nights_fuzz_times[step[4] % POST_NIGHTS_FUZZ_TIMES];
    post_nights_fuzz_build_list(list_event_ids, list_ends, &list, step);
    if (action == POST_NIGHTS_FUZZ_CALL_SET) {
        bool library_taken = post_nights_set(book, &list, now_utc);
        bool model_taken = post_nights_fuzz_model_set(model, &list, now_utc);
        post_nights_fuzz_require(library_taken == model_taken);
    } else if (action == POST_NIGHTS_FUZZ_CALL_END) {
        int64_t moved_end = post_nights_fuzz_times[step[3] % POST_NIGHTS_FUZZ_TIMES];
        post_nights_event_end(book, post_nights_fuzz_events[event_pick], moved_end);
        post_nights_fuzz_model_event_end(model, post_nights_fuzz_events[event_pick], moved_end);
    } else if (action == POST_NIGHTS_FUZZ_CALL_FIND) {
        post_nights_fuzz_check_find(book, model, post_nights_fuzz_posts[step[1] % POST_NIGHTS_FUZZ_IDS]);
    } else if (action == POST_NIGHTS_FUZZ_CALL_USE) {
        post_nights_fuzz_note_use(book, model, step);
    }
    post_nights_fuzz_check_posts(book, model, now_utc);
    post_nights_fuzz_check_same(book, model, &list);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static post_nights_book book;
    static post_nights_fuzz_book model;
    memset(&book, 0, sizeof book);
    memset(&model, 0, sizeof model);
    post_nights_fuzz_fill(&book, &model);
    for (size_t place = 0; place + POST_NIGHTS_FUZZ_STEP_BYTES <= size; place += POST_NIGHTS_FUZZ_STEP_BYTES) {
        post_nights_fuzz_step(&book, &model, data + place);
    }
    return 0;
}
