#ifndef SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_PUBLICATIONS_H
#define SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_PUBLICATIONS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

enum {
    PUBLICATIONS_CAP = 4096,
    PUBLICATIONS_INDEX_SLOTS = 8192,
    PUBLICATIONS_KEY_INPUT_BYTES = EDITORIAL_ID_BYTES + 4 + 1,
    PUBLICATIONS_RECORD_BYTES = 120,
    PUBLICATIONS_CHANNEL_BYTES = 8,
    PUBLICATIONS_REFUSALS_CAP = 16,
    PUBLICATIONS_JOB_LINKS_CAP = 64,
    PUBLICATIONS_PENDING_CAP = 32,
    PUBLICATIONS_ADDRESS_CAP = 32,
    PUBLICATIONS_REFUSAL_TEXT_MAX = 128,
    PUBLICATIONS_ADDRESS_BYTES = 536,
    PUBLICATIONS_BOOK_BYTES = 5271336,
    PUBLICATIONS_NO_CLASS = 0xFF
};

typedef enum publications_reason {
    PUB_REASON_OK = 0,
    PUB_REASON_BAD_ARG = 1,
    PUB_REASON_BAD_ACTOR = 2,
    PUB_REASON_WORKER_FORBIDDEN = 3,
    PUB_REASON_BAD_TRANSITION = 4,
    PUB_REASON_UNKNOWN_LOCKED = 5,
    PUB_REASON_LIVE_TERMINAL = 6,
    PUB_REASON_NOT_RETRYABLE = 7,
    PUB_REASON_NOT_CONFIRMED = 8,
    PUB_REASON_MANUAL_MODE = 9,
    PUB_REASON_NOT_MANUAL = 10,
    PUB_REASON_BAD_CHANNEL = 11,
    PUB_REASON_CHANNEL_MISMATCH = 12,
    PUB_REASON_BAD_KEY = 13,
    PUB_REASON_NOT_FOUND = 14,
    PUB_REASON_FULL = 15,
    PUB_REASON_BAD_FIELD = 16,
    PUB_REASON_TOO_LONG = 17,
    PUB_REASON_DUPLICATE = 18,
    PUB_REASON_BAD_MODE = 19,
    PUB_REASON_BAD_ATTEMPT = 20,
    PUB_REASON_BAD_POST = 21,
    PUB_REASON_BAD_REVISION = 22,
    PUB_REASON_COUNT = 23
} publications_reason;

typedef struct publications_record {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc;
    int64_t deadline_utc;
    int64_t live_utc;
    int64_t next_check_utc;
    uint64_t call_seq;
    int64_t created_us;
    int64_t changed_us;
    uint32_t revision;
    uint32_t call;
    uint32_t person;
    uint16_t attempt;
    uint16_t http_status;
    uint16_t remote_id_bytes;
    uint16_t url_bytes;
    uint16_t text_bytes;
    uint8_t state;
    uint8_t channel;
    uint8_t mode;
    uint8_t actor;
    uint8_t confirmed;
    uint8_t outcome;
    uint8_t retryable;
    uint8_t reason;
    uint8_t checks_done;
    uint8_t reserved[1];
} publications_record;

typedef struct publications_channel {
    uint8_t channel;
    uint8_t mode;
    uint8_t outcome_class;
    uint8_t enabled;
    uint8_t has_desc;
    uint8_t reserved[3];
} publications_channel;

typedef struct publications_refusal {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint32_t call;
    uint8_t channel;
    uint8_t text_bytes;
    uint8_t used;
    uint8_t reserved;
    char text[PUBLICATIONS_REFUSAL_TEXT_MAX];
} publications_refusal;

typedef struct publications_job_link {
    uint8_t job_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t channel;
    uint8_t used;
    uint8_t reserved[6];
} publications_job_link;

typedef struct publications_pending {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    int64_t time_utc;
    int64_t deadline_utc;
    uint64_t call_seq;
    uint32_t call;
    uint32_t person;
    uint16_t attempt;
    uint16_t http_status;
    uint16_t tail_len;
    uint8_t op_kind;
    uint8_t channel;
    uint8_t outcome;
    uint8_t reason;
    uint8_t retryable;
    uint8_t confirmed;
    uint8_t actor;
    uint8_t used;
    uint16_t url_bytes;
    char tail[EDITORIAL_LIVE_TAIL_MAX];
} publications_pending;

typedef struct publications_book {
    publications_record records[PUBLICATIONS_CAP];
    uint16_t index[PUBLICATIONS_INDEX_SLOTS];
    char remote_ids[PUBLICATIONS_CAP][EDITORIAL_REMOTE_ID_MAX];
    char urls[PUBLICATIONS_CAP][EDITORIAL_URL_MAX];
    char texts[PUBLICATIONS_CAP][EDITORIAL_ERROR_MAX];
    publications_channel channels[EDITORIAL_CHANNELS_MAX];
    uint32_t count;
    uint32_t n_rejected;
    uint32_t n_ignored;
    uint32_t reserved;
    publications_refusal refusals[PUBLICATIONS_REFUSALS_CAP];
    publications_job_link jobs[PUBLICATIONS_JOB_LINKS_CAP];
    uint32_t refusal_head;
    uint32_t job_head;
    publications_pending pending[PUBLICATIONS_PENDING_CAP];
    channels_address_cache address_cache;
    uint32_t pending_count;
    uint32_t wake_s;
} publications_book;

typedef struct publications_state {
    publications_book book;
} publications_state;

typedef struct publications_move {
    int64_t time_us;
    uint8_t actor;
    uint8_t reserved[7];
} publications_move;

typedef struct publications_transition {
    uint8_t from_state;
    uint8_t to_state;
    uint8_t actor;
    uint8_t mode;
    uint8_t retryable;
    uint8_t confirmed;
    uint8_t reason;
    uint8_t reserved[1];
} publications_transition;

typedef struct publications_live_input {
    const editorial_pub_live *event;
    ev_bytes remote_id;
    ev_bytes url;
} publications_live_input;

typedef struct publications_failed_input {
    const editorial_pub_failed *event;
    ev_bytes error;
} publications_failed_input;

typedef struct publications_wait_input {
    const editorial_pub_waits_person *event;
    ev_bytes note;
} publications_wait_input;

typedef struct publications_channel_view {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    core_str_t remote_id;
    core_str_t url;
    uint32_t revision;
    uint8_t channel;
    uint8_t state;
    uint8_t confirmed;
    uint8_t reserved;
} publications_channel_view;

typedef struct publications_unknown_view {
    const publications_record *record;
    int64_t next_check_utc;
    uint8_t checks_done;
    uint8_t reason;
    uint8_t channel;
    uint8_t reserved[5];
} publications_unknown_view;

typedef struct publications_emitted {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char payload[EDITORIAL_PUB_LIVE_BYTES + EDITORIAL_LIVE_TAIL_MAX];
} publications_emitted;

typedef struct publications_desk_scratch {
    publications_emitted emitted;
    posting_desk_json_result desk_result;
    posting_desk_json_ticket tickets[POSTING_DESK_JSON_TICKETS_MAX];
    char work[POSTING_DESK_JSON_TEXT_MAX];
    char note[POSTING_DESK_JSON_NOTE_MAX];
} publications_desk_scratch;

_Static_assert(sizeof(publications_record) == PUBLICATIONS_RECORD_BYTES, "a publication record is 120 bytes");
_Static_assert(sizeof(publications_channel) == PUBLICATIONS_CHANNEL_BYTES, "a channel slot is 8 bytes");
_Static_assert(sizeof(publications_refusal) == 152, "a refusal slot is 152 bytes");
_Static_assert(sizeof(publications_job_link) == 40, "a job link slot is 40 bytes");
_Static_assert(sizeof(publications_pending) == 704, "a pending slot is 704 bytes");
_Static_assert(sizeof(publications_book) == PUBLICATIONS_BOOK_BYTES, "the publications book size is pinned");
_Static_assert(sizeof(publications_state) == PUBLICATIONS_BOOK_BYTES, "the module state is the book");
_Static_assert(PUBLICATIONS_BOOK_BYTES <= EV_MAX_STATE_BYTES, "the state fits the runtime cap");
_Static_assert(PUBLICATIONS_INDEX_SLOTS >= 2 * PUBLICATIONS_CAP, "the index stays at most half full");
_Static_assert((PUBLICATIONS_INDEX_SLOTS & (PUBLICATIONS_INDEX_SLOTS - 1)) == 0, "the index size is a power of two");
_Static_assert(PUBLICATIONS_CAP <= UINT16_MAX, "a publication slot fits an index entry");
_Static_assert(EDITORIAL_ERROR_MAX == EDITORIAL_NOTE_MAX, "error and note share the text buffer cap");

extern const ev_module publications_module;

bool publications_key(const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision, uint8_t channel,
                      uint8_t out_key[EDITORIAL_ID_BYTES]);
const char *publications_reason_text(publications_reason reason);
uint8_t publications_catalog_reason(publications_reason reason);
publications_reason publications_check_transition(const publications_transition *move);

publications_reason publications_apply_due(const publications_book *book, const publications_move *move,
                                           const editorial_pub_due *event, publications_emitted *out);
publications_reason publications_apply_in_flight(const publications_book *book, const publications_move *move,
                                                 const editorial_pub_in_flight *event, publications_emitted *out);
publications_reason publications_apply_live(const publications_book *book, const publications_move *move,
                                            const publications_live_input *input, publications_emitted *out);
publications_reason publications_apply_failed(const publications_book *book, const publications_move *move,
                                              const publications_failed_input *input, publications_emitted *out);
publications_reason publications_apply_unknown(const publications_book *book, const publications_move *move,
                                               const editorial_pub_unknown *event, publications_emitted *out);
publications_reason publications_apply_waits_person(const publications_book *book, const publications_move *move,
                                                    const publications_wait_input *input, publications_emitted *out);

uint32_t publications_count(const publications_book *book);
uint32_t publications_free(const publications_book *book);
const publications_record *publications_by_id(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
const publications_record *publications_at(const publications_book *book, size_t index);
core_str_t publications_remote_id(const publications_book *book, const publications_record *record);
core_str_t publications_url(const publications_book *book, const publications_record *record);
core_str_t publications_text(const publications_book *book, const publications_record *record);
size_t publications_by_post(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES],
                            publications_channel_view *out, size_t cap);
size_t publications_waiting_person(const publications_book *book, const publications_record **out, size_t cap);
size_t publications_unknown_list(const publications_book *book, publications_unknown_view *out, size_t cap);
const publications_channel *publications_channel_of(const publications_book *book, uint8_t channel);
uint8_t publications_outcome_class(const publications_book *book, uint8_t channel);

typedef struct publications_desk_sources {
    const posts_state *posts;
    const drafting_state *drafting;
    const rules_state *rules;
    char *work;
    size_t work_cap;
    posting_desk_json_ticket *tickets;
} publications_desk_sources;

bool publications_check_desk_post(const publications_desk_sources *sources, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                  posting_desk_json_result *out_result, uint8_t *out_images);

#endif
