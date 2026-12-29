#include "lib/view/pagediff/src/pagediff_internal.h"

static bool data_is_container(const pagediff_side *side, uint32_t node) {
    return node != 0 && (side->values[node].kind == JP_BEGIN_OBJ || side->values[node].kind == JP_BEGIN_ARR);
}

uint32_t pagediff_find(pagediff_side *side, uint32_t base, core_str_t path) {
    core_str_t rest = path;
    core_str_t slash = pagediff_text_of("/");
    uint32_t place = base;
    if (core_str_find(path, pagediff_text_of("~")) != CORE_NPOS || pagediff_is(path, ".")) {
        pagediff_mark(side, PAGEDIFF_NOT_A_PAGE);
        return 0;
    }
    side->work += path.len;
    if (path.len > 0 && path.ptr[0] == '/') {
        place = side->data;
        rest = (core_str_t){path.ptr + 1, path.len - 1};
    }
    while (rest.len > 0 && place != 0) {
        const core_str_halves_t halves = core_str_halve(rest, slash);
        place = pagediff_child(side, place, halves.head);
        rest = halves.tail;
    }
    return place;
}

static uint32_t *data_array_link(pagediff_side *side, uint32_t list, core_str_t segment, bool *appends) {
    uint32_t target = 0;
    uint32_t *link = &side->values[list].first;
    if (!pagediff_index_of(segment, &target) || target > side->values[list].count) {
        pagediff_mark(side, PAGEDIFF_NOT_A_PAGE);
        return NULL;
    }
    for (uint32_t step = 0; step < target && *link != 0; step++) link = &side->values[*link].next;
    *appends = target == side->values[list].count;
    return link;
}

static uint32_t data_container_for(pagediff_side *side, core_str_t segment) {
    uint32_t target = 0;
    jpull_kind_t kind = pagediff_index_of(segment, &target) ? JP_BEGIN_ARR : JP_BEGIN_OBJ;
    return pagediff_add(side, kind, (core_str_t){NULL, 0});
}

static uint32_t data_step_array(pagediff_side *side, uint32_t list, const core_str_t *segments) {
    bool appends = false;
    uint32_t *link = data_array_link(side, list, segments[0], &appends);
    uint32_t next;
    uint32_t created;
    if (link == NULL) return 0;
    if (!appends && data_is_container(side, *link)) return *link;
    created = data_container_for(side, segments[1]);
    if (created == 0) return 0;
    next = appends ? 0 : side->values[*link].next;
    side->values[created].next = next;
    *link = created;
    if (appends) side->values[list].count++;
    return created;
}

static uint32_t data_step_object(pagediff_side *side, uint32_t object, const core_str_t *segments) {
    uint32_t child = pagediff_child(side, object, segments[0]);
    uint32_t created;
    if (data_is_container(side, child)) return child;
    created = data_container_for(side, segments[1]);
    if (created == 0) return 0;
    side->values[created].key = segments[0];
    pagediff_put(side, object, created);
    return created;
}

static uint32_t data_step(pagediff_side *side, uint32_t place, const core_str_t *segments) {
    if (side->values[place].kind == JP_BEGIN_ARR) return data_step_array(side, place, segments);
    return data_step_object(side, place, segments);
}

static bool data_place(pagediff_side *side, uint32_t place, core_str_t segment, uint32_t value) {
    if (side->values[place].kind == JP_BEGIN_ARR) {
        bool appends = false;
        uint32_t *link = data_array_link(side, place, segment, &appends);
        if (link == NULL) return false;
        side->values[value].next = appends ? 0 : side->values[*link].next;
        *link = value;
        if (appends) side->values[place].count++;
        return true;
    }
    side->values[value].key = segment;
    pagediff_put(side, place, value);
    return true;
}

static uint32_t data_split(pagediff_side *side, core_str_t path, core_str_t *segments) {
    core_str_t rest = {path.ptr + 1, path.len - 1};
    core_str_t slash = pagediff_text_of("/");
    uint32_t count = 0;
    bool more = true;
    while (more) {
        if (count >= PAGEDIFF_STEPS_MOST) {
            pagediff_mark(side, PAGEDIFF_NOT_A_PAGE);
            return 0;
        }
        more = core_str_split_once(rest, slash, &segments[count], &rest);
        if (segments[count].len == 0) {
            pagediff_mark(side, PAGEDIFF_NOT_A_PAGE);
            return 0;
        }
        count++;
    }
    return count;
}

static bool data_walk_set(pagediff_side *side, const core_str_t *segments, uint32_t count, uint32_t stored) {
    uint32_t place;
    if (!data_is_container(side, side->data)) side->data = pagediff_add(side, JP_BEGIN_OBJ, (core_str_t){NULL, 0});
    place = side->data;
    for (uint32_t step = 0; step + 1 < count && place != 0; step++) place = data_step(side, place, &segments[step]);
    if (place == 0 || side->state != PAGEDIFF_READ) return false;
    return data_place(side, place, segments[count - 1], stored);
}

static void data_clear(pagediff_side *side, const core_str_t *segments, uint32_t count) {
    uint32_t place = side->data;
    uint32_t found;
    for (uint32_t step = 0; step + 1 < count; step++) place = pagediff_child(side, place, segments[step]);
    found = pagediff_child(side, place, segments[count - 1]);
    if (found == 0) return;
    if (side->values[place].kind == JP_BEGIN_ARR) {
        side->values[found] = (pagediff_value){.kind = JP_NULL, .next = side->values[found].next};
    } else {
        pagediff_drop(side, place, found);
    }
}

bool pagediff_set(pagediff_side *side, core_str_t path, uint32_t value) {
    core_str_t segments[PAGEDIFF_STEPS_MOST];
    uint32_t count;
    if (path.len == 0 || pagediff_is(path, "/")) {
        side->data = value;
        return true;
    }
    if (path.ptr[0] != '/' || core_str_find(path, pagediff_text_of("~")) != CORE_NPOS) {
        return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    }
    count = data_split(side, path, segments);
    if (count == 0) return false;
    if (side->values[value].kind != JP_NULL) return data_walk_set(side, segments, count, value);
    data_clear(side, segments, count);
    return true;
}
