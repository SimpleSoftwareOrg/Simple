#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/posting_route/posting_route.h"

enum {
    ROUTE_PLACE_KIND_AT = 0,
    ROUTE_PLACE_LEN_AT,
    ROUTE_PLACE_VALUE_AT,
    ROUTE_PLACE_ROOM = POSTING_ROUTE_IDS * (ROUTE_PLACE_VALUE_AT + POSTING_ROUTE_ID_BYTES) + 1,
    ROUTE_PLACE_TEST = 255
};

bool posting_route_names_place(const posting_route_ids *ids) {
    if (ids == NULL || ids->present == 0) return false;
    for (uint8_t kind = 1; kind <= POSTING_ROUTE_PLACE_KINDS; kind++) {
        if (posting_route_id_of(ids, kind).len > 0) return true;
    }
    return false;
}

bool posting_route_same_place(const posting_route_ids *left, const posting_route_ids *right) {
    if (left == NULL || right == NULL) return false;
    for (uint8_t kind = 1; kind <= POSTING_ROUTE_PLACE_KINDS; kind++) {
        if (!core_str_eq(posting_route_id_of(left, kind), posting_route_id_of(right, kind))) return false;
    }
    return true;
}

bool posting_route_place_of(const posting_route_ids *ids, uint8_t account, uint8_t dest[POSTING_ROUTE_PLACE_BYTES]) {
    uint8_t joined[ROUTE_PLACE_ROOM] = {0};
    uint8_t digest[SHA256_BYTES];
    size_t used = 0;
    for (uint8_t kind = 1; kind <= POSTING_ROUTE_PLACE_KINDS; kind++) {
        core_str_t value = posting_route_id_of(ids, kind);
        if (value.len == 0 || value.len > POSTING_ROUTE_ID_BYTES || used + ROUTE_PLACE_VALUE_AT + value.len > sizeof joined) continue;
        joined[used + ROUTE_PLACE_KIND_AT] = kind;
        memcpy(joined + used + ROUTE_PLACE_LEN_AT, &value.len, 1);
        memcpy(joined + used + ROUTE_PLACE_VALUE_AT, value.ptr, value.len);
        used += ROUTE_PLACE_VALUE_AT + value.len;
    }
    if (account == POSTING_ROUTE_ACCOUNT_TEST) {
        joined[used] = ROUTE_PLACE_TEST;
        used += 1u;
    }
    if (!sha256_of(joined, used, digest)) return false;
    memcpy(dest, digest, POSTING_ROUTE_PLACE_BYTES);
    return true;
}

static uint8_t brand_bit(uint8_t brand) {
    static const uint8_t bits[POSTING_ROUTE_BRANDS + 1] = {0, 1, 2, 4, 8, 16, 32, 64, 128};
    return brand <= POSTING_ROUTE_BRANDS ? bits[brand] : 0u;
}

static void note_brands(const posting_route_table *table, const posting_route_subject *subject, posting_route_applied *dest) {
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        const posting_route_row *route = &table->routes[index];
        if (route->used == 0 || route->enabled == 0 || route->channel != subject->channel) continue;
        if (!posting_route_names_place(&table->route_slot_ids[index])) continue;
        if (posting_route_has_brand(route, subject)) {
            dest->brand_has_place = 1;
            if (memcmp(route->lang, subject->lang, sizeof route->lang) == 0) dest->lang_has_place = 1;
        }
        dest->other_brands |= brand_bit(route->brand);
    }
    if (dest->brand_has_place != 0) dest->other_brands = 0;
}

static bool any_route_matches(const posting_route_table *table, const posting_route_subject *subject) {
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        if (posting_route_matches(&table->routes[index], subject)) return true;
    }
    return false;
}

bool posting_route_apply(const posting_route_table *table, const posting_route_subject *subject, posting_route_applied *dest) {
    const posting_route_ids *ids = posting_route_ids_for(table, subject);
    memset(dest, 0, sizeof *dest);
    note_brands(table, subject, dest);
    if (posting_route_account_of(table, subject->channel) == POSTING_ROUTE_ACCOUNT_TEST) dest->is_test = 1;
    if (any_route_matches(table, subject)) dest->has_route = 1;
    if (subject->needs_route != 0 && dest->has_route == 0) return true;
    dest->is_story = posting_route_story_for(table, subject);
    if (posting_route_names_place(ids)) dest->has_place = 1;
    if (ids != posting_route_channel_ids(table, subject->channel)) dest->has_own = 1;
    return posting_route_place_of(ids, posting_route_account_of(table, subject->channel), dest->place);
}

static bool is_first_place(const posting_route_setup *setup, const posting_route_applied *now) {
    if (setup->route.has_place != 0 || (setup->marks & POSTING_ROUTE_PLACE_CHANGED) != 0) return false;
    return now->has_place != 0 && setup->route.is_test == now->is_test;
}

static void take_first_place(posting_route_setup *setup, const posting_route_applied *now) {
    const uint8_t is_story = setup->route.is_story;
    setup->route = *now;
    setup->route.is_story = is_story;
}

void posting_route_note(posting_route_setup *setup, const posting_route_applied *now, int64_t time_us) {
    if (is_first_place(setup, now)) take_first_place(setup, now);
    if (memcmp(setup->route.place, now->place, sizeof now->place) != 0) {
        if ((setup->marks & POSTING_ROUTE_PLACE_CHANGED) == 0) setup->place_changed_us = time_us;
        setup->marks |= POSTING_ROUTE_PLACE_CHANGED;
    }
    if (setup->route.is_story != now->is_story) setup->marks |= POSTING_ROUTE_FORM_CHANGED;
}

uint8_t posting_route_marks(const posting_route_setup *setup, const posting_route_counts *now, posting_route_pictures pictures) {
    uint8_t marks = setup->marks;
    if (pictures != POSTING_ROUTE_PICTURES_NONE && setup->counts.base != now->base) marks |= POSTING_ROUTE_BASE_CHANGED;
    if (pictures == POSTING_ROUTE_PICTURES_CALENDAR && setup->counts.prefix != now->prefix) marks |= POSTING_ROUTE_PREFIX_CHANGED;
    if (setup->counts.zone != now->zone) marks |= POSTING_ROUTE_ZONE_CHANGED;
    return marks;
}
