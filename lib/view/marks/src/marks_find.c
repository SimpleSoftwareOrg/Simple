#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/marks/marks.h"

typedef struct find_point {
    int64_t across;
    int64_t down;
} find_point;

static int64_t find_pixel(uint32_t thousandths, uint32_t size) {
    int64_t pixel = (int64_t)thousandths * size / MARKS_WHOLE;
    return pixel < size ? pixel : (int64_t)size - 1;
}

static uint64_t find_gap(int64_t pixel, int64_t start, uint32_t size) {
    int64_t last = start + size - 1;
    if (pixel < start) return (uint64_t)(start - pixel);
    return pixel > last ? (uint64_t)(pixel - last) : 0;
}

static uint64_t find_far(const marks_box *box, const find_point *point) {
    uint64_t across = find_gap(point->across, box->left, box->width);
    uint64_t down = find_gap(point->down, box->top, box->height);
    return across * across + down * down;
}

static uint64_t find_area(const marks_box *box) { return (uint64_t)box->width * box->height; }

static bool find_is_farther(const marks_box *box, const marks_box *best, const find_point *point) {
    uint64_t far = find_far(box, point);
    uint64_t least = find_far(best, point);
    return far != least ? far > least : find_area(box) > find_area(best);
}

static uint32_t find_nearest(const marks_picture *picture, const find_point *point) {
    uint32_t best = picture->count;
    for (uint32_t index = 0; index < picture->count; index++) {
        const marks_box *box = &picture->boxes[index];
        if (find_area(box) == 0) continue;
        if (best == picture->count || !find_is_farther(box, &picture->boxes[best], point)) best = index;
    }
    return best;
}

static bool find_holds(const marks_box *outer, const marks_box *inner) {
    if (outer->left > inner->left || outer->top > inner->top) return false;
    if ((int64_t)outer->left + outer->width < (int64_t)inner->left + inner->width) return false;
    return (int64_t)outer->top + outer->height >= (int64_t)inner->top + inner->height;
}

static uint32_t find_around(const marks_picture *picture, uint32_t inner) {
    const marks_box *held = &picture->boxes[inner];
    uint32_t best = picture->count;
    for (uint32_t index = 0; index < picture->count; index++) {
        const marks_box *box = &picture->boxes[index];
        if (index == inner || !find_holds(box, held)) continue;
        if (find_area(box) == find_area(held) && index > inner) continue;
        if (best == picture->count || find_area(box) <= find_area(&picture->boxes[best])) best = index;
    }
    return best;
}

static bool find_start_is_sound(int32_t start) { return start >= -MARKS_PIXELS_MAX && start <= MARKS_PIXELS_MAX; }

static bool find_box_is_sound(const marks_box *box) {
    if (!find_start_is_sound(box->left) || !find_start_is_sound(box->top)) return false;
    return box->width <= MARKS_PIXELS_MAX && box->height <= MARKS_PIXELS_MAX;
}

static bool find_is_sound(const marks_picture *picture, const marks_place *place) {
    if (picture->count > MARKS_BOXES_MAX) return false;
    if (picture->width == 0 || picture->width > MARKS_PIXELS_MAX) return false;
    if (picture->height == 0 || picture->height > MARKS_PIXELS_MAX) return false;
    if (place->across > MARKS_WHOLE || place->down > MARKS_WHOLE) return false;
    for (uint32_t index = 0; index < picture->count; index++) {
        if (!find_box_is_sound(&picture->boxes[index])) return false;
    }
    return true;
}

bool marks_find(const marks_picture *picture, const marks_place *place, marks_parts *parts) {
    memset(parts, 0, sizeof *parts);
    if (!find_is_sound(picture, place)) return false;
    const find_point point = {.across = find_pixel(place->across, picture->width), .down = find_pixel(place->down, picture->height)};
    uint32_t box = find_nearest(picture, &point);
    if (box == picture->count) return false;
    parts->beside = find_far(&picture->boxes[box], &point) != 0;
    while (box < picture->count && parts->count < MARKS_PARTS_MAX) {
        parts->rows[parts->count] = picture->boxes[box].part;
        parts->count++;
        box = find_around(picture, box);
    }
    return true;
}
