#ifndef SYSTEMS_INBOX_SOURCES_CATALOG_SOURCES_CATALOG_LONG_H
#define SYSTEMS_INBOX_SOURCES_CATALOG_SOURCES_CATALOG_LONG_H

enum {
    SOURCES_REVIEWS_TARGET = SOURCES_SCOPE * EV_SCOPE_KINDS + 45,
    SOURCES_RECIPIENT_BLOB_LONG = SOURCES_SCOPE * EV_SCOPE_KINDS + 46,
    SOURCES_SEND_WANTED_LONG = SOURCES_SCOPE * EV_SCOPE_KINDS + 47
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
    SOURCES_PAGE_SEND_TEXT_MAX_BYTES = 8192
};

typedef struct sources_reviews_target {
    uint8_t account[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    uint8_t location[SOURCES_REVIEWS_TARGET_MAX_BYTES];
    uint8_t account_bytes;
    uint8_t location_bytes;
    uint8_t reserved[6];
} sources_reviews_target;

_Static_assert(sizeof(sources_reviews_target) == SOURCES_REVIEWS_TARGET_BYTES, "72");

extern const ev_entry sources_reviews_target_entry, sources_recipient_blob_long_entry, sources_send_wanted_long_entry;

#endif
