#ifndef SYSTEMS_INBOX_SOURCES_CATALOG_SOURCES_CATALOG_LONG_H
#define SYSTEMS_INBOX_SOURCES_CATALOG_SOURCES_CATALOG_LONG_H

enum {
    SOURCES_REVIEWS_TARGET = SOURCES_SCOPE * EV_SCOPE_KINDS + 45,
    SOURCES_RECIPIENT_BLOB_LONG = SOURCES_SCOPE * EV_SCOPE_KINDS + 46,
    SOURCES_SEND_WANTED_LONG = SOURCES_SCOPE * EV_SCOPE_KINDS + 47,
    SOURCES_SEND_WANTED_PAGE = SOURCES_SCOPE * EV_SCOPE_KINDS + 48
};

enum {
    SOURCES_RECIPIENT_BLOB_LONG_MAX_BYTES = 128,
    SOURCES_REVIEWS_TARGET_MAX_BYTES = 32,
    SOURCES_SEND_FAIL_TOO_LONG = 5,
    SOURCES_REVIEWS_TARGET_BYTES = 72,
    SOURCES_REVIEWS_SEND_MAX_ATTEMPTS = 3,
    SOURCES_REVIEWS_SEND_TEXT_MAX_BYTES = 4096,
    SOURCES_SERVICE_PAGE_SEND = 5,
    SOURCES_OP_REPLY_COMMENT = 6,
    SOURCES_OP_REPLY_MESSAGE = 7,
    SOURCES_PAGE_SEND_TEXT_MAX_BYTES = 8192,
    SOURCES_SEND_WANTED_PAGE_BYTES = 168,
    SOURCES_SERVICE_INSTAGRAM_SEND = 6,
    SOURCES_OP_REPLY_INSTAGRAM_COMMENT = 8,
    SOURCES_OP_REPLY_INSTAGRAM_MESSAGE = 9,
    SOURCES_INSTAGRAM_SEND_TEXT_MAX_BYTES = 8192
};

typedef struct sources_reviews_target {
    uint8_t account[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    uint8_t location[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    uint8_t account_bytes;
    uint8_t location_bytes;
    uint8_t reserved[6];
} sources_reviews_target;

typedef struct sources_send_wanted_page {
    uint64_t send_seq;
    uint8_t reply_id[SOURCES_REPLY_ID_BYTES];
    uint8_t thread_id[16];
    uint8_t recipient_blob_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    uint8_t recipient_mark_hash[SOURCES_HASH_BYTES];
    int64_t window_closes_utc;
    uint32_t revision;
    uint32_t text_bytes;
    uint32_t recipient_blob_bytes;
    uint32_t approved_by;
    uint8_t channel;
    uint8_t disclosure;
    uint8_t reserved[6];
} sources_send_wanted_page;

_Static_assert(sizeof(sources_reviews_target) == SOURCES_REVIEWS_TARGET_BYTES, "72");
_Static_assert(sizeof(sources_send_wanted_page) == SOURCES_SEND_WANTED_PAGE_BYTES, "168");

extern const ev_entry sources_reviews_target_entry, sources_recipient_blob_long_entry, sources_send_wanted_long_entry;
extern const ev_entry sources_send_wanted_page_entry;

#endif
