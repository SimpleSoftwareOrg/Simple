#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_PUB_FOLLOW_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_PUB_FOLLOW_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    PUB_FOLLOW_OFFERS_MAX = 16,
    PUB_FOLLOW_SCRATCH_BYTES = 8872
};

enum {
    PUB_FOLLOW_STEP_LEAVE = 0,
    PUB_FOLLOW_STEP_WAITS = 1,
    PUB_FOLLOW_STEP_ASK = 2,
    PUB_FOLLOW_STEP_MOVED = 3,
    PUB_FOLLOW_STEP_LEFT = 4,
    PUB_FOLLOW_STEP_TYPED = 5,
    PUB_FOLLOW_STEPS = 6
};

_Static_assert(EDITORIAL_FOLLOW_OP_EDIT == CHANNELS_OP_EDIT, "a kept operation is the one of the channel");
_Static_assert(EDITORIAL_FOLLOW_OP_DELETE == CHANNELS_OP_DELETE, "a kept operation is the one of the channel");
_Static_assert(PUB_FOLLOW_REFUSED_BY_CHANNEL == CHANNELS_RESULT_CONTENT_REFUSED, "a kept reason is the result of the channel");
_Static_assert(PUB_FOLLOW_STATE_BYTES <= EV_MAX_STATE_BYTES, "pub_follow state fits the runtime cap");

typedef struct pub_follow_facts {
    const pub_follow_state *follow;
    const publications_book *pubs;
    const posting_content_state *content;
} pub_follow_facts;

typedef struct pub_follow_left {
    pub_follow_facts facts;
    const posts_entry *entry;
    const publications_record *record;
} pub_follow_left;

extern const ev_module pub_follow_module;

__attribute__((warn_unused_result)) bool pub_follow_fold(pub_follow_state *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) const publications_record *pub_follow_open_loss(const pub_follow_state *state, const publications_book *book,
                                                                                    const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const publications_record *pub_follow_open_refusal(const pub_follow_state *state, const publications_book *book,
                                                                                       const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) pub_follow_hold pub_follow_deletion_hold(const publications_book *book, const posting_content_state *content,
                                                                             const publications_record *record);
__attribute__((warn_unused_result)) pub_follow_hold pub_follow_change_hold(const publications_book *book, const posting_content_state *content,
                                                                           const publications_record *record);
__attribute__((warn_unused_result)) const uint8_t *pub_follow_unclear_of(const pub_follow_state *follow, const publications_book *pubs,
                                                                         const uint8_t post_id[EDITORIAL_ID_BYTES], bool is_change);
__attribute__((warn_unused_result)) pub_follow_hold pub_follow_send_hold(const publications_book *book, const posting_content_state *content,
                                                                         const publications_record *record);
__attribute__((warn_unused_result)) uint32_t pub_follow_step_of(const pub_follow_facts *facts, const posts_entry *entry, const publications_record *record);
__attribute__((warn_unused_result)) pub_follow_list pub_follow_list_of(const publications_book *book);
__attribute__((warn_unused_result)) bool pub_follow_number_is_typed(const publications_book *book, const publications_record *record);
__attribute__((warn_unused_result)) const publications_record *pub_follow_left_online(const pub_follow_state *state, const publications_book *book,
                                                                                      const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const publications_record *pub_follow_left_withdrawn(const pub_follow_state *state, const publications_book *book,
                                                                                         const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) core_str_t pub_follow_typed_number(const pub_follow_state *state, const publications_book *book,
                                                                       const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) pub_follow_next pub_follow_next_change(const pub_follow_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                           uint8_t channel);
__attribute__((warn_unused_result)) const publications_record *pub_follow_number_owner(const pub_follow_state *state, const publications_book *book,
                                                                                       const publications_record *record, core_str_t number);
__attribute__((warn_unused_result)) bool pub_follow_left_beside_new(const pub_follow_left *item);
__attribute__((warn_unused_result)) bool pub_follow_left_to_the_hand(const pub_follow_left *item);
__attribute__((warn_unused_result)) bool pub_follow_left_unchanged(const pub_follow_left *item);
__attribute__((warn_unused_result)) bool pub_follow_left_unsent(const pub_follow_left *item);
__attribute__((warn_unused_result)) bool pub_follow_left_unnumbered(const pub_follow_left *item);
__attribute__((warn_unused_result)) bool pub_follow_left_needs_word(const pub_follow_facts *facts, const publications_record *record);
__attribute__((warn_unused_result)) bool pub_follow_left_by_word(const pub_follow_left *item);
__attribute__((warn_unused_result)) bool pub_follow_left_only_a_hand(const pub_follow_left *item);
__attribute__((warn_unused_result)) bool pub_follow_left_takes_word(const pub_follow_left *item);
__attribute__((warn_unused_result)) bool pub_follow_left_spares_new(const pub_follow_left *item);
__attribute__((warn_unused_result)) bool pub_follow_left_of_post(const publications_record *record, const posts_entry *entry);
__attribute__((warn_unused_result)) uint8_t pub_follow_left_deletion(const pub_follow_facts *facts, const posts_entry *entry);
__attribute__((warn_unused_result)) bool pub_follow_left_not_asked(const pub_follow_facts *facts, const publications_record *record);
__attribute__((warn_unused_result)) bool pub_follow_left_is_asked(const pub_follow_facts *facts, const publications_record *record, const posts_entry *entry);
__attribute__((warn_unused_result)) const publications_record *pub_follow_online_of(const publications_book *pubs, const posting_content_state *content,
                                                                                    const posts_entry *entry);
__attribute__((warn_unused_result)) core_str_t pub_follow_number_before(const publications_book *book, const publications_record *record);

#endif
