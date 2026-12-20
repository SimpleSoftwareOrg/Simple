#ifndef SYSTEMS_VENUE_CALENDAR_CATALOG_CALENDAR_CATALOG_H
#define SYSTEMS_VENUE_CALENDAR_CATALOG_CALENDAR_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    CALENDAR_SCOPE = 1,
    CALENDAR_PUT_EVENT = CALENDAR_SCOPE * EV_SCOPE_KINDS + 0,
    CALENDAR_PUT_NAME = CALENDAR_SCOPE * EV_SCOPE_KINDS + 1,
    CALENDAR_PUT_SLUG = CALENDAR_SCOPE * EV_SCOPE_KINDS + 2,
    CALENDAR_PUT_BRAND = CALENDAR_SCOPE * EV_SCOPE_KINDS + 3,
    CALENDAR_DROP_EVENT = CALENDAR_SCOPE * EV_SCOPE_KINDS + 4,
    CALENDAR_PUT_EVENT_SERIES = CALENDAR_SCOPE * EV_SCOPE_KINDS + 5,
    CALENDAR_PUT_SERIES = CALENDAR_SCOPE * EV_SCOPE_KINDS + 6,
    CALENDAR_DROP_SERIES = CALENDAR_SCOPE * EV_SCOPE_KINDS + 7,
    CALENDAR_DROP_EVENT_GAP = CALENDAR_SCOPE * EV_SCOPE_KINDS + 8,
    CALENDAR_DROP_SERIES_GAP = CALENDAR_SCOPE * EV_SCOPE_KINDS + 9,
    CALENDAR_EVENT_SET = CALENDAR_SCOPE * EV_SCOPE_KINDS + 10,
    CALENDAR_EVENT_NAMED = CALENDAR_SCOPE * EV_SCOPE_KINDS + 11,
    CALENDAR_EVENT_SLUGGED = CALENDAR_SCOPE * EV_SCOPE_KINDS + 12,
    CALENDAR_BRAND_SET = CALENDAR_SCOPE * EV_SCOPE_KINDS + 13,
    CALENDAR_EVENT_REMOVED = CALENDAR_SCOPE * EV_SCOPE_KINDS + 14,
    CALENDAR_REJECTED = CALENDAR_SCOPE * EV_SCOPE_KINDS + 15,
    CALENDAR_EVENT_SERIES_SET = CALENDAR_SCOPE * EV_SCOPE_KINDS + 16,
    CALENDAR_SERIES_SET = CALENDAR_SCOPE * EV_SCOPE_KINDS + 17,
    CALENDAR_SERIES_REMOVED = CALENDAR_SCOPE * EV_SCOPE_KINDS + 18,
    CALENDAR_ANSWERED = CALENDAR_SCOPE * EV_SCOPE_KINDS + 19,
    CALENDAR_CLOCK_TICK = CALENDAR_SCOPE * EV_SCOPE_KINDS + 20,
    CALENDAR_CALL_ASKED = CALENDAR_SCOPE * EV_SCOPE_KINDS + 21,
    CALENDAR_CALL_REPLY = CALENDAR_SCOPE * EV_SCOPE_KINDS + 22,
    CALENDAR_DECLARE_ROW = CALENDAR_SCOPE * EV_SCOPE_KINDS + 23,
    CALENDAR_CLOCK_WAKE = CALENDAR_SCOPE * EV_SCOPE_KINDS + 24,
    CALENDAR_PUT_CONTENT = CALENDAR_SCOPE * EV_SCOPE_KINDS + 25,
    CALENDAR_EVENT_CONTENT_SET = CALENDAR_SCOPE * EV_SCOPE_KINDS + 26,
    CALENDAR_PUT_TICKETS = CALENDAR_SCOPE * EV_SCOPE_KINDS + 27,
    CALENDAR_EVENT_TICKETS_SET = CALENDAR_SCOPE * EV_SCOPE_KINDS + 28,
    CALENDAR_PUT_IMAGES = CALENDAR_SCOPE * EV_SCOPE_KINDS + 29,
    CALENDAR_EVENT_IMAGES_SET = CALENDAR_SCOPE * EV_SCOPE_KINDS + 30,
    CALENDAR_CONTENT_ANSWERED = CALENDAR_SCOPE * EV_SCOPE_KINDS + 31
};

enum {
    CALENDAR_ENTRIES = 32,
    CALENDAR_LIBRARIES = 3,
    CALENDAR_ID_BYTES = 16,
    CALENDAR_BRANDS_MAX = 8,
    CALENDAR_STATUS_MAX = 4,
    CALENDAR_KIND_MAX = 3,
    CALENDAR_FLAGS_MAX = 1,
    CALENDAR_TEXT_MAX = 56,
    CALENDAR_BRAND_NAME_MAX = 28,
    CALENDAR_BRAND_URL_MAX = 40,
    CALENDAR_BRAND_TEXT_MAX = 68,
    CALENDAR_LIMIT_MAX = 50,
    CALENDAR_NIGHT_MAX = 84005,
    CALENDAR_ANSWERED_TEXT_MAX = 4096,
    CALENDAR_TOOLS = 4
};

enum {
    CALENDAR_DJS_MAX = 1024,
    CALENDAR_DJS_COUNT_MAX = 16,
    CALENDAR_DJ_NAME_MAX = 64,
    CALENDAR_DESCRIPTION_EN_MAX = 4096,
    CALENDAR_DESCRIPTION_BG_MAX = 8192,
    CALENDAR_SHORT_DESCRIPTION_EN_MAX = 512,
    CALENDAR_SHORT_DESCRIPTION_BG_MAX = 1024,
    CALENDAR_DRESS_CODE_MAX = 256,
    CALENDAR_DRESS_CODE_BG_MAX = 512,
    CALENDAR_CONTENT_TAIL_MAX = 15616,
    CALENDAR_CONTENT_CUT_MASK = 0x7F,
    CALENDAR_TICKETS_MAX = 16,
    CALENDAR_TICKET_NAME_EN_MAX = 64,
    CALENDAR_TICKET_NAME_BG_MAX = 128,
    CALENDAR_TICKETS_TAIL_MAX = 3328,
    CALENDAR_IMAGES_MAX = 16,
    CALENDAR_IMAGE_VARIANT_MAX = 32,
    CALENDAR_IMAGE_URL_MAX = 256,
    CALENDAR_IMAGES_TAIL_MAX = 4736
};

enum {
    CALENDAR_CUT_DJS = 1u << 0,
    CALENDAR_CUT_DESCRIPTION_EN = 1u << 1,
    CALENDAR_CUT_DESCRIPTION_BG = 1u << 2,
    CALENDAR_CUT_SHORT_DESCRIPTION_EN = 1u << 3,
    CALENDAR_CUT_SHORT_DESCRIPTION_BG = 1u << 4,
    CALENDAR_CUT_DRESS_CODE = 1u << 5,
    CALENDAR_CUT_DRESS_CODE_BG = 1u << 6,
    CALENDAR_CUT_TICKETS = 1u << 7,
    CALENDAR_CUT_IMAGES = 1u << 8
};

enum {
    CALENDAR_CORE_BYTES = 40,
    CALENDAR_TEXT_BYTES = 24,
    CALENDAR_BRAND_BYTES = 8,
    CALENDAR_EVENT_ID_BYTES = 16,
    CALENDAR_EVENT_SERIES_BYTES = 32,
    CALENDAR_SERIES_BYTES = 24,
    CALENDAR_GAP_BYTES = 40,
    CALENDAR_REJECTED_BYTES = 24,
    CALENDAR_ANSWERED_BYTES = 72,
    CALENDAR_CONTENT_BYTES = 40,
    CALENDAR_TICKETS_BYTES = 24,
    CALENDAR_TICKET_ROW_BYTES = 208,
    CALENDAR_IMAGES_BYTES = 24,
    CALENDAR_IMAGE_ROW_BYTES = 296,
    CALENDAR_CONTENT_ANSWERED_BYTES = 56
};

enum {
    CALENDAR_REJECTED_FULL = 1,
    CALENDAR_REJECTED_BAD_BRAND = 2,
    CALENDAR_REJECTED_BAD_TIME = 3,
    CALENDAR_REJECTED_BAD_TEXT = 4,
    CALENDAR_REJECTED_BAD_SERIES = 5
};

enum { CALENDAR_GAP_FROM_LOWEST = 1, CALENDAR_GAP_TO_HIGHEST = 2, CALENDAR_GAP_REMOVES_MAX = 8 };

enum {
    CALENDAR_OUTCOME_UPCOMING = 1,
    CALENDAR_OUTCOME_FOUND = 2,
    CALENDAR_OUTCOME_SERIES = 3,
    CALENDAR_OUTCOME_BAD_ARGUMENTS = 4,
    CALENDAR_OUTCOME_BROKEN = 5,
    CALENDAR_OUTCOME_FOUND_RANGE = 6
};

enum {
    CALENDAR_CONTENT_OUTCOME_CONTENT = 1,
    CALENDAR_CONTENT_OUTCOME_BAD_ARGUMENTS = 2,
    CALENDAR_CONTENT_OUTCOME_BROKEN = 3
};

typedef struct calendar_put_event {
    uint8_t event_id[CALENDAR_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
    uint8_t reserved[3];
} calendar_put_event;

typedef struct calendar_event_set {
    uint8_t event_id[CALENDAR_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
    uint8_t reserved[3];
} calendar_event_set;

typedef struct calendar_put_name {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint16_t text_bytes;
    uint8_t reserved[6];
} calendar_put_name;

typedef struct calendar_put_brand {
    uint8_t brand;
    uint8_t name_bytes;
    uint8_t url_bytes;
    uint8_t reserved[5];
} calendar_put_brand;

typedef struct calendar_brand_set {
    uint8_t brand;
    uint8_t name_bytes;
    uint8_t url_bytes;
    uint8_t reserved[5];
} calendar_brand_set;

typedef struct calendar_drop_event {
    uint8_t event_id[CALENDAR_ID_BYTES];
} calendar_drop_event;

typedef struct calendar_put_event_series {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint8_t series_id[CALENDAR_ID_BYTES];
} calendar_put_event_series;

typedef struct calendar_put_series {
    uint8_t series_id[CALENDAR_ID_BYTES];
    uint16_t name_bytes;
    uint8_t reserved[6];
} calendar_put_series;

typedef struct calendar_drop_series {
    uint8_t series_id[CALENDAR_ID_BYTES];
} calendar_drop_series;

typedef struct calendar_drop_event_gap {
    uint8_t after[CALENDAR_ID_BYTES];
    uint8_t before[CALENDAR_ID_BYTES];
    uint8_t bounds;
    uint8_t reserved[7];
} calendar_drop_event_gap;

typedef struct calendar_rejected {
    uint8_t subject[CALENDAR_ID_BYTES];
    uint8_t reason;
    uint8_t reserved[7];
} calendar_rejected;

typedef struct calendar_answered {
    call_request call;
    int64_t offset;
    int32_t first_night;
    int32_t last_night;
    uint8_t series_id[CALENDAR_ID_BYTES];
    uint16_t text_bytes;
    uint8_t limit;
    uint8_t brand;
    uint8_t series_given;
    uint8_t outcome;
    uint8_t reserved[2];
} calendar_answered;

typedef struct calendar_put_content {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint16_t djs_bytes;
    uint16_t description_en_bytes;
    uint16_t description_bg_bytes;
    uint16_t short_description_en_bytes;
    uint16_t short_description_bg_bytes;
    uint16_t dress_code_bytes;
    uint16_t dress_code_bg_bytes;
    uint16_t cut_fields;
    uint8_t reserved[8];
} calendar_put_content;

typedef struct calendar_event_content_set {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint16_t djs_bytes;
    uint16_t description_en_bytes;
    uint16_t description_bg_bytes;
    uint16_t short_description_en_bytes;
    uint16_t short_description_bg_bytes;
    uint16_t dress_code_bytes;
    uint16_t dress_code_bg_bytes;
    uint16_t cut_fields;
    uint8_t reserved[8];
} calendar_event_content_set;

typedef struct calendar_put_tickets {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint8_t count;
    uint8_t cut;
    uint8_t reserved[6];
} calendar_put_tickets;

typedef struct calendar_event_tickets_set {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint8_t count;
    uint8_t cut;
    uint8_t reserved[6];
} calendar_event_tickets_set;

typedef struct calendar_ticket_row {
    int64_t price;
    uint8_t per_couple;
    uint8_t en_len;
    uint8_t bg_len;
    uint8_t reserved[5];
    char name_en[CALENDAR_TICKET_NAME_EN_MAX];
    char name_bg[CALENDAR_TICKET_NAME_BG_MAX];
} calendar_ticket_row;

typedef struct calendar_put_images {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint8_t count;
    uint8_t cut;
    uint8_t reserved[6];
} calendar_put_images;

typedef struct calendar_event_images_set {
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint8_t count;
    uint8_t cut;
    uint8_t reserved[6];
} calendar_event_images_set;

typedef struct calendar_image_row {
    uint16_t order;
    uint8_t var_len;
    uint8_t reserved;
    uint16_t url_len;
    uint8_t pad[2];
    char variant[CALENDAR_IMAGE_VARIANT_MAX];
    char url[CALENDAR_IMAGE_URL_MAX];
} calendar_image_row;

typedef struct calendar_content_answered {
    call_request call;
    uint8_t event_id[CALENDAR_ID_BYTES];
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reserved[5];
} calendar_content_answered;

_Static_assert(sizeof(calendar_put_event) == CALENDAR_CORE_BYTES, "the event core is 40 bytes");
_Static_assert(offsetof(calendar_put_event, start_utc) == 16, "calendar_put_event.start_utc is at 16");
_Static_assert(offsetof(calendar_put_event, end_utc) == 24, "calendar_put_event.end_utc is at 24");
_Static_assert(offsetof(calendar_put_event, brand) == 32, "calendar_put_event.brand is at 32");
_Static_assert(offsetof(calendar_put_event, flags) == 36, "calendar_put_event.flags is at 36");
_Static_assert(offsetof(calendar_put_event, reserved) == 37, "calendar_put_event.reserved is at 37");
_Static_assert(sizeof(calendar_event_set) == CALENDAR_CORE_BYTES, "the event fact is 40 bytes");
_Static_assert(offsetof(calendar_event_set, reserved) == 37, "calendar_event_set.reserved is at 37");
_Static_assert(sizeof(calendar_brand_set) == CALENDAR_BRAND_BYTES, "the brand fact is 8 bytes");
_Static_assert(sizeof(calendar_put_name) == CALENDAR_TEXT_BYTES, "an event text record is 24 bytes");
_Static_assert(offsetof(calendar_put_name, text_bytes) == 16, "calendar_put_name.text_bytes is at 16");
_Static_assert(offsetof(calendar_put_name, reserved) == 18, "calendar_put_name.reserved is at 18");
_Static_assert(sizeof(calendar_put_brand) == CALENDAR_BRAND_BYTES, "a brand record is 8 bytes");
_Static_assert(offsetof(calendar_put_brand, name_bytes) == 1, "calendar_put_brand.name_bytes is at 1");
_Static_assert(offsetof(calendar_put_brand, url_bytes) == 2, "calendar_put_brand.url_bytes is at 2");
_Static_assert(sizeof(calendar_drop_event) == CALENDAR_EVENT_ID_BYTES, "an event id record is 16 bytes");
_Static_assert(sizeof(calendar_put_event_series) == CALENDAR_EVENT_SERIES_BYTES, "an event series record is 32 bytes");
_Static_assert(offsetof(calendar_put_event_series, series_id) == 16, "calendar_put_event_series.series_id is at 16");
_Static_assert(sizeof(calendar_put_series) == CALENDAR_SERIES_BYTES, "a series record is 24 bytes");
_Static_assert(offsetof(calendar_put_series, name_bytes) == 16, "calendar_put_series.name_bytes is at 16");
_Static_assert(sizeof(calendar_drop_series) == CALENDAR_EVENT_ID_BYTES, "a series id record is 16 bytes");
_Static_assert(sizeof(calendar_drop_event_gap) == CALENDAR_GAP_BYTES, "a gap record is 40 bytes");
_Static_assert(offsetof(calendar_drop_event_gap, before) == 16, "calendar_drop_event_gap.before is at 16");
_Static_assert(offsetof(calendar_drop_event_gap, bounds) == 32, "calendar_drop_event_gap.bounds is at 32");
_Static_assert(sizeof(calendar_rejected) == CALENDAR_REJECTED_BYTES, "calendar.rejected is 24 bytes");
_Static_assert(offsetof(calendar_rejected, reason) == 16, "calendar_rejected.reason is at 16");
_Static_assert(sizeof(calendar_answered) == CALENDAR_ANSWERED_BYTES, "calendar.answered is 72 bytes");
_Static_assert(offsetof(calendar_answered, offset) == 32, "calendar_answered.offset is at 32");
_Static_assert(offsetof(calendar_answered, first_night) == 40, "calendar_answered.first_night is at 40");
_Static_assert(offsetof(calendar_answered, last_night) == 44, "calendar_answered.last_night is at 44");
_Static_assert(offsetof(calendar_answered, series_id) == 48, "calendar_answered.series_id is at 48");
_Static_assert(offsetof(calendar_answered, text_bytes) == 64, "calendar_answered.text_bytes is at 64");
_Static_assert(offsetof(calendar_answered, limit) == 66, "calendar_answered.limit is at 66");
_Static_assert(offsetof(calendar_answered, outcome) == 69, "calendar_answered.outcome is at 69");
_Static_assert(offsetof(calendar_answered, reserved) == 70, "calendar_answered.reserved is at 70");
_Static_assert(sizeof(calendar_put_content) == CALENDAR_CONTENT_BYTES, "calendar.put_content is 40 bytes");
_Static_assert(sizeof(calendar_event_content_set) == CALENDAR_CONTENT_BYTES, "calendar.event_content_set is 40 bytes");
_Static_assert(offsetof(calendar_put_content, djs_bytes) == 16, "calendar_put_content.djs_bytes is at 16");
_Static_assert(offsetof(calendar_put_content, cut_fields) == 30, "calendar_put_content.cut_fields is at 30");
_Static_assert(offsetof(calendar_put_content, reserved) == 32, "calendar_put_content.reserved is at 32");
_Static_assert(sizeof(calendar_put_tickets) == CALENDAR_TICKETS_BYTES, "calendar.put_tickets is 24 bytes");
_Static_assert(sizeof(calendar_event_tickets_set) == CALENDAR_TICKETS_BYTES, "calendar.event_tickets_set is 24 bytes");
_Static_assert(offsetof(calendar_put_tickets, count) == 16, "calendar_put_tickets.count is at 16");
_Static_assert(offsetof(calendar_put_tickets, cut) == 17, "calendar_put_tickets.cut is at 17");
_Static_assert(offsetof(calendar_put_tickets, reserved) == 18, "calendar_put_tickets.reserved is at 18");
_Static_assert(sizeof(calendar_ticket_row) == CALENDAR_TICKET_ROW_BYTES, "calendar_ticket_row is 208 bytes");
_Static_assert(offsetof(calendar_ticket_row, per_couple) == 8, "calendar_ticket_row.per_couple is at 8");
_Static_assert(offsetof(calendar_ticket_row, en_len) == 9, "calendar_ticket_row.en_len is at 9");
_Static_assert(offsetof(calendar_ticket_row, bg_len) == 10, "calendar_ticket_row.bg_len is at 10");
_Static_assert(offsetof(calendar_ticket_row, reserved) == 11, "calendar_ticket_row.reserved is at 11");
_Static_assert(offsetof(calendar_ticket_row, name_en) == 16, "calendar_ticket_row.name_en is at 16");
_Static_assert(offsetof(calendar_ticket_row, name_bg) == 80, "calendar_ticket_row.name_bg is at 80");
_Static_assert(sizeof(calendar_put_images) == CALENDAR_IMAGES_BYTES, "calendar.put_images is 24 bytes");
_Static_assert(sizeof(calendar_event_images_set) == CALENDAR_IMAGES_BYTES, "calendar.event_images_set is 24 bytes");
_Static_assert(offsetof(calendar_put_images, count) == 16, "calendar_put_images.count is at 16");
_Static_assert(offsetof(calendar_put_images, cut) == 17, "calendar_put_images.cut is at 17");
_Static_assert(offsetof(calendar_put_images, reserved) == 18, "calendar_put_images.reserved is at 18");
_Static_assert(sizeof(calendar_image_row) == CALENDAR_IMAGE_ROW_BYTES, "calendar_image_row is 296 bytes");
_Static_assert(offsetof(calendar_image_row, var_len) == 2, "calendar_image_row.var_len is at 2");
_Static_assert(offsetof(calendar_image_row, reserved) == 3, "calendar_image_row.reserved is at 3");
_Static_assert(offsetof(calendar_image_row, url_len) == 4, "calendar_image_row.url_len is at 4");
_Static_assert(offsetof(calendar_image_row, pad) == 6, "calendar_image_row.pad is at 6");
_Static_assert(offsetof(calendar_image_row, variant) == 8, "calendar_image_row.variant is at 8");
_Static_assert(offsetof(calendar_image_row, url) == 40, "calendar_image_row.url is at 40");
_Static_assert(sizeof(calendar_content_answered) == CALENDAR_CONTENT_ANSWERED_BYTES,
               "calendar.content_answered is 56 bytes");
_Static_assert(offsetof(calendar_content_answered, event_id) == 32, "calendar_content_answered.event_id is at 32");
_Static_assert(offsetof(calendar_content_answered, text_bytes) == 48, "calendar_content_answered.text_bytes is at 48");
_Static_assert(offsetof(calendar_content_answered, outcome) == 50, "calendar_content_answered.outcome is at 50");
_Static_assert(offsetof(calendar_content_answered, reserved) == 51, "calendar_content_answered.reserved is at 51");

extern const ev_entry calendar_put_event_entry;
extern const ev_entry calendar_put_name_entry;
extern const ev_entry calendar_put_slug_entry;
extern const ev_entry calendar_put_brand_entry;
extern const ev_entry calendar_drop_event_entry;
extern const ev_entry calendar_put_event_series_entry;
extern const ev_entry calendar_put_series_entry;
extern const ev_entry calendar_drop_series_entry;
extern const ev_entry calendar_drop_event_gap_entry;
extern const ev_entry calendar_drop_series_gap_entry;
extern const ev_entry calendar_event_set_entry;
extern const ev_entry calendar_event_named_entry;
extern const ev_entry calendar_event_slugged_entry;
extern const ev_entry calendar_brand_set_entry;
extern const ev_entry calendar_event_removed_entry;
extern const ev_entry calendar_rejected_entry;
extern const ev_entry calendar_event_series_set_entry;
extern const ev_entry calendar_series_set_entry;
extern const ev_entry calendar_series_removed_entry;
extern const ev_entry calendar_answered_entry;
extern const ev_entry calendar_put_content_entry;
extern const ev_entry calendar_event_content_set_entry;
extern const ev_entry calendar_put_tickets_entry;
extern const ev_entry calendar_event_tickets_set_entry;
extern const ev_entry calendar_put_images_entry;
extern const ev_entry calendar_event_images_set_entry;
extern const ev_entry calendar_content_answered_entry;
extern const ev_catalog calendar_catalog;
extern const declare_tool calendar_rows[];
extern const declare_table calendar_table;

#endif
