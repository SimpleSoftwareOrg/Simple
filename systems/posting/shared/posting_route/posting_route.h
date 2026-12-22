#ifndef SYSTEMS_POSTING_SHARED_POSTING_ROUTE_POSTING_ROUTE_H
#define SYSTEMS_POSTING_SHARED_POSTING_ROUTE_POSTING_ROUTE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    POSTING_ROUTE_ROUTES = 64,
    POSTING_ROUTE_CHANNELS = 16,
    POSTING_ROUTE_NEEDS_NAME = 1,
    POSTING_ROUTE_EXTRA_BRANDS = 2,
    POSTING_ROUTE_BRANDS = 8,
    POSTING_ROUTE_KINDS = 4,
    POSTING_ROUTE_LANG_BYTES = 2,
    POSTING_ROUTE_IDS = 4,
    POSTING_ROUTE_ID_BYTES = 64,
    POSTING_ROUTE_ID_KINDS = 8
};

typedef struct posting_route_id {
    uint8_t kind;
    uint8_t len;
    uint8_t reserved[6];
    char value[POSTING_ROUTE_ID_BYTES];
} posting_route_id;

typedef struct posting_route_ids {
    uint8_t present;
    uint8_t count;
    uint8_t channel;
    uint8_t reserved;
    uint16_t route_id;
    uint8_t pad[2];
    posting_route_id items[POSTING_ROUTE_IDS];
} posting_route_ids;

typedef struct posting_route_ids_input {
    const unsigned char *bytes;
    uint32_t len;
    uint8_t kinds[POSTING_ROUTE_IDS];
    uint8_t lens[POSTING_ROUTE_IDS];
    uint8_t count;
    uint8_t reserved[3];
} posting_route_ids_input;

typedef struct posting_route_row {
    uint32_t lead_s;
    uint16_t route_id;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind_mask;
    uint8_t enabled;
    char lang[POSTING_ROUTE_LANG_BYTES];
    uint8_t flags;
    uint8_t used;
    uint8_t reserved[2];
} posting_route_row;

typedef struct posting_route_table {
    posting_route_row routes[POSTING_ROUTE_ROUTES];
    posting_route_ids channel_route_ids[POSTING_ROUTE_CHANNELS];
    posting_route_ids route_slot_ids[POSTING_ROUTE_ROUTES];
    uint8_t route_story[POSTING_ROUTE_ROUTES];
    uint8_t channel_story[POSTING_ROUTE_CHANNELS];
} posting_route_table;

typedef struct posting_route_subject {
    uint8_t channel;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t kind;
    uint8_t is_named;
    char lang[POSTING_ROUTE_LANG_BYTES];
    uint8_t reserved;
} posting_route_subject;

bool posting_route_has_brand(const posting_route_row *route, const posting_route_subject *subject);
bool posting_route_matches(const posting_route_row *route, const posting_route_subject *subject);
uint8_t posting_route_story_for(const posting_route_table *table, const posting_route_subject *subject);
uint8_t posting_route_story_of(const posting_route_table *table, uint16_t route_id, uint8_t channel);
const posting_route_ids *posting_route_ids_for(const posting_route_table *table, const posting_route_subject *subject);
const posting_route_ids *posting_route_channel_ids(const posting_route_table *table, uint8_t channel);
core_str_t posting_route_id_of(const posting_route_ids *ids, uint8_t kind);
bool posting_route_read_ids(const posting_route_ids_input *input, posting_route_ids *dest);

#endif
