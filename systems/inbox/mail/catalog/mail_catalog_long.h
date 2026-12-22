#ifndef SYSTEMS_INBOX_MAIL_CATALOG_MAIL_CATALOG_LONG_H
#define SYSTEMS_INBOX_MAIL_CATALOG_MAIL_CATALOG_LONG_H

enum {
    MAIL_REPLY_FAILED_TOO_LONG = MAIL_SCOPE * EV_SCOPE_KINDS + 54,
    MAIL_RECIPIENT_BLOB_LONG = MAIL_SCOPE * EV_SCOPE_KINDS + 55,
    MAIL_SEND_WANTED_LONG = MAIL_SCOPE * EV_SCOPE_KINDS + 56,
    MAIL_REPLY_FAILED_WINDOW_CLOSED = MAIL_SCOPE * EV_SCOPE_KINDS + 57,
    MAIL_SEND_WANTED_PAGE = MAIL_SCOPE * EV_SCOPE_KINDS + 58
};

enum {
    MAIL_WAITING_SUMMARY = MAIL_SCOPE * EV_SCOPE_KINDS + 60,
    MAIL_WAITING_FOR_POSTING = MAIL_SCOPE * EV_SCOPE_KINDS + 61
};

enum {
    MAIL_WAITING_MESSAGES_MAX = 1024,
    MAIL_WAITING_REPLIES_MAX = 256
};

enum {
    MAIL_WAITING_SUMMARY_BYTES = 16,
    MAIL_WAITING_FOR_POSTING_BYTES = 16
};

enum {
    MAIL_REPLY_FAIL_REFUSED = 1, MAIL_REPLY_FAIL_UNREACHABLE = 2, MAIL_REPLY_FAIL_BAD_CONFIG = 3,
    MAIL_REPLY_FAIL_NOT_SENT = 4, MAIL_REPLY_FAIL_TOO_LONG = 5, MAIL_REPLY_FAIL_WINDOW_CLOSED = 6
};

enum {
    MAIL_SEND_WANTED_PAGE_BYTES = 168
};

typedef struct mail_send_wanted_page {
    uint64_t send_seq;
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t recipient_blob_hash[MAIL_HASH_BYTES];
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint8_t recipient_mark_hash[MAIL_HASH_BYTES];
    int64_t window_closes_utc;
    uint32_t revision;
    uint32_t text_bytes;
    uint32_t recipient_blob_bytes;
    uint32_t approved_by;
    uint8_t channel;
    uint8_t disclosure;
    uint8_t reserved[6];
} mail_send_wanted_page;

_Static_assert(sizeof(mail_send_wanted_page) == MAIL_SEND_WANTED_PAGE_BYTES, "168");

typedef struct mail_waiting_summary {
    int64_t oldest_received_utc;
    uint32_t waiting_count;
    uint32_t replies_pending_count;
} mail_waiting_summary;

_Static_assert(sizeof(mail_waiting_summary) == MAIL_WAITING_SUMMARY_BYTES, "16");

typedef struct mail_waiting_for_posting {
    int64_t oldest_received_utc;
    uint32_t waiting_count;
    uint32_t replies_pending_count;
} mail_waiting_for_posting;

_Static_assert(sizeof(mail_waiting_for_posting) == MAIL_WAITING_FOR_POSTING_BYTES, "16");

extern const ev_entry mail_reply_failed_too_long_entry, mail_recipient_blob_long_entry, mail_send_wanted_long_entry;
extern const ev_entry mail_reply_failed_window_closed_entry, mail_send_wanted_page_entry;
extern const ev_entry mail_waiting_summary_entry;
extern const ev_entry mail_waiting_for_posting_entry;

#endif
