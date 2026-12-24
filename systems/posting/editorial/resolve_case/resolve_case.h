#ifndef SYSTEMS_POSTING_EDITORIAL_RESOLVE_CASE_RESOLVE_CASE_H
#define SYSTEMS_POSTING_EDITORIAL_RESOLVE_CASE_RESOLVE_CASE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

typedef struct resolve_case_sources {
    const posting_content_state *content;
    posting_content_approval *approval;
} resolve_case_sources;

uint8_t resolve_case_next_step(const posts_entry *entry);
resolve_words_no resolve_case_no_second_send(const resolve_words_case *words, uint8_t mode);
uint8_t resolve_case_channel(const posting_content_state *content, const publications_record *record, resolve_words_case *words);
editorial_pub_due_wanted resolve_case_due_again(const publications_record *record);
editorial_pub_failed_report resolve_case_left(const publications_record *record, uint32_t person);
editorial_pub_live_report resolve_case_online(const publications_record *record, uint32_t person, int64_t now_utc);
editorial_pub_follow_op resolve_case_delete_again(const pub_follow_action *action);
editorial_pub_follow_alert resolve_case_to_a_person(const publications_record *record, const posts_entry *entry, uint8_t reason);
editorial_pub_follow_closed resolve_case_closed(const publications_record *record);
void resolve_case_note_post(const resolve_case_sources *from, const publications_record *record, const posts_entry *entry,
                            resolve_words_case *words);
void resolve_case_note_why(resolve_words_deletion *told, change_held_why why, const publications_record *record);
bool resolve_case_is_held(const change_held_facts *held, const publications_record *record);
bool resolve_case_note_held(const change_held_facts *held, const publications_record *record, resolve_words_deletion *told);
void resolve_case_put_held(const change_held_facts *held, const publications_record *record, posting_view_buf *buf);

#endif
