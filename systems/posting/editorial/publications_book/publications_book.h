#ifndef SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_BOOK_PUBLICATIONS_BOOK_H
#define SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_BOOK_PUBLICATIONS_BOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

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
    PUBLICATIONS_NO_SLOT = 0xFFFF,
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

typedef struct publications_address_slot {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t used;
    uint8_t reserved[4];
    unsigned char url[EDITORIAL_URL_MAX];
} publications_address_slot;

typedef struct publications_address_cache {
    publications_address_slot slots[PUBLICATIONS_ADDRESS_CAP];
    uint32_t head;
} publications_address_cache;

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
    publications_address_cache address_cache;
    uint32_t pending_count;
    uint32_t wake_s;
} publications_book;

_Static_assert(sizeof(publications_record) == PUBLICATIONS_RECORD_BYTES, "a publication record is 128 bytes");
_Static_assert(sizeof(publications_channel) == PUBLICATIONS_CHANNEL_BYTES, "a channel slot is 8 bytes");
_Static_assert(sizeof(publications_refusal) == 152, "a refusal slot is 152 bytes");
_Static_assert(sizeof(publications_job_link) == 40, "a job link slot is 40 bytes");
_Static_assert(sizeof(publications_pending) == 64, "a pending slot is 64 bytes");
_Static_assert(sizeof(publications_address_slot) == PUBLICATIONS_ADDRESS_BYTES, "an address slot is 536 bytes");
_Static_assert(sizeof(publications_book) == PUBLICATIONS_BOOK_BYTES, "the publications book size is pinned");
_Static_assert(PUBLICATIONS_INDEX_SLOTS >= 2 * PUBLICATIONS_CAP, "the index stays at most half full");
_Static_assert((PUBLICATIONS_INDEX_SLOTS & (PUBLICATIONS_INDEX_SLOTS - 1)) == 0, "the index size is a power of two");
_Static_assert(PUBLICATIONS_CAP <= UINT16_MAX, "a publication slot fits an index entry");
_Static_assert(EDITORIAL_ERROR_MAX == EDITORIAL_NOTE_MAX, "error and note share the text buffer cap");

__attribute__((warn_unused_result)) uint32_t publications_safe_count(const publications_book *book);
__attribute__((warn_unused_result)) bool publications_slot_valid(const publications_book *book, size_t slot);
__attribute__((warn_unused_result)) uint32_t publications_find_slot(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t publications_count(const publications_book *book);
__attribute__((warn_unused_result)) uint32_t publications_free(const publications_book *book);
__attribute__((warn_unused_result)) const publications_record *publications_by_id(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const publications_record *publications_at(const publications_book *book, size_t index);
__attribute__((warn_unused_result)) uint32_t publications_next_of(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t from);
__attribute__((warn_unused_result)) core_str_t publications_remote_id(const publications_book *book, const publications_record *record);
__attribute__((warn_unused_result)) core_str_t publications_url(const publications_book *book, const publications_record *record);
__attribute__((warn_unused_result)) core_str_t publications_text(const publications_book *book, const publications_record *record);
__attribute__((warn_unused_result)) size_t publications_by_post(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                publications_channel_view *out, size_t cap);
__attribute__((warn_unused_result)) size_t publications_latest_by_post(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                       publications_channel_view *out, size_t cap);
__attribute__((warn_unused_result)) bool publications_next_view(const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                publications_channel_view *item);
__attribute__((warn_unused_result)) bool publications_typed_by(const publications_book *book, const publications_record *record, uint8_t actor,
                                                               core_str_t number);
__attribute__((warn_unused_result)) size_t publications_waiting_person(const publications_book *book, const publications_record **out, size_t cap);
__attribute__((warn_unused_result)) size_t publications_unknown_list(const publications_book *book, publications_unknown_view *out, size_t cap);
__attribute__((warn_unused_result)) const publications_channel *publications_channel_of(const publications_book *book, uint8_t channel);
__attribute__((warn_unused_result)) uint8_t publications_outcome_class(const publications_book *book, uint8_t channel);

#endif
