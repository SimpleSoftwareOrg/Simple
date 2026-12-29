#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_PUB_FOLLOW_LEFT_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_PUB_FOLLOW_LEFT_WORDS_H

#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

__attribute__((warn_unused_result)) resolve_words_no pub_follow_left_why_clear(const pub_follow_left *item);
void pub_follow_left_name(const publications_book *pubs, const publications_record *record, resolve_words_deletion *told);
void pub_follow_left_tell(posting_view_buf *buf, const pub_follow_facts *facts, const posts_entry *entry);
void pub_follow_left_say(posting_view_buf *buf, const pub_follow_left *left);

#endif
