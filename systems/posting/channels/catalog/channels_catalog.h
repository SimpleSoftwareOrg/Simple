#ifndef SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_CATALOG_H
#define SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_keys.h"
#include "systems/posting/channels/catalog/channels_notices.h"

enum {
    CHANNELS_SCOPE = 2,
    CHANNELS_SWITCH_SET = CHANNELS_SCOPE * EV_SCOPE_KINDS + 0,
    CHANNELS_STARTED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 1,
    CHANNELS_ENDED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 2,
    CHANNELS_CHECK_WANTED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 3,
    CHANNELS_CHECK_RESULT = CHANNELS_SCOPE * EV_SCOPE_KINDS + 4,
    CHANNELS_ALERT = CHANNELS_SCOPE * EV_SCOPE_KINDS + 5,
    CHANNELS_CLOCK_TICK = CHANNELS_SCOPE * EV_SCOPE_KINDS + 6,
    CHANNELS_CLOCK_WAKE = CHANNELS_SCOPE * EV_SCOPE_KINDS + 7,
    CHANNELS_OUTCALL_WANT = CHANNELS_SCOPE * EV_SCOPE_KINDS + 8,
    CHANNELS_OUTCALL_GO = CHANNELS_SCOPE * EV_SCOPE_KINDS + 9,
    CHANNELS_OUTCALL_RESULT = CHANNELS_SCOPE * EV_SCOPE_KINDS + 10,
    CHANNELS_OUTCALL_DONE = CHANNELS_SCOPE * EV_SCOPE_KINDS + 11,
    CHANNELS_OUTCALL_REQUEST = CHANNELS_SCOPE * EV_SCOPE_KINDS + 12,
    CHANNELS_OUTCALL_ANSWERED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 13,
    CHANNELS_WATCH_CONFIG = CHANNELS_SCOPE * EV_SCOPE_KINDS + 14,
    CHANNELS_WATCH_STARTED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 15,
    CHANNELS_CONFIRMED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 16,
    CHANNELS_GONE = CHANNELS_SCOPE * EV_SCOPE_KINDS + 17,
    CHANNELS_REJECTED_AFTER = CHANNELS_SCOPE * EV_SCOPE_KINDS + 18,
    CHANNELS_WATCH_UNTIL_SET = CHANNELS_SCOPE * EV_SCOPE_KINDS + 19,
    CHANNELS_REFUSAL_TEXT = CHANNELS_SCOPE * EV_SCOPE_KINDS + 20,
    CHANNELS_IO_BLOB_STORED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 21,
    CHANNELS_CALL_ASKED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 22,
    CHANNELS_CALL_REPLY = CHANNELS_SCOPE * EV_SCOPE_KINDS + 23,
    CHANNELS_DECLARE_ROW = CHANNELS_SCOPE * EV_SCOPE_KINDS + 24,
    CHANNELS_SETUP_AUDITED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 25,
    CHANNELS_ADDRESS = CHANNELS_SCOPE * EV_SCOPE_KINDS + 26,
    CHANNELS_CAROUSEL_ITEM_READY = CHANNELS_SCOPE * EV_SCOPE_KINDS + 27,
    CHANNELS_QUOTA_READ = CHANNELS_SCOPE * EV_SCOPE_KINDS + 28,
    CHANNELS_QUOTA_FAILED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 29,
    CHANNELS_OUTCALL_REQUEST_HEADERS = CHANNELS_SCOPE * EV_SCOPE_KINDS + 30,
    CHANNELS_OUTCALL_ANSWERED_HEADERS = CHANNELS_SCOPE * EV_SCOPE_KINDS + 31,
    CHANNELS_STORY_REFUSED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 32,
    CHANNELS_KEY_CHANGED = CHANNELS_SCOPE * EV_SCOPE_KINDS + 33,
    CHANNELS_KEY_PAGE = CHANNELS_SCOPE * EV_SCOPE_KINDS + 34
};

enum {
    CHANNELS_ENTRIES = 36,
    CHANNELS_OWN_COUNT = 6,
    CHANNELS_WATCH_COUNT = 6,
    CHANNELS_LIBRARY_COUNT = 5,
    CHANNELS_ID_BYTES = 16,
    CHANNELS_CHANNELS_MAX = 16,
    CHANNELS_SERVICES_MAX = 8,
    CHANNELS_ATTEMPTS_MAX = 100,
    CHANNELS_CHECKS_MAX = 16,
    CHANNELS_GONE_CERTAIN_CHECKS = 3,
    CHANNELS_HTTP_STATUS_MAX = 599,
    CHANNELS_WAIT_MAX_S = 3600,
    CHANNELS_REMOTE_ID_MAX = 128,
    CHANNELS_REFUSAL_TEXT_MAX = 128,
    CHANNELS_CALL_REF_MAX = 31,
    CHANNELS_DONE_REMOTE_ID_MAX = 36,
    CHANNELS_ADDRESS_MAX = 512,
    CHANNELS_WATCH_FIRST_MIN_S = 60,
    CHANNELS_WATCH_FIRST_MAX_S = 86400,
    CHANNELS_WATCH_REPEAT_MIN_S = 300,
    CHANNELS_WATCH_REPEAT_MAX_S = 604800,
    CHANNELS_WATCH_DAYS_MIN = 1,
    CHANNELS_WATCH_DAYS_MAX = 90,
    CHANNELS_CAROUSEL_MIN = 2,
    CHANNELS_CAROUSEL_MAX = 4,
    CHANNELS_CAROUSEL_ID_MAX = 31
};

enum {
    CHANNELS_SWITCH_SET_BYTES = 8,
    CHANNELS_STARTED_BYTES = 32,
    CHANNELS_ENDED_BYTES = 40,
    CHANNELS_CHECK_WANTED_BYTES = 24,
    CHANNELS_CHECK_RESULT_BYTES = 24,
    CHANNELS_ALERT_BYTES = 32,
    CHANNELS_WATCH_CONFIG_BYTES = 16,
    CHANNELS_WATCH_STARTED_BYTES = 32,
    CHANNELS_CONFIRMED_BYTES = 32,
    CHANNELS_GONE_BYTES = 32,
    CHANNELS_REJECTED_AFTER_BYTES = 32,
    CHANNELS_WATCH_UNTIL_SET_BYTES = 32,
    CHANNELS_REFUSAL_TEXT_BYTES = 32,
    CHANNELS_SETUP_AUDITED_BYTES = 56,
    CHANNELS_ADDRESS_BYTES = 24,
    CHANNELS_CAROUSEL_ITEM_READY_BYTES = 24,
    CHANNELS_QUOTA_READ_BYTES = 24,
    CHANNELS_QUOTA_FAILED_BYTES = 16,
    CHANNELS_STORY_REFUSED_BYTES = 24,
    CHANNELS_ADDRESS_CACHE_CAP = 32,
    CHANNELS_ADDRESS_SLOT_BYTES = 536,
    CHANNELS_CALL_ARG_BYTES = OUTCALL_ARG_BYTES,
    CHANNELS_DONE_ARG_BYTES = OUTCALL_DONE_ARG_BYTES
};

enum {
    CHANNELS_SETUP_TOOL_SHOW = 0,
    CHANNELS_SETUP_TOOL_SWITCH = 1,
    CHANNELS_SETUP_TOOL_WATCH = 2,
    CHANNELS_SETUP_TOOLS = 3,
    CHANNELS_SETUP_TOOL_KEYS = 4,
    CHANNELS_SETUP_SETTING_MAX = 15,
    CHANNELS_SETUP_OUTCOME_ALLOWED = 1,
    CHANNELS_SETUP_OUTCOME_REFUSED = 2,
    CHANNELS_SETUP_OUTCOME_NOT_FOUND = 3,
    CHANNELS_SETUP_OUTCOME_INVALID = 4,
    CHANNELS_SETUP_REASON_MAX = 63
};

enum {
    CHANNELS_SLOT_BOT = 1,
    CHANNELS_SLOT_BROADCAST = 2,
    CHANNELS_SLOT_BUSINESS = 3,
    CHANNELS_SLOT_SOCIAL_FEED = 4,
    CHANNELS_SLOT_PHOTO_NET = 5,
    CHANNELS_SLOT_MANUAL = 6,
    CHANNELS_SLOT_DESK = 7
};

enum {
    CHANNELS_SERVICE_NONE = 0,
    CHANNELS_SERVICE_BOT = 1,
    CHANNELS_SERVICE_BROADCAST = 2,
    CHANNELS_SERVICE_BUSINESS = 3,
    CHANNELS_SERVICE_SOCIAL_FEED = 4,
    CHANNELS_SERVICE_PHOTO_NET = 5
};

enum {
    CHANNELS_OP_NONE = 0,
    CHANNELS_OP_SEND = 1,
    CHANNELS_OP_EDIT = 2,
    CHANNELS_OP_DELETE = 3,
    CHANNELS_OP_CHECK = 4,
    CHANNELS_OP_TOKEN_REFRESH = 5,
    CHANNELS_OP_PUBLISH_STEP = 6,
    CHANNELS_OP_MAX = 6
};

enum {
    CHANNELS_STEP_SINGLE = 0,
    CHANNELS_STEP_CONTAINER = 1,
    CHANNELS_STEP_PUBLISH = 2,
    CHANNELS_STEP_MAX = 2
};

enum {
    CHANNELS_RESULT_LIVE = 1,
    CHANNELS_RESULT_RETRY = 2,
    CHANNELS_RESULT_RATE_LIMITED = 3,
    CHANNELS_RESULT_QUEUE_BUSY = 4,
    CHANNELS_RESULT_CONTENT_REFUSED = 5,
    CHANNELS_RESULT_AUTH_REFUSED = 6,
    CHANNELS_RESULT_UNKNOWN = 7,
    CHANNELS_RESULT_CONTAINER_READY = 8,
    CHANNELS_RESULT_REFRESHED = 9,
    CHANNELS_RESULT_MAX = 9,
    CHANNELS_REFUSED_NOT_FREE = 1
};

enum {
    CHANNELS_UNKNOWN_NONE = 0,
    CHANNELS_UNKNOWN_RESTART = 1,
    CHANNELS_UNKNOWN_LOST = 2,
    CHANNELS_UNKNOWN_TIMEOUT = 3,
    CHANNELS_UNKNOWN_BAD_ANSWER = 4,
    CHANNELS_UNKNOWN_LEASE_EXPIRED = 5,
    CHANNELS_UNKNOWN_MAX = 5
};

enum {
    CHANNELS_CHECK_NONE = 0,
    CHANNELS_CHECK_PRESENT = 1,
    CHANNELS_CHECK_ABSENT = 2,
    CHANNELS_CHECK_UNSURE = 3,
    CHANNELS_CHECK_REJECTED_AFTER = 4,
    CHANNELS_CHECK_MAX = 4
};

enum {
    CHANNELS_ALERT_AUTH_EXPIRED = 1,
    CHANNELS_ALERT_NOT_CONFIGURED = 2,
    CHANNELS_ALERT_REPEATED_FAILURE = 3,
    CHANNELS_ALERT_UNKNOWN_GAVE_UP = 4,
    CHANNELS_ALERT_POST_GONE = 5,
    CHANNELS_ALERT_REJECTED_AFTER = 6,
    CHANNELS_ALERT_LOOK_FAILED = 7,
    CHANNELS_ALERT_NOT_SEEN = 8,
    CHANNELS_ALERT_MAX = 8
};

enum {
    CHANNELS_DONE_FLAG_EXCHANGED = 1,
    CHANNELS_DONE_FLAG_NOT_SENT = 2,
    CHANNELS_DONE_FLAG_CAPTURED = 4,
    CHANNELS_DONE_FLAG_REFRESH = 8,
    CHANNELS_DONE_FLAG_TWO_FIT = 16,
    CHANNELS_DONE_FLAG_LIST_GOES_ON = 32,
    CHANNELS_DONE_FLAGS_ALL = 63
};

enum {
    CHANNELS_DOUBT_NONE = 0,
    CHANNELS_DOUBT_TWO_FIT = '2',
    CHANNELS_DOUBT_LIST_GOES_ON = '+'
};

enum {
    CHANNELS_REFUSE_NONE = 0,
    CHANNELS_REFUSE_UNSUPPORTED_OP = 1,
    CHANNELS_REFUSE_CONTENT_MISSING = 2,
    CHANNELS_REFUSE_OVER_LIMIT = 3,
    CHANNELS_REFUSE_BAD_ROUTE = 4,
    CHANNELS_REFUSE_STORY_NO_IMAGE = 5,
    CHANNELS_REFUSE_STORY_MANY_IMAGES = 6,
    CHANNELS_REFUSE_MAX = 6
};

typedef struct channels_switch_set {
    uint32_t person;
    uint8_t channel;
    uint8_t enabled;
    uint8_t reserved[2];
} channels_switch_set;

typedef struct channels_started {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t call;
    uint16_t operation;
    uint16_t attempt;
    uint8_t channel;
    uint8_t service;
    uint8_t step;
    uint8_t reserved[5];
} channels_started;

typedef struct channels_ended {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t call;
    uint32_t wait_s;
    uint16_t operation;
    uint16_t attempt;
    uint16_t http_status;
    uint16_t remote_id_bytes;
    uint8_t channel;
    uint8_t result;
    uint8_t outcall_outcome;
    uint8_t reason;
    uint8_t step;
    uint8_t retryable;
    uint8_t reserved[2];
} channels_ended;

typedef struct channels_check_wanted {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t wait_s;
    uint8_t channel;
    uint8_t step;
    uint8_t check_number;
    uint8_t reason;
} channels_check_wanted;

typedef struct channels_check_result {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint16_t remote_id_bytes;
    uint8_t channel;
    uint8_t step;
    uint8_t check_number;
    uint8_t verdict;
    uint8_t reserved[2];
} channels_check_result;

typedef struct channels_alert {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t failure_count;
    uint16_t http_status;
    uint8_t channel;
    uint8_t reason;
    uint8_t stopped;
    uint8_t reserved[7];
} channels_alert;

typedef struct channels_watch_config {
    uint32_t person;
    uint32_t first_delay_s;
    uint32_t repeat_s;
    uint16_t watch_days;
    uint8_t reserved[2];
} channels_watch_config;

typedef struct channels_watch_started {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t call;
    uint16_t operation;
    uint8_t channel;
    uint8_t service;
    uint8_t step;
    uint8_t reserved[7];
} channels_watch_started;

typedef struct channels_confirmed {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    int64_t confirmed_utc;
    uint16_t remote_id_bytes;
    uint8_t channel;
    uint8_t step;
    uint8_t reserved[4];
} channels_confirmed;

typedef struct channels_gone {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    int64_t gone_utc;
    uint8_t channel;
    uint8_t step;
    uint8_t absent_count;
    uint8_t reserved[5];
} channels_gone;

typedef struct channels_rejected_after {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    int64_t rejected_utc;
    uint32_t error_code;
    uint16_t remote_id_bytes;
    uint8_t channel;
    uint8_t step;
} channels_rejected_after;

typedef struct channels_watch_until_set {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    int64_t until_utc;
    uint8_t channel;
    uint8_t reserved[7];
} channels_watch_until_set;

typedef struct channels_refusal_text {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint64_t go_seq;
    uint32_t call;
    uint16_t http_status;
    uint8_t channel;
    uint8_t text_bytes;
} channels_refusal_text;

typedef struct channels_setup_audited {
    uint8_t value_hash[32];
    uint64_t call_conn;
    uint32_t person;
    uint16_t action;
    uint8_t caller;
    uint8_t setting_kind;
    uint8_t outcome;
    uint8_t reason;
    uint8_t reserved[6];
} channels_setup_audited;

typedef struct channels_address {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t reserved[5];
} channels_address;

typedef struct channels_carousel_item_ready {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint8_t channel;
    uint8_t slot;
    uint16_t container_id_bytes;
    uint8_t total;
    uint8_t reserved[3];
} channels_carousel_item_ready;

typedef struct channels_quota_read {
    uint32_t used;
    uint32_t total;
    int64_t read_utc;
    uint8_t channel;
    uint8_t reserved[7];
} channels_quota_read;

typedef struct channels_quota_failed {
    uint8_t channel;
    uint8_t result;
    uint8_t reserved[2];
    uint32_t wait_s;
    uint8_t outcall_outcome;
    uint8_t reserved_tail[7];
} channels_quota_failed;

typedef struct channels_story_refused {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved[6];
} channels_story_refused;

typedef struct channels_address_slot {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t used;
    uint8_t reserved[4];
    unsigned char url[CHANNELS_ADDRESS_MAX];
} channels_address_slot;

typedef struct channels_address_cache {
    channels_address_slot slots[32];
    uint32_t head;
} channels_address_cache;

typedef struct channels_address_slice {
    const unsigned char *url;
    uint16_t bytes;
    uint8_t found;
    uint8_t reserved[5];
} channels_address_slice;

typedef struct channels_call_arg {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint32_t revision;
    uint16_t attempt;
    uint8_t channel;
    uint8_t step;
    uint8_t ref_bytes;
    char ref[CHANNELS_CALL_REF_MAX];
} channels_call_arg;

typedef struct channels_done_arg {
    uint32_t expires_in_s;
    uint32_t error_code;
    uint8_t flags;
    uint8_t check_verdict;
    uint8_t remote_id_bytes;
    uint8_t reserved;
    char remote_id[CHANNELS_DONE_REMOTE_ID_MAX];
} channels_done_arg;

_Static_assert(sizeof(channels_switch_set) == CHANNELS_SWITCH_SET_BYTES, "channels.switch_set is 8 bytes");
_Static_assert(sizeof(channels_started) == CHANNELS_STARTED_BYTES, "channels.started is 32 bytes");
_Static_assert(sizeof(channels_ended) == CHANNELS_ENDED_BYTES, "channels.ended is 40 bytes");
_Static_assert(sizeof(channels_check_wanted) == CHANNELS_CHECK_WANTED_BYTES, "channels.check_wanted is 24 bytes");
_Static_assert(sizeof(channels_check_result) == CHANNELS_CHECK_RESULT_BYTES, "channels.check_result is 24 bytes");
_Static_assert(sizeof(channels_alert) == CHANNELS_ALERT_BYTES, "channels.alert is 32 bytes");
_Static_assert(sizeof(channels_watch_config) == CHANNELS_WATCH_CONFIG_BYTES, "channels.watch_config is 16 bytes");
_Static_assert(sizeof(channels_watch_started) == CHANNELS_WATCH_STARTED_BYTES, "channels.watch_started is 32 bytes");
_Static_assert(sizeof(channels_confirmed) == CHANNELS_CONFIRMED_BYTES, "channels.confirmed is 32 bytes");
_Static_assert(sizeof(channels_gone) == CHANNELS_GONE_BYTES, "channels.gone is 32 bytes");
_Static_assert(sizeof(channels_rejected_after) == CHANNELS_REJECTED_AFTER_BYTES,
               "channels.rejected_after is 32 bytes");
_Static_assert(sizeof(channels_watch_until_set) == CHANNELS_WATCH_UNTIL_SET_BYTES,
               "channels.watch_until_set is 32 bytes");
_Static_assert(sizeof(channels_refusal_text) == CHANNELS_REFUSAL_TEXT_BYTES,
               "channels.refusal_text is 32 bytes");
_Static_assert(sizeof(channels_setup_audited) == CHANNELS_SETUP_AUDITED_BYTES,
               "channels.setup_audited is 56 bytes");
_Static_assert(sizeof(channels_address) == CHANNELS_ADDRESS_BYTES, "channels.address is 24 bytes");
_Static_assert(sizeof(channels_carousel_item_ready) == CHANNELS_CAROUSEL_ITEM_READY_BYTES,
               "a carousel item ready event is 24 bytes");
_Static_assert(sizeof(channels_quota_read) == CHANNELS_QUOTA_READ_BYTES, "a quota read event is 24 bytes");
_Static_assert(sizeof(channels_quota_failed) == CHANNELS_QUOTA_FAILED_BYTES, "a quota failed event is 16 bytes");
_Static_assert(sizeof(channels_story_refused) == CHANNELS_STORY_REFUSED_BYTES, "a story refused event is 24 bytes");
_Static_assert(sizeof(channels_address_slot) == CHANNELS_ADDRESS_SLOT_BYTES, "an address slot is 536 bytes");
_Static_assert(sizeof(channels_call_arg) == CHANNELS_CALL_ARG_BYTES, "channels_call_arg is 56 bytes");
_Static_assert(sizeof(channels_done_arg) == CHANNELS_DONE_ARG_BYTES, "channels_done_arg is 48 bytes");

extern const ev_entry channels_switch_set_entry;
extern const ev_entry channels_started_entry;
extern const ev_entry channels_ended_entry;
extern const ev_entry channels_check_wanted_entry;
extern const ev_entry channels_check_result_entry;
extern const ev_entry channels_alert_entry;
extern const ev_entry channels_watch_config_entry;
extern const ev_entry channels_watch_started_entry;
extern const ev_entry channels_confirmed_entry;
extern const ev_entry channels_gone_entry;
extern const ev_entry channels_rejected_after_entry;
extern const ev_entry channels_watch_until_set_entry;
extern const ev_entry channels_refusal_text_entry;
extern const ev_entry channels_setup_audited_entry;
extern const ev_entry channels_address_entry;
extern const ev_entry channels_carousel_item_ready_entry;
extern const ev_entry channels_quota_read_entry;
extern const ev_entry channels_quota_failed_entry;
extern const ev_entry channels_story_refused_entry;
extern const ev_catalog channels_catalog;

uint8_t channels_service_of_slot(uint8_t channel_slot);
uint8_t channels_sanitize_refusal(const char *src, size_t len, char out[CHANNELS_REFUSAL_TEXT_MAX]);
bool channels_address_valid(const void *src, size_t len);
void channels_address_cache_put(channels_address_cache *cache, const channels_address *event, const void *url,
                                size_t len);
channels_address_slice channels_address_cache_get(const channels_address_cache *cache,
                                                  const uint8_t pub_id[CHANNELS_ID_BYTES], uint8_t channel);

#endif
