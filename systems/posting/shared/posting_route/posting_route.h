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
    POSTING_ROUTE_ID_KINDS = 8,
    POSTING_ROUTE_VARIANTS_BYTES = 128,
    POSTING_ROUTE_FORM_BYTES = 140,
    POSTING_ROUTE_PREFIX_BYTES = 160,
    POSTING_ROUTE_ADDRESS_BYTES = 256,
    POSTING_ROUTE_PLACE_KINDS = 7,
    POSTING_ROUTE_PLACE_BYTES = 16,
    POSTING_ROUTE_ACCOUNT_TEST = 1,
    POSTING_ROUTE_ACCOUNT_LIVE = 2,
    POSTING_ROUTE_SAYS_POST = 1,
    POSTING_ROUTE_SAYS_STORY = 2,
    POSTING_ROUTE_PLACE_CHANGED = 1,
    POSTING_ROUTE_FORM_CHANGED = 2,
    POSTING_ROUTE_BASE_CHANGED = 4,
    POSTING_ROUTE_ZONE_CHANGED = 8,
    POSTING_ROUTE_PREFIX_CHANGED = 16,
    POSTING_ROUTE_WEEK_CHANGED = 32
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
    uint8_t is_test;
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

typedef struct posting_route_form {
    uint16_t route_id;
    uint8_t channel;
    uint8_t parts;
    uint8_t date_style;
    uint8_t image_max;
    uint8_t variant_count;
    uint8_t enabled;
    char lang_two[POSTING_ROUTE_LANG_BYTES];
    uint16_t text_max_chars;
    char variants[POSTING_ROUTE_VARIANTS_BYTES];
} posting_route_form;

typedef struct posting_route_prefix {
    uint32_t changes;
    uint16_t len;
    uint8_t reserved[2];
    char text[POSTING_ROUTE_PREFIX_BYTES];
} posting_route_prefix;

typedef struct posting_route_table {
    posting_route_row routes[POSTING_ROUTE_ROUTES];
    posting_route_ids channel_route_ids[POSTING_ROUTE_CHANNELS];
    posting_route_ids route_slot_ids[POSTING_ROUTE_ROUTES];
    posting_route_ids channel_ids_before[POSTING_ROUTE_CHANNELS];
    posting_route_ids route_ids_before[POSTING_ROUTE_ROUTES];
    uint8_t route_story[POSTING_ROUTE_ROUTES];
    uint8_t channel_story[POSTING_ROUTE_CHANNELS];
    uint8_t channel_account[POSTING_ROUTE_CHANNELS];
    posting_route_form forms[POSTING_ROUTE_ROUTES];
    posting_route_prefix prefixes[POSTING_ROUTE_CHANNELS];
} posting_route_table;

typedef struct posting_route_subject {
    uint8_t channel;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t kind;
    uint8_t is_named;
    char lang[POSTING_ROUTE_LANG_BYTES];
    uint8_t needs_route;
} posting_route_subject;

typedef struct posting_route_change {
    const posting_route_row *route;
    const posting_route_form *form;
} posting_route_change;

typedef struct posting_route_picture {
    core_str_t base;
    core_str_t stored;
} posting_route_picture;

typedef struct posting_route_address {
    uint16_t len;
    char text[POSTING_ROUTE_ADDRESS_BYTES];
} posting_route_address;

typedef struct posting_route_applied {
    uint8_t place[POSTING_ROUTE_PLACE_BYTES];
    uint8_t has_route;
    uint8_t has_own;
    uint8_t has_place;
    uint8_t is_story;
    uint8_t brand_has_place;
    uint8_t other_brands;
    uint8_t lang_has_place;
    uint8_t is_test;
} posting_route_applied;

typedef enum posting_route_pictures {
    POSTING_ROUTE_PICTURES_NONE = 0,
    POSTING_ROUTE_PICTURES_OWN,
    POSTING_ROUTE_PICTURES_CALENDAR
} posting_route_pictures;

typedef struct posting_route_counts {
    uint32_t base;
    uint32_t zone;
    uint32_t prefix;
    uint32_t reserved;
} posting_route_counts;

typedef struct posting_route_setup {
    posting_route_applied route;
    posting_route_counts counts;
    int64_t place_changed_us;
    uint8_t marks;
    uint8_t reserved[7];
} posting_route_setup;

_Static_assert(sizeof(posting_route_form) == POSTING_ROUTE_FORM_BYTES, "posting_route_form is 140 bytes");

__attribute__((warn_unused_result)) bool posting_route_has_brand(const posting_route_row *route, const posting_route_subject *subject);
__attribute__((warn_unused_result)) bool posting_route_matches(const posting_route_row *route, const posting_route_subject *subject);
__attribute__((warn_unused_result)) uint8_t posting_route_story_for(const posting_route_table *table, const posting_route_subject *subject);
__attribute__((warn_unused_result)) uint8_t posting_route_story_of(const posting_route_table *table, uint16_t route_id, uint8_t channel);
__attribute__((warn_unused_result)) const posting_route_ids *posting_route_ids_for(const posting_route_table *table, const posting_route_subject *subject);
__attribute__((warn_unused_result)) const posting_route_ids *posting_route_channel_ids(const posting_route_table *table, uint8_t channel);
__attribute__((warn_unused_result)) core_str_t posting_route_id_of(const posting_route_ids *ids, uint8_t kind);
__attribute__((warn_unused_result)) bool posting_route_names_place(const posting_route_ids *ids);
__attribute__((warn_unused_result)) const posting_route_ids *posting_route_ids_before(const posting_route_table *table, const posting_route_subject *subject);
__attribute__((warn_unused_result)) bool posting_route_place_of(const posting_route_ids *ids, uint8_t account, uint8_t dest[POSTING_ROUTE_PLACE_BYTES]);
__attribute__((warn_unused_result)) bool posting_route_same_place(const posting_route_ids *left, const posting_route_ids *right);
__attribute__((warn_unused_result)) bool posting_route_apply(const posting_route_table *table, const posting_route_subject *subject,
                                                             posting_route_applied *dest);
void posting_route_note(posting_route_setup *setup, const posting_route_applied *now, int64_t time_us);
__attribute__((warn_unused_result)) uint8_t posting_route_marks(const posting_route_setup *setup, const posting_route_counts *now,
                                                                posting_route_pictures pictures);
__attribute__((warn_unused_result)) bool posting_route_read_ids(const posting_route_ids_input *input, posting_route_ids *dest);

__attribute__((warn_unused_result)) bool posting_route_take_ids(posting_route_table *table, const posting_route_ids *ids);
__attribute__((warn_unused_result)) bool posting_route_take_story(posting_route_table *table, uint16_t route_id, uint8_t channel, uint8_t story);
__attribute__((warn_unused_result)) bool posting_route_take_account(posting_route_table *table, uint8_t channel, uint8_t account);
__attribute__((warn_unused_result)) uint8_t posting_route_account_of(const posting_route_table *table, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_route_take_form(posting_route_table *table, const posting_route_form *form);
__attribute__((warn_unused_result)) bool posting_route_form_of(const posting_route_table *table, uint16_t route_id, uint8_t channel, posting_route_form *dest);
__attribute__((warn_unused_result)) bool posting_route_form_for(const posting_route_table *table, const posting_route_subject *subject,
                                                                const posting_route_change *change, posting_route_form *dest);

__attribute__((warn_unused_result)) bool posting_route_take_prefix(posting_route_table *table, uint8_t channel, core_str_t prefix);
__attribute__((warn_unused_result)) core_str_t posting_route_prefix_of(const posting_route_table *table, uint8_t channel);
__attribute__((warn_unused_result)) uint32_t posting_route_prefix_changes(const posting_route_table *table, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_route_outgoing(const posting_route_table *table, uint8_t channel, const posting_route_picture *picture,
                                                                posting_route_address *dest);

#endif
