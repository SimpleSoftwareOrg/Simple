#ifndef SYSTEMS_POSTING_EDITORIAL_RESOLVE_CASE_RESOLVE_CASE_H
#define SYSTEMS_POSTING_EDITORIAL_RESOLVE_CASE_RESOLVE_CASE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

bool resolve_case_is_match(const pub_follow_state *follow, const publications_record *record);
bool resolve_case_new_text_waits(const posts_entry *entry, const publications_record *record);
bool resolve_case_is_behind(const posts_entry *entry, const publications_record *record);
uint8_t resolve_case_next_step(const posts_entry *entry);
resolve_words_no resolve_case_no_second_send(const resolve_words_case *words, uint8_t mode);
const uint8_t *resolve_case_unclear(const pub_follow_state *follow, const publications_book *pubs, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                    bool is_change);

#endif
