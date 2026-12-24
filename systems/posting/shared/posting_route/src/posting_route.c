#include "systems/posting/shared/posting_route/posting_route.h"

#include <string.h>

enum { ROUTE_SAYS_POST = 1, ROUTE_SAYS_STORY = 2 };

bool posting_route_has_brand(const posting_route_row *route, const posting_route_subject *subject) {
    if (route->brand == 0 || route->brand == subject->brand) return true;
    if ((route->flags & POSTING_ROUTE_EXTRA_BRANDS) == 0 || route->brand > POSTING_ROUTE_BRANDS) return false;
    return ((subject->extra_brands >> (route->brand - 1u)) & 1u) != 0;
}

bool posting_route_matches(const posting_route_row *route, const posting_route_subject *subject) {
    if (route->used == 0 || route->enabled == 0 || route->channel != subject->channel) return false;
    if (memcmp(route->lang, subject->lang, POSTING_ROUTE_LANG_BYTES) != 0) return false;
    if (subject->kind >= POSTING_ROUTE_KINDS || ((route->kind_mask >> subject->kind) & 1u) == 0) return false;
    if ((route->flags & POSTING_ROUTE_NEEDS_NAME) != 0 && subject->is_named == 0) return false;
    return posting_route_has_brand(route, subject);
}

static uint8_t channel_story_of(const posting_route_table *table, uint8_t channel) {
    if (channel < 1 || channel > POSTING_ROUTE_CHANNELS) return 0;
    return table->channel_story[channel - 1u] == ROUTE_SAYS_STORY ? 1u : 0u;
}

uint8_t posting_route_story_for(const posting_route_table *table, const posting_route_subject *subject) {
    bool says_post = false;
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        if (!posting_route_matches(&table->routes[index], subject)) continue;
        if (table->route_story[index] == ROUTE_SAYS_STORY) return 1u;
        if (table->route_story[index] == ROUTE_SAYS_POST) says_post = true;
    }
    return says_post ? 0u : channel_story_of(table, subject->channel);
}

uint8_t posting_route_story_of(const posting_route_table *table, uint16_t route_id, uint8_t channel) {
    if (channel < 1 || channel > POSTING_ROUTE_CHANNELS) return 0;
    if (route_id >= 1 && route_id <= POSTING_ROUTE_ROUTES) {
        if (table->route_story[route_id - 1u] == ROUTE_SAYS_STORY) return 1u;
        if (table->route_story[route_id - 1u] == ROUTE_SAYS_POST) return 0u;
    }
    return channel_story_of(table, channel);
}

const posting_route_ids *posting_route_channel_ids(const posting_route_table *table, uint8_t channel) {
    if (channel < 1 || channel > POSTING_ROUTE_CHANNELS) return NULL;
    return &table->channel_route_ids[channel - 1u];
}

const posting_route_ids *posting_route_ids_for(const posting_route_table *table, const posting_route_subject *subject) {
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        if (table->route_slot_ids[index].present == 0 || table->route_slot_ids[index].count == 0) continue;
        if (posting_route_matches(&table->routes[index], subject)) return &table->route_slot_ids[index];
    }
    return posting_route_channel_ids(table, subject->channel);
}

const posting_route_ids *posting_route_ids_before(const posting_route_table *table, const posting_route_subject *subject) {
    const posting_route_ids *now = posting_route_ids_for(table, subject);
    if (now == NULL) return NULL;
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        if (now == &table->route_slot_ids[index]) return &table->route_ids_before[index];
    }
    return &table->channel_ids_before[subject->channel - 1u];
}
