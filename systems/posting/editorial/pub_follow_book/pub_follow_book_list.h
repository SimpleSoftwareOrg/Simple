#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_BOOK_PUB_FOLLOW_BOOK_LIST_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_BOOK_PUB_FOLLOW_BOOK_LIST_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/publications_book/publications_book.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

typedef struct pub_follow_list {
    const publications_record *records;
    uint32_t count;
} pub_follow_list;

__attribute__((warn_unused_result)) const publications_record *pub_follow_list_at(const pub_follow_list *list, uint32_t index);
__attribute__((warn_unused_result)) const publications_record *pub_follow_list_before(const pub_follow_list *list, const publications_record *record);
__attribute__((warn_unused_result)) const publications_record *pub_follow_list_source(const pub_follow_list *list, const publications_record *record);
__attribute__((warn_unused_result)) bool pub_follow_list_is_typed(const pub_follow_list *list, const publications_record *record);
__attribute__((warn_unused_result)) bool pub_follow_list_newer_is_out(const pub_follow_list *list, const pub_follow_state *state,
                                                                      const publications_record *old);
__attribute__((warn_unused_result)) bool pub_follow_lost_is_moot(const pub_follow_state *state, const publications_record *record);
__attribute__((warn_unused_result)) bool pub_follow_is_unclear(const pub_follow_state *state, const publications_record *record);
__attribute__((warn_unused_result)) bool pub_follow_newer_is_out(const pub_follow_state *state, const publications_book *book, const publications_record *old);
__attribute__((warn_unused_result)) core_str_t pub_follow_typed_number_of(const publications_book *book, const publications_record *record);

#endif
