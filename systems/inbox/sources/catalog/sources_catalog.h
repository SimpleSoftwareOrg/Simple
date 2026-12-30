#ifndef SYSTEMS_INBOX_SOURCES_CATALOG_SOURCES_CATALOG_H
#define SYSTEMS_INBOX_SOURCES_CATALOG_SOURCES_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    SOURCES_SYSTEM_NUMBER = 8,
    SOURCES_SCOPE = 2,
    SOURCES_POLL_STARTED = SOURCES_SCOPE * EV_SCOPE_KINDS + 0,
    SOURCES_POLL_ENDED = SOURCES_SCOPE * EV_SCOPE_KINDS + 1,
    SOURCES_OFFSET_ADVANCED = SOURCES_SCOPE * EV_SCOPE_KINDS + 2,
    SOURCES_CHAT_ADDED = SOURCES_SCOPE * EV_SCOPE_KINDS + 3,
    SOURCES_CHAT_REMOVED = SOURCES_SCOPE * EV_SCOPE_KINDS + 4,
    SOURCES_SETTINGS_SET = SOURCES_SCOPE * EV_SCOPE_KINDS + 5,
    SOURCES_STOPPED = SOURCES_SCOPE * EV_SCOPE_KINDS + 6,
    SOURCES_REJECTED = SOURCES_SCOPE * EV_SCOPE_KINDS + 7,
    SOURCES_TEXT_SPAN = SOURCES_SCOPE * EV_SCOPE_KINDS + 8,
    SOURCES_MESSAGE_READY = SOURCES_SCOPE * EV_SCOPE_KINDS + 9,
    SOURCES_CLOCK_TICK = SOURCES_SCOPE * EV_SCOPE_KINDS + 10,
    SOURCES_CLOCK_WAKE = SOURCES_SCOPE * EV_SCOPE_KINDS + 11,
    SOURCES_OUTCALL_WANT = SOURCES_SCOPE * EV_SCOPE_KINDS + 12,
    SOURCES_OUTCALL_GO = SOURCES_SCOPE * EV_SCOPE_KINDS + 13,
    SOURCES_OUTCALL_RESULT = SOURCES_SCOPE * EV_SCOPE_KINDS + 14,
    SOURCES_OUTCALL_DONE = SOURCES_SCOPE * EV_SCOPE_KINDS + 15,
    SOURCES_OUTCALL_REQUEST = SOURCES_SCOPE * EV_SCOPE_KINDS + 16,
    SOURCES_OUTCALL_ANSWERED = SOURCES_SCOPE * EV_SCOPE_KINDS + 17,
    SOURCES_REVIEW_SEEN = SOURCES_SCOPE * EV_SCOPE_KINDS + 18,
    SOURCES_REVIEWS_SUMMARY = SOURCES_SCOPE * EV_SCOPE_KINDS + 19,
    SOURCES_REVIEWS_STOPPED = SOURCES_SCOPE * EV_SCOPE_KINDS + 20,
    SOURCES_REVIEWS_SETTINGS = SOURCES_SCOPE * EV_SCOPE_KINDS + 21,
    SOURCES_REVIEWS_PAGE = SOURCES_SCOPE * EV_SCOPE_KINDS + 22,
    SOURCES_REVIEWS_MARK = SOURCES_SCOPE * EV_SCOPE_KINDS + 23,
    SOURCES_IO_BLOB_STORED = SOURCES_SCOPE * EV_SCOPE_KINDS + 24,
    SOURCES_HOOK_RECEIVED = SOURCES_SCOPE * EV_SCOPE_KINDS + 25,
    SOURCES_HOOK_SETTINGS = SOURCES_SCOPE * EV_SCOPE_KINDS + 26,
    SOURCES_HOOK_SEEN = SOURCES_SCOPE * EV_SCOPE_KINDS + 27,
    SOURCES_HOOK_ENDED = SOURCES_SCOPE * EV_SCOPE_KINDS + 28,
    SOURCES_CALL_ASKED = SOURCES_SCOPE * EV_SCOPE_KINDS + 29,
    SOURCES_CALL_REPLY = SOURCES_SCOPE * EV_SCOPE_KINDS + 30,
    SOURCES_DECLARE_ROW = SOURCES_SCOPE * EV_SCOPE_KINDS + 31,
    SOURCES_SUBMIT_SETTINGS = SOURCES_SCOPE * EV_SCOPE_KINDS + 32,
    SOURCES_SUBMIT_SEEN = SOURCES_SCOPE * EV_SCOPE_KINDS + 33,
    SOURCES_SUBMIT_REFUSED = SOURCES_SCOPE * EV_SCOPE_KINDS + 34,
    SOURCES_SUBMIT_ANSWERED = SOURCES_SCOPE * EV_SCOPE_KINDS + 35,
    SOURCES_MESSAGE_WINDOW = SOURCES_SCOPE * EV_SCOPE_KINDS + 36,
    SOURCES_SOURCE_ENABLED_SET = SOURCES_SCOPE * EV_SCOPE_KINDS + 37,
    SOURCES_SETUP_VIEWED = SOURCES_SCOPE * EV_SCOPE_KINDS + 38,
    SOURCES_OUTCALL_REQUEST_BLOBS = SOURCES_SCOPE * EV_SCOPE_KINDS + 39,
    SOURCES_OUTCALL_ANSWERED_BLOBS = SOURCES_SCOPE * EV_SCOPE_KINDS + 40,
    SOURCES_RECIPIENT_BLOB = SOURCES_SCOPE * EV_SCOPE_KINDS + 41,
    SOURCES_SEND_WANTED = SOURCES_SCOPE * EV_SCOPE_KINDS + 42,
    SOURCES_SEND_ENDED = SOURCES_SCOPE * EV_SCOPE_KINDS + 43,
    SOURCES_SEND_CANCEL = SOURCES_SCOPE * EV_SCOPE_KINDS + 44,
    SOURCES_HOOKS_RECEIVED = SOURCES_SCOPE * EV_SCOPE_KINDS + 49
};

enum {
    SOURCES_ENTRIES = 50, SOURCES_LIBRARIES = 6, SOURCES_HASH_BYTES = 32, SOURCES_REPLY_ID_BYTES = 16,
    SOURCES_CHANNEL_TELEGRAM = 1, SOURCES_CHANNEL_REVIEWS = 2,
    SOURCES_CHANNEL_PAGE_MESSAGE = 3, SOURCES_CHANNEL_PAGE_COMMENT = 4,
    SOURCES_CHANNEL_INSTAGRAM_MESSAGE = 5, SOURCES_CHANNEL_INSTAGRAM_COMMENT = 6,
    SOURCES_CHANNEL_MAIL = 7, SOURCES_CHANNELS_MAX = 16, SOURCES_ALLOW_CAP = 64,
    SOURCES_SERVICE_TELEGRAM = 1,
    SOURCES_SERVICE_REVIEWS = 2,
    SOURCES_SERVICE_TELEGRAM_SEND = 3, SOURCES_SERVICE_REVIEWS_SEND = 4,
    SOURCES_OP_GET_UPDATES = 1,
    SOURCES_OP_LIST_REVIEWS = 2,
    SOURCES_OP_REFRESH_TOKEN = 3,
    SOURCES_OP_SEND_MESSAGE = 4, SOURCES_OP_REPLY_REVIEW = 5,
    SOURCES_RECIPIENT_BLOB_MAX_BYTES = 64,
    SOURCES_SEND_OUTCOME_SENT = 1, SOURCES_SEND_OUTCOME_FAILED = 2, SOURCES_SEND_OUTCOME_UNKNOWN = 3,
    SOURCES_CANCEL_WITHDRAWN = 1, SOURCES_CANCEL_EDITED = 2, SOURCES_CANCEL_ERASED = 3,
    SOURCES_SEND_FAIL_REFUSED = 1, SOURCES_SEND_FAIL_UNREACHABLE = 2,
    SOURCES_SEND_FAIL_BAD_CONFIG = 3, SOURCES_SEND_FAIL_NOT_SENT = 4,
    SOURCES_SEND_UNK_RESTART = 1, SOURCES_SEND_UNK_LOST = 2, SOURCES_SEND_UNK_TIMEOUT = 3,
    SOURCES_SEND_UNK_BAD_ANSWER = 4, SOURCES_SEND_UNK_LEASE = 5,
    SOURCES_TELEGRAM_SEND_MAX_ATTEMPTS = 3,
    SOURCES_TELEGRAM_SEND_TEXT_MAX_BYTES = 8192,
    SOURCES_TELEGRAM_SEND_CHAT_MAX_BYTES = 20,
    SOURCES_LIMIT_DEFAULT = 20,
    SOURCES_LIMIT_MIN = 1,
    SOURCES_LIMIT_MAX = 64,
    SOURCES_PERIOD_DEFAULT_S = 60,
    SOURCES_PERIOD_MIN_S = 10,
    SOURCES_PERIOD_MAX_S = 86400,
    SOURCES_TIMEOUT_DEFAULT_S = 0,
    SOURCES_TIMEOUT_MAX_S = 60,
    SOURCES_RETRY_AFTER_MAX_S = OUTCALL_RETRY_AFTER_MAX,
    SOURCES_TEXT_BYTES_MAX = OUTCALL_ANSWER_MAX,
    SOURCES_BUDGET_MS = OUTCALL_BUDGET_MAX_MS,
    SOURCES_REVIEWS_PAGE_SIZE = 50,
    SOURCES_REVIEWS_PAGES_MAX = 3,
    SOURCES_REVIEWS_PERIOD_DEFAULT_S = 3600,
    SOURCES_REVIEWS_PERIOD_MIN_S = 60,
    SOURCES_REVIEWS_PERIOD_MAX_S = 86400,
    SOURCES_REVIEWS_COLD_DEFAULT_DAYS = 7,
    SOURCES_REVIEWS_COLD_MIN_DAYS = 0,
    SOURCES_REVIEWS_COLD_MAX_DAYS = 90,
    SOURCES_REVIEWS_STARS_MAX = 5,
    SOURCES_REVIEWS_RATING_MILLI_MAX = 5000,
    SOURCES_REVIEWS_TOKEN_BYTES_MAX = 1024,
    SOURCES_REVIEWS_NANOS_MAX = 999999999,
    SOURCES_HOOK_PRODUCT_PAGE = 1,
    SOURCES_HOOK_PRODUCT_INSTAGRAM = 2,
    SOURCES_HOOK_ACCOUNTS_MAX = 8,
    SOURCES_HOOK_DEDUP_CAP = 256,
    SOURCES_HOOK_ITEMS_MAX = 32,
    SOURCES_HOOK_DM_WINDOW_DEFAULT_S = 86400,
    SOURCES_HOOK_COMMENT_WINDOW_DEFAULT_S = 604800,
    SOURCES_HOOK_WINDOW_MAX_S = 31536000,
    SOURCES_SUBMIT_SITES_MAX = 16,
    SOURCES_SUBMIT_WORKERS_MAX = 4,
    SOURCES_SUBMIT_WORKERS_BYTES = 128,
    SOURCES_SUBMIT_SITE_NAME_MAX = 32,
    SOURCES_SUBMIT_DEDUP_CAP = 1024,
    SOURCES_SUBMIT_KNOWN_MAX = 32,
    SOURCES_SUBMIT_RATE_DEFAULT = 120,
    SOURCES_SUBMIT_RATE_MAX = 256,
    SOURCES_SUBMIT_RATE_WINDOW_S = 3600,
    SOURCES_SUBMIT_FIELD_MAX = 256,
    SOURCES_SUBMIT_TEXT_BYTES_MAX = OUTCALL_ANSWER_MAX,
    SOURCES_SUBMIT_ANSWERED_TEXT_MAX = 256,
    SOURCES_SUBMIT_ASK_TOOLS = 2, SOURCES_SETUP_TOOLS = 4, SOURCES_SUBMIT_TOOLS = 6,
    SOURCES_SETUP_ACTION_NONE = 0, SOURCES_SETUP_ACTION_SETTINGS = 1, SOURCES_SETUP_ACTION_SOURCE_SET = 2,
    SOURCES_SETUP_ACTION_CALLER_ADD = 3, SOURCES_SETUP_ACTION_CALLER_REMOVE = 4,
    SOURCES_SETUP_TOOL_SETTINGS = 2, SOURCES_SETUP_TOOL_SOURCE_SET = 3,
    SOURCES_SETUP_TOOL_CALLER_ADD = 4, SOURCES_SETUP_TOOL_CALLER_REMOVE = 5,
    SOURCES_SETUP_AUDIT_ALLOWED = 1, SOURCES_SETUP_AUDIT_REFUSED = 2,
    SOURCES_SETUP_AUDIT_NOT_FOUND = 3, SOURCES_SETUP_AUDIT_INVALID = 4
};

enum {
    SOURCES_SUBMIT_OUTCOME_STORED = 1,
    SOURCES_SUBMIT_OUTCOME_KNOWN = 2,
    SOURCES_SUBMIT_OUTCOME_BITS = 3,
    SOURCES_SUBMIT_OUTCOME_REFUSED = 4,
    SOURCES_SUBMIT_OUTCOME_BAD_ARGS = 5,
    SOURCES_SUBMIT_OUTCOME_BROKEN = 6
};

enum {
    SOURCES_SUBMIT_REASON_NONE = 0,
    SOURCES_SUBMIT_REASON_CALLER = 1,
    SOURCES_SUBMIT_REASON_RATE = 2,
    SOURCES_SUBMIT_REASON_SITE = 3,
    SOURCES_SUBMIT_REASON_INLINE = 4,
    SOURCES_SUBMIT_REASON_TOO_LARGE = 5,
    SOURCES_SUBMIT_REASON_HASH = 6,
    SOURCES_SUBMIT_REASON_TIME = 7,
    SOURCES_SUBMIT_REASON_FIELD = 8,
    SOURCES_SUBMIT_REASON_BATCH = 9,
    SOURCES_SUBMIT_REASON_UNAVAILABLE = 10,
    SOURCES_SUBMIT_REASON_DIGEST = 11
};

enum {
    SOURCES_POLL_STARTED_BYTES = 16,
    SOURCES_POLL_ENDED_BYTES = 32,
    SOURCES_OFFSET_ADVANCED_BYTES = 16,
    SOURCES_CHAT_CHANGE_BYTES = 40,
    SOURCES_SETTINGS_SET_BYTES = 8,
    SOURCES_STOPPED_BYTES = 8,
    SOURCES_REJECTED_BYTES = 40,
    SOURCES_TEXT_SPAN_BYTES = 120,
    SOURCES_MESSAGE_READY_BYTES = 136,
    SOURCES_REVIEW_SEEN_BYTES = 88,
    SOURCES_REVIEWS_SUMMARY_BYTES = 16,
    SOURCES_REVIEWS_STOPPED_BYTES = 8,
    SOURCES_REVIEWS_SETTINGS_BYTES = 8,
    SOURCES_REVIEWS_PAGE_BYTES = 32,
    SOURCES_REVIEWS_MARK_BYTES = 24,
    SOURCES_HOOK_RECEIVED_BYTES = 48,
    SOURCES_HOOK_ACCOUNT_BYTES = 40,
    SOURCES_HOOK_SETTINGS_BYTES = 16,
    SOURCES_HOOK_SEEN_BYTES = 88,
    SOURCES_HOOK_ENDED_BYTES = 56,
    SOURCES_SUBMIT_SITE_BYTES = 40,
    SOURCES_SUBMIT_SETTINGS_BYTES = 144,
    SOURCES_SUBMIT_SEEN_BYTES = 80,
    SOURCES_SUBMIT_REFUSED_BYTES = 40,
    SOURCES_SUBMIT_ANSWERED_BYTES = 40,
    SOURCES_MESSAGE_WINDOW_BYTES = 48, SOURCES_SOURCE_ENABLED_SET_BYTES = 8, SOURCES_SETUP_VIEWED_BYTES = 40,
    SOURCES_RECIPIENT_BLOB_BYTES = 104, SOURCES_SEND_WANTED_BYTES = 160,
    SOURCES_SEND_ENDED_BYTES = 64, SOURCES_SEND_CANCEL_BYTES = 24
};

enum {
    SOURCES_STOP_NONE = 0,
    SOURCES_STOP_CONFLICT = 1,
    SOURCES_STOP_UNAUTHORIZED = 2,
    SOURCES_REVIEWS_STOP_PERMISSION = 3,
    SOURCES_REVIEWS_STOP_NOT_FOUND = 4
};

enum {
    SOURCES_REJECT_FULL = 1,
    SOURCES_REJECT_BAD_CHANNEL = 2,
    SOURCES_REJECT_BAD_HASH = 3,
    SOURCES_REJECT_BAD_SETTING = 4,
    SOURCES_REJECT_BAD_INPUT = 5,
    SOURCES_REJECT_STOPPED = 6
};

typedef struct sources_poll_started {
    int64_t offset;
    uint32_t call;
    uint8_t limit;
    uint8_t timeout_s;
    uint8_t reserved[2];
} sources_poll_started;

typedef struct sources_poll_ended {
    int64_t next_offset;
    uint32_t call;
    uint32_t retry_after_s;
    uint16_t updates;
    uint16_t accepted;
    uint16_t dropped;
    uint16_t no_text;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t reserved[5];
} sources_poll_ended;

typedef struct sources_offset_advanced {
    int64_t offset;
    uint32_t call;
    uint8_t reserved[4];
} sources_offset_advanced;

typedef struct sources_chat_change {
    uint8_t chat_hash[SOURCES_HASH_BYTES];
    uint8_t channel;
    uint8_t reserved[7];
} sources_chat_change;

typedef struct sources_settings_set {
    uint32_t period_s;
    uint16_t timeout_s;
    uint8_t limit;
    uint8_t channel;
} sources_settings_set;

typedef struct sources_stopped {
    uint32_t call;
    uint16_t http_status;
    uint8_t reason;
    uint8_t channel;
} sources_stopped;

typedef struct sources_rejected {
    uint8_t subject[SOURCES_HASH_BYTES];
    uint8_t reason;
    uint8_t channel;
    uint8_t reserved[6];
} sources_rejected;

typedef struct sources_text_span {
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    uint8_t blob_hash[SOURCES_HASH_BYTES];
    int64_t received_utc;
    uint32_t offset;
    uint32_t raw_bytes;
    uint32_t text_bytes;
    uint8_t in_blob;
    uint8_t channel;
    uint8_t reserved[2];
} sources_text_span;

typedef struct sources_message_ready {
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    uint8_t thread_key_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    uint8_t sender_hash[SOURCES_HASH_BYTES];
    uint32_t text_bytes;
    uint8_t channel;
    uint8_t reserved[3];
} sources_message_ready;

typedef struct sources_message_window {
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    int64_t window_closes_utc;
    uint8_t channel;
    uint8_t reserved[7];
} sources_message_window;

typedef struct sources_review_seen {
    uint8_t thread_key_hash[SOURCES_HASH_BYTES];
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    int64_t created_utc;
    int64_t updated_utc;
    uint8_t stars;
    uint8_t has_reply;
    uint8_t channel;
    uint8_t reserved[5];
} sources_review_seen;

typedef struct sources_reviews_summary {
    uint32_t call;
    uint32_t total_count;
    uint16_t average_milli;
    uint8_t has_rating;
    uint8_t has_total;
    uint8_t channel;
    uint8_t reserved[3];
} sources_reviews_summary;

typedef struct sources_reviews_stopped {
    uint32_t call;
    uint16_t http_status;
    uint8_t reason;
    uint8_t channel;
} sources_reviews_stopped;

typedef struct sources_reviews_settings {
    uint32_t period_s;
    uint16_t cold_start_days;
    uint8_t channel;
    uint8_t reserved[1];
} sources_reviews_settings;

typedef struct sources_reviews_page {
    int64_t newest_utc;
    uint32_t call;
    uint32_t newest_nanos;
    uint16_t token_bytes;
    uint16_t reviews_so_far;
    uint16_t accepted_so_far;
    uint16_t dropped_so_far;
    uint16_t no_text_so_far;
    uint8_t page_index;
    uint8_t has_newest;
    uint8_t channel;
    uint8_t reserved[3];
} sources_reviews_page;

typedef struct sources_reviews_mark {
    int64_t mark_utc;
    uint32_t mark_nanos;
    uint32_t call;
    uint8_t channel;
    uint8_t reserved[7];
} sources_reviews_mark;

typedef struct sources_hook_received {
    uint8_t blob_hash[SOURCES_HASH_BYTES];
    int64_t arrived_utc;
    uint32_t byte_count;
    uint8_t product;
    uint8_t reserved[3];
} sources_hook_received;

typedef struct sources_hook_account {
    uint8_t account_hash[SOURCES_HASH_BYTES];
    uint8_t product;
    uint8_t reserved[7];
} sources_hook_account;

typedef struct sources_hook_settings {
    uint32_t dm_window_s;
    uint32_t comment_window_s;
    uint8_t account_count;
    uint8_t reserved[7];
} sources_hook_settings;

typedef struct sources_hook_seen {
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    uint8_t thread_key_hash[SOURCES_HASH_BYTES];
    int64_t item_utc;
    int64_t window_closes_utc;
    uint8_t channel;
    uint8_t no_text;
    uint8_t edited;
    uint8_t reserved[5];
} sources_hook_seen;

typedef struct sources_hook_ended {
    uint8_t blob_hash[SOURCES_HASH_BYTES];
    uint16_t accepted;
    uint16_t no_text;
    uint16_t malformed;
    uint16_t wrong_account;
    uint16_t echo;
    uint16_t own_sender;
    uint16_t removed;
    uint16_t duplicate;
    uint16_t cut;
    uint8_t product;
    uint8_t reserved[5];
} sources_hook_ended;

typedef struct sources_submit_site {
    uint8_t name[SOURCES_SUBMIT_SITE_NAME_MAX];
    uint8_t name_bytes;
    uint8_t reserved[7];
} sources_submit_site;

typedef struct sources_submit_settings {
    uint8_t workers[SOURCES_SUBMIT_WORKERS_BYTES];
    uint32_t rate_per_hour;
    uint32_t max_text_bytes;
    uint8_t worker_count;
    uint8_t site_count;
    uint8_t reserved[6];
} sources_submit_settings;

typedef struct sources_submit_seen {
    uint8_t dedup_hash[SOURCES_HASH_BYTES];
    uint8_t worker_hash[SOURCES_HASH_BYTES];
    int64_t submitted_utc;
    int64_t message_utc;
} sources_submit_seen;

typedef struct sources_submit_refused {
    uint8_t worker_hash[SOURCES_HASH_BYTES];
    uint8_t reason;
    uint8_t tool;
    uint8_t reserved[6];
} sources_submit_refused;

typedef struct sources_submit_answered {
    call_request call;
    uint32_t known_bits;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
} sources_submit_answered;

_Static_assert(sizeof(sources_poll_started) == SOURCES_POLL_STARTED_BYTES, "16");
_Static_assert(sizeof(sources_poll_ended) == SOURCES_POLL_ENDED_BYTES, "32");
_Static_assert(sizeof(sources_offset_advanced) == SOURCES_OFFSET_ADVANCED_BYTES, "16");
_Static_assert(sizeof(sources_chat_change) == SOURCES_CHAT_CHANGE_BYTES, "40");
_Static_assert(sizeof(sources_settings_set) == SOURCES_SETTINGS_SET_BYTES, "8");
_Static_assert(sizeof(sources_stopped) == SOURCES_STOPPED_BYTES, "8"); _Static_assert(sizeof(sources_rejected) == SOURCES_REJECTED_BYTES, "40");
_Static_assert(sizeof(sources_text_span) == SOURCES_TEXT_SPAN_BYTES, "120");
_Static_assert(sizeof(sources_message_ready) == SOURCES_MESSAGE_READY_BYTES, "136");
_Static_assert(sizeof(sources_review_seen) == SOURCES_REVIEW_SEEN_BYTES, "88");
_Static_assert(sizeof(sources_reviews_summary) == SOURCES_REVIEWS_SUMMARY_BYTES, "16");
_Static_assert(sizeof(sources_reviews_stopped) == SOURCES_REVIEWS_STOPPED_BYTES, "8");
_Static_assert(sizeof(sources_reviews_settings) == SOURCES_REVIEWS_SETTINGS_BYTES, "8");
_Static_assert(sizeof(sources_reviews_page) == SOURCES_REVIEWS_PAGE_BYTES, "32");
_Static_assert(sizeof(sources_reviews_mark) == SOURCES_REVIEWS_MARK_BYTES, "24");
_Static_assert(sizeof(sources_hook_received) == SOURCES_HOOK_RECEIVED_BYTES, "48");
_Static_assert(sizeof(sources_hook_account) == SOURCES_HOOK_ACCOUNT_BYTES, "40");
_Static_assert(sizeof(sources_hook_settings) == SOURCES_HOOK_SETTINGS_BYTES, "16");
_Static_assert(sizeof(sources_hook_seen) == SOURCES_HOOK_SEEN_BYTES, "88"); _Static_assert(sizeof(sources_hook_ended) == SOURCES_HOOK_ENDED_BYTES, "56");
_Static_assert(sizeof(sources_submit_site) == SOURCES_SUBMIT_SITE_BYTES, "40");
_Static_assert(sizeof(sources_submit_settings) == SOURCES_SUBMIT_SETTINGS_BYTES, "144");
_Static_assert(sizeof(sources_submit_seen) == SOURCES_SUBMIT_SEEN_BYTES, "80");
_Static_assert(sizeof(sources_submit_refused) == SOURCES_SUBMIT_REFUSED_BYTES, "40");
_Static_assert(sizeof(sources_submit_answered) == SOURCES_SUBMIT_ANSWERED_BYTES, "40");
typedef struct sources_source_enabled_set { uint8_t channel; uint8_t enabled; uint8_t reserved[6]; } sources_source_enabled_set;
typedef struct sources_setup_viewed {
    uint64_t conn; uint8_t subject[16]; uint32_t person; uint16_t items;
    uint8_t action; uint8_t outcome; uint8_t caller; uint8_t reserved[7];
} sources_setup_viewed;
typedef struct sources_recipient_blob {
    uint8_t thread_key_hash[SOURCES_HASH_BYTES]; uint8_t recipient_mark_hash[SOURCES_HASH_BYTES];
    uint8_t blob_hash[SOURCES_HASH_BYTES]; uint32_t blob_bytes; uint8_t channel; uint8_t reserved[3];
} sources_recipient_blob;
typedef struct sources_send_wanted {
    uint64_t send_seq; uint8_t reply_id[SOURCES_REPLY_ID_BYTES]; uint8_t thread_id[16];
    uint8_t recipient_blob_hash[SOURCES_HASH_BYTES]; uint8_t text_hash[SOURCES_HASH_BYTES];
    uint8_t recipient_mark_hash[SOURCES_HASH_BYTES];
    uint32_t revision; uint32_t text_bytes; uint32_t recipient_blob_bytes; uint32_t approved_by;
    uint8_t channel; uint8_t disclosure; uint8_t reserved[6];
} sources_send_wanted;
typedef struct sources_send_ended {
    uint8_t reply_id[SOURCES_REPLY_ID_BYTES]; uint8_t far_id_hash[SOURCES_HASH_BYTES]; int64_t ended_utc;
    uint16_t http_status; uint8_t outcome; uint8_t reason; uint8_t reserved[4];
} sources_send_ended;
typedef struct sources_send_cancel { uint8_t reply_id[SOURCES_REPLY_ID_BYTES]; uint8_t reason; uint8_t reserved[7]; } sources_send_cancel;
_Static_assert(sizeof(sources_message_window) == SOURCES_MESSAGE_WINDOW_BYTES, "48");
_Static_assert(sizeof(sources_source_enabled_set) == SOURCES_SOURCE_ENABLED_SET_BYTES, "8");
_Static_assert(sizeof(sources_setup_viewed) == SOURCES_SETUP_VIEWED_BYTES, "40");
_Static_assert(sizeof(sources_recipient_blob) == SOURCES_RECIPIENT_BLOB_BYTES, "104");
_Static_assert(sizeof(sources_send_wanted) == SOURCES_SEND_WANTED_BYTES, "160");
_Static_assert(sizeof(sources_send_ended) == SOURCES_SEND_ENDED_BYTES, "64"); _Static_assert(sizeof(sources_send_cancel) == SOURCES_SEND_CANCEL_BYTES, "24");
extern const ev_entry sources_poll_started_entry, sources_poll_ended_entry, sources_offset_advanced_entry, sources_chat_added_entry;
extern const ev_entry sources_chat_removed_entry, sources_settings_set_entry, sources_stopped_entry, sources_rejected_entry;
extern const ev_entry sources_text_span_entry, sources_message_ready_entry, sources_review_seen_entry, sources_reviews_summary_entry;
extern const ev_entry sources_reviews_stopped_entry, sources_reviews_settings_entry, sources_reviews_page_entry, sources_reviews_mark_entry;
extern const ev_entry sources_hook_received_entry, sources_hook_settings_entry, sources_hook_seen_entry, sources_hook_ended_entry;
extern const ev_entry sources_submit_settings_entry, sources_submit_seen_entry, sources_submit_refused_entry, sources_submit_answered_entry;
extern const ev_entry sources_message_window_entry, sources_source_enabled_set_entry, sources_setup_viewed_entry;
extern const ev_entry sources_recipient_blob_entry, sources_send_wanted_entry, sources_send_ended_entry, sources_send_cancel_entry;
extern const declare_tool sources_submit_rows[];
extern const declare_table sources_submit_table;
extern const ev_catalog sources_catalog;
#include "systems/inbox/sources/catalog/sources_catalog_long.h"
#endif
