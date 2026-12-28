#include <stddef.h>
#include <string.h>

#include "systems/posting/shared/switch_list/src/switch_list_internal.h"

bool switch_list_read_place(const switch_list_ask *ask, uint32_t place, switch_list_item *out) {
    if (ask == NULL || out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (ask->read == NULL) return false;
    return ask->read(ask->facts, place, out);
}

static uint32_t switch_list_rank(const switch_list_item *item) {
    if (item->kind == SWITCH_LIST_DELETION) return 3u;
    if (item->week == SWITCH_LIST_WEEK_CHANGED) return 0u;
    if (item->week == SWITCH_LIST_WEEK_UNWATCHED) return 1u;
    return 2u;
}

static int32_t switch_list_compare_u32(uint32_t left, uint32_t right) {
    if (left < right) return -1;
    if (left > right) return 1;
    return 0;
}

static int32_t switch_list_compare_i64(int64_t left, int64_t right) {
    if (left < right) return -1;
    if (left > right) return 1;
    return 0;
}

static int32_t switch_list_compare_bytes(const uint8_t *left, const uint8_t *right, size_t count) {
    int32_t order = memcmp(left, right, count);
    if (order < 0) return -1;
    if (order > 0) return 1;
    return 0;
}

static int32_t switch_list_compare(const switch_list_item *left, const switch_list_item *right) {
    int32_t order = switch_list_compare_u32(switch_list_rank(left), switch_list_rank(right));
    if (order != 0) return order;
    order = switch_list_compare_i64(left->due_utc, right->due_utc);
    if (order != 0) return order;
    order = switch_list_compare_u32(left->kind, right->kind);
    if (order != 0) return order;
    order = switch_list_compare_bytes(left->post_id, right->post_id, SWITCH_LIST_ID_BYTES);
    if (order != 0) return order;
    order = switch_list_compare_u32(left->revision, right->revision);
    if (order != 0) return order;
    return switch_list_compare_bytes(left->pub_id, right->pub_id, SWITCH_LIST_ID_BYTES);
}

static bool switch_list_follows(const switch_list_item *item, const switch_list_item *cursor, uint32_t cursor_place) {
    if (cursor_place == UINT32_MAX) return true;
    return switch_list_compare(item, cursor) > 0;
}

static bool switch_list_page_has_room(const switch_list_ask *ask, const switch_list_item *item,
                                      const switch_list_page_view *view) {
    switch_list_item last;
    if (view->count < SWITCH_LIST_PAGE) return true;
    if (!switch_list_read_place(ask, view->places[view->count - 1u], &last)) return false;
    return switch_list_compare(item, &last) < 0;
}

static bool switch_list_find_spot(const switch_list_ask *ask, const switch_list_item *candidate,
                                  const switch_list_page_view *view, uint32_t *spot) {
    uint32_t low = 0;
    uint32_t high = view->count;
    if (high == SWITCH_LIST_PAGE) high = SWITCH_LIST_PAGE - 1u;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        switch_list_item other;
        if (!switch_list_read_place(ask, view->places[middle], &other)) return false;
        if (switch_list_compare(candidate, &other) < 0) {
            high = middle;
        } else {
            low = middle + 1u;
        }
    }
    *spot = low;
    return true;
}

static bool switch_list_insert_place(const switch_list_ask *ask, const switch_list_item *candidate,
                                     switch_list_page_view *view, uint32_t place) {
    uint32_t spot = 0;
    uint32_t top;
    if (!switch_list_find_spot(ask, candidate, view, &spot)) return false;
    top = view->count < SWITCH_LIST_PAGE ? view->count : SWITCH_LIST_PAGE - 1u;
    for (uint32_t index = top; index > spot; index--) view->places[index] = view->places[index - 1u];
    view->places[spot] = place;
    if (view->count < SWITCH_LIST_PAGE) view->count++;
    return true;
}

static bool switch_list_pass(const switch_list_ask *ask, uint32_t cursor_place, switch_list_page_view *view) {
    switch_list_item cursor = {0};
    view->count = 0;
    if (cursor_place != UINT32_MAX) {
        if (!switch_list_read_place(ask, cursor_place, &cursor)) return false;
    }
    for (uint32_t place = 0; place < ask->places; place++) {
        switch_list_item item = {0};
        if (!switch_list_read_place(ask, place, &item)) continue;
        if (!switch_list_follows(&item, &cursor, cursor_place)) continue;
        if (!switch_list_page_has_room(ask, &item, view)) continue;
        if (!switch_list_insert_place(ask, &item, view, place)) return false;
    }
    return true;
}

bool switch_list_page_select(const switch_list_ask *ask, const switch_list_sum *sum, switch_list_page_view *out) {
    uint32_t wanted = 0;
    uint32_t cursor = UINT32_MAX;
    if (ask == NULL || sum == NULL || out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (sum->count == 0) return true;
    uint32_t last_page = (sum->count - 1u) / SWITCH_LIST_PAGE;
    if (ask->from > 1u) wanted = (ask->from - 1u) / SWITCH_LIST_PAGE;
    if (wanted > last_page) wanted = last_page;
    out->start = wanted * SWITCH_LIST_PAGE;
    for (uint32_t number = 0; number <= wanted; number++) {
        if (!switch_list_pass(ask, cursor, out)) return false;
        if (out->count == 0) break;
        cursor = out->places[out->count - 1u];
    }
    return true;
}
