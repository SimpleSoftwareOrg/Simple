#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/src/itemup_internal.h"

static bool same_key(const itembook_key *left, const itembook_key *right) {
    return left->seq == right->seq && left->cluster == right->cluster && left->epoch == right->epoch;
}

static const itemup_place *place_of(const itemup_redesign *redesign, const itembook_row *row) {
    for (uint32_t index = 0; index < redesign->place_count; index++) {
        if (same_key(&redesign->places[index].item, &row->item.key)) return &redesign->places[index];
    }
    return NULL;
}

static bool has_part(const designfit_tree *tree, uint32_t name) {
    for (uint32_t index = 0; index < tree->part_count; index++) {
        if (tree->parts[index].name == name) return true;
    }
    return false;
}

bool itemup_is_changed(const itemup_agreed *agreed) {
    return memcmp(agreed->before, agreed->after, sizeof agreed->before) != 0;
}

static bool counts_are_right(const itemup_redesign *redesign) {
    if (redesign->place_count > ITEMUP_ITEMS_MOST || redesign->agreed_count > ITEMUP_AGREED_MOST) return false;
    if (redesign->rest_count > ITEMUP_RESTS_MOST) return false;
    if (redesign->places == NULL && redesign->place_count != 0) return false;
    if (redesign->agreed == NULL && redesign->agreed_count != 0) return false;
    return redesign->rests != NULL || redesign->rest_count == 0;
}

static bool places_are_right(const itemup_redesign *redesign) {
    for (uint32_t index = 1; index < redesign->place_count; index++) {
        for (uint32_t before = 0; before < index; before++) {
            if (same_key(&redesign->places[index].item, &redesign->places[before].item)) return false;
        }
    }
    return true;
}

bool itemup_is_sound(const itemup_redesign *redesign) {
    if (!counts_are_right(redesign) || !places_are_right(redesign)) return false;
    for (uint32_t index = 0; index < redesign->agreed_count; index++) {
        itemup_agreed_kind kind = redesign->agreed[index].kind;
        if (kind < ITEMUP_EXAMPLE || kind > ITEMUP_MOCKUP) return false;
    }
    for (uint32_t index = 0; index < redesign->rest_count; index++) {
        if (redesign->rests[index].agreed >= redesign->agreed_count) return false;
    }
    return true;
}

bool itemup_is_gone(const itemup_view *view, const itembook_row *row) {
    for (; row != NULL; row = itemup_above(view->book, row)) {
        const itemup_place *place = place_of(view->redesign, row);
        if (place == NULL || !has_part(view->redesign->before, place->name)) continue;
        if (!has_part(view->redesign->after, place->name)) return true;
    }
    return false;
}

static bool rests(const itemup_view *view, const itembook_row *row, bool person_only) {
    const itemup_place *place = place_of(view->redesign, row);
    for (uint32_t index = 0; place != NULL && index < view->redesign->rest_count; index++) {
        const itemup_rest *rest = &view->redesign->rests[index];
        const itemup_agreed *agreed = &view->redesign->agreed[rest->agreed];
        if (rest->name != place->name || !itemup_is_changed(agreed)) continue;
        if (agreed->person != 0 || !person_only) return true;
    }
    return false;
}

bool itemup_waits(const itemup_view *view, const itembook_row *row) {
    return rests(view, row, true);
}

static bool has_other_events(const itemup_view *view, const itembook_row *row) {
    const itemup_place *place = place_of(view->redesign, row);
    const designfit_changes *parts = &view->answer->parts;
    for (uint32_t index = 0; place != NULL && index < parts->count; index++) {
        if (parts->names[index] == place->name) return true;
    }
    return false;
}

bool itemup_touched(const itemup_view *view, const itembook_row *row) {
    return has_other_events(view, row) || rests(view, row, false) || itemup_is_gone(view, row);
}

bool itemup_same_part(const itemup_view *view, const itembook_row *left, const itembook_row *right) {
    const itemup_place *one = place_of(view->redesign, left);
    const itemup_place *two = place_of(view->redesign, right);
    return one != NULL && two != NULL && one->name == two->name;
}
