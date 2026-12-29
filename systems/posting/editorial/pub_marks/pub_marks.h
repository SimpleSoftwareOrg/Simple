#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_MARKS_PUB_MARKS_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_MARKS_PUB_MARKS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    PUB_MARKS_CAP = 4096,
    PUB_MARKS_INDEX_SLOTS = 8192,
    PUB_MARKS_RECORD_BYTES = 40,
    PUB_MARKS_STATE_BYTES = 180232,
    PUB_MARKS_NO_SLOT = 0xFFFF
};

typedef struct pub_marks_record {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    int64_t gone_utc;
    int64_t seen_utc;
    uint32_t seen_by;
    uint8_t channel;
    uint8_t used;
    uint8_t is_certain;
    uint8_t seen_live;
} pub_marks_record;

typedef struct pub_marks_state {
    pub_marks_record records[PUB_MARKS_CAP];
    uint16_t index[PUB_MARKS_INDEX_SLOTS];
    uint32_t count;
    uint32_t ignored;
} pub_marks_state;

_Static_assert(sizeof(pub_marks_record) == PUB_MARKS_RECORD_BYTES, "a publication gone mark is 40 bytes");
_Static_assert(sizeof(pub_marks_state) == PUB_MARKS_STATE_BYTES, "the publication gone book is 180232 bytes");
_Static_assert(PUB_MARKS_STATE_BYTES <= EV_MAX_STATE_BYTES, "the gone marks fit the runtime cap");
_Static_assert(PUB_MARKS_INDEX_SLOTS >= 2 * PUB_MARKS_CAP, "the index stays at most half full");
_Static_assert((PUB_MARKS_INDEX_SLOTS & (PUB_MARKS_INDEX_SLOTS - 1)) == 0, "the index size is a power of two");
_Static_assert(PUB_MARKS_CAP <= UINT16_MAX, "a gone mark slot fits an index entry");

extern const ev_module pub_marks_module;

void pub_marks_init(pub_marks_state *state);
__attribute__((warn_unused_result)) bool pub_marks_fold(pub_marks_state *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) uint32_t pub_marks_count(const pub_marks_state *state);
__attribute__((warn_unused_result)) uint32_t pub_marks_ignored(const pub_marks_state *state);
__attribute__((warn_unused_result)) const pub_marks_record *pub_marks_at(const pub_marks_state *state, size_t index);
__attribute__((warn_unused_result)) const pub_marks_record *pub_marks_find(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                           uint8_t channel);
__attribute__((warn_unused_result)) const pub_marks_record *pub_marks_seen(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                           uint8_t channel);
__attribute__((warn_unused_result)) bool pub_marks_service_has_no(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) bool pub_marks_gone_utc(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel,
                                                            int64_t *out_utc);

typedef struct pub_marks_books {
    const pub_marks_state *marks;
    const pub_follow_state *follow;
    const publications_book *pubs;
} pub_marks_books;

__attribute__((warn_unused_result)) bool pub_marks_is_typed(const pub_marks_books *books, const publications_record *record);
__attribute__((warn_unused_result)) bool pub_marks_was_not_found(const pub_marks_books *books, const publications_record *record);
__attribute__((warn_unused_result)) bool pub_marks_pub_service_has_no(const pub_marks_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                      uint8_t channel);
__attribute__((warn_unused_result)) bool pub_marks_message_is_there(const pub_marks_books *books, const publications_record *record);
__attribute__((warn_unused_result)) const char *pub_marks_left_words(const pub_marks_books *books, const publications_record *record);
typedef enum pub_marks_word_kind {
    PUB_MARKS_WORD_STORED = 0,
    PUB_MARKS_WORD_WITHDRAWN = 1,
    PUB_MARKS_WORD_GONE_CHANNEL = 2,
    PUB_MARKS_WORD_GONE_SERVICE = 3,
    PUB_MARKS_WORD_TYPED_UNSEEN = 4
} pub_marks_word_kind;

__attribute__((warn_unused_result)) uint8_t pub_marks_pub_word_kind(const pub_marks_books *books, const publications_channel_view *item);
__attribute__((warn_unused_result)) uint8_t pub_marks_gone_word_kind(const pub_marks_books *books, const publications_record *record);
__attribute__((warn_unused_result)) uint8_t pub_marks_missing_kind(const pub_marks_books *books, const publications_record *record);
__attribute__((warn_unused_result)) const char *pub_marks_pub_word(const pub_marks_books *books, const publications_channel_view *item);
__attribute__((warn_unused_result)) bool pub_marks_put_gone(posting_view_buf *buf, const pub_marks_books *books, const posting_content_state *content,
                                                            const publications_record *rec);
__attribute__((warn_unused_result)) bool pub_marks_put_seen(posting_view_buf *buf, const pub_marks_state *marks, const posting_content_state *content,
                                                            const publications_record *rec);
void pub_marks_put_left(posting_view_buf *buf, const pub_marks_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);

#endif
