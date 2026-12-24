#ifndef SYSTEMS_POSTING_EDITORIAL_RESOLVE_CASE_RESOLVE_CASE_H
#define SYSTEMS_POSTING_EDITORIAL_RESOLVE_CASE_RESOLVE_CASE_H

#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

uint8_t resolve_case_next_step(const posts_entry *entry);
resolve_words_no resolve_case_no_second_send(const resolve_words_case *words, uint8_t mode);
uint8_t resolve_case_channel(const posting_content_state *content, const publications_record *record, resolve_words_case *words);
editorial_pub_due_wanted resolve_case_due_again(const publications_record *record);
editorial_pub_failed_report resolve_case_left(const publications_record *record, uint32_t person);
editorial_pub_live_report resolve_case_online(const publications_record *record, uint32_t person, int64_t now_utc);
editorial_pub_follow_op resolve_case_delete_again(const pub_follow_action *action);

#endif
