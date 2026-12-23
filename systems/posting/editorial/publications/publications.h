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
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/shared/posting_pub_rules/posting_pub_rules.h"

enum {
    PUBLICATIONS_CAP = 4096,
    PUBLICATIONS_INDEX_SLOTS = 8192,
    PUBLICATIONS_KEY_INPUT_BYTES = EDITORIAL_ID_BYTES + 4 + 1,
    PUBLICATIONS_RECORD_BYTES = 128,
    PUBLICATIONS_CHANNEL_BYTES = 8,
    PUBLICATIONS_REFUSALS_CAP = 16,
    PUBLICATIONS_JOB_LINKS_CAP = 64,
    PUBLICATIONS_PENDING_KINDS = 5,
    PUBLICATIONS_PENDING_CAP = PUBLICATIONS_CAP * PUBLICATIONS_PENDING_KINDS,
    PUBLICATIONS_ADDRESS_CAP = 32,
    PUBLICATIONS_REFUSAL_TEXT_MAX = 128,
    PUBLICATIONS_ADDRESS_BYTES = 536,
    PUBLICATIONS_BOOK_BYTES = 9213736,
    PUBLICATIONS_NO_CLASS = 0xFF,
    PUBLICATIONS_OFFERS_MAX = 16,
    PUBLICATIONS_OFFER_NONE = 0,
    PUBLICATIONS_OFFER_TAKEN = 1,
    PUBLICATIONS_OFFER_AGAIN = 2
};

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
    uint32_t offers;
    publications_refusal refusals[PUBLICATIONS_REFUSALS_CAP];
    publications_job_link jobs[PUBLICATIONS_JOB_LINKS_CAP];
    uint32_t refusal_head;
    uint32_t job_head;
    publications_pending pending[PUBLICATIONS_PENDING_CAP];
    char ends[PUBLICATIONS_CAP][EDITORIAL_LIVE_TAIL_MAX];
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

typedef struct publications_desk_scratch {
    publications_emitted emitted;
    posting_desk_json_result desk_result;
    posting_desk_json_ticket tickets[POSTING_DESK_JSON_TICKETS_MAX];
    char work[POSTING_DESK_JSON_TEXT_MAX];
    char note[POSTING_DESK_JSON_NOTE_MAX];
} publications_desk_scratch;

_Static_assert(sizeof(publications_record) == PUBLICATIONS_RECORD_BYTES, "a publication record is 128 bytes");
_Static_assert(sizeof(publications_channel) == PUBLICATIONS_CHANNEL_BYTES, "a channel slot is 8 bytes");
_Static_assert(sizeof(publications_refusal) == 152, "a refusal slot is 152 bytes");
_Static_assert(sizeof(publications_job_link) == 40, "a job link slot is 40 bytes");
_Static_assert(sizeof(publications_pending) == 64, "a pending slot is 64 bytes");
_Static_assert(sizeof(publications_book) == PUBLICATIONS_BOOK_BYTES, "the publications book size is pinned");
_Static_assert(sizeof(publications_state) == PUBLICATIONS_BOOK_BYTES, "the module state is the book");
_Static_assert(PUBLICATIONS_BOOK_BYTES <= EV_MAX_STATE_BYTES, "the state fits the runtime cap");
_Static_assert(PUBLICATIONS_INDEX_SLOTS >= 2 * PUBLICATIONS_CAP, "the index stays at most half full");
_Static_assert((PUBLICATIONS_INDEX_SLOTS & (PUBLICATIONS_INDEX_SLOTS - 1)) == 0, "the index size is a power of two");
_Static_assert(PUBLICATIONS_CAP <= UINT16_MAX, "a publication slot fits an index entry");
_Static_assert(EDITORIAL_ERROR_MAX == EDITORIAL_NOTE_MAX, "error and note share the text buffer cap");

extern const ev_module publications_module;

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
bool publications_typed_by(const publications_book *book, const publications_record *record, uint8_t actor, core_str_t number);
bool publications_first_found(const publications_book *book, const publications_record *record, uint8_t actor, core_str_t number);
bool publications_unclear(const publications_record *record);
bool publications_is_held_change(const publications_book *book, const posts_entry *entry);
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
