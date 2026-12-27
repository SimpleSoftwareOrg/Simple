#ifndef SYSTEMS_POSTING_EDITORIAL_POST_KNOWN_POST_KNOWN_H
#define SYSTEMS_POSTING_EDITORIAL_POST_KNOWN_POST_KNOWN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/publications_book/publications_book.h"
#include "systems/posting/editorial/stand_words/stand_words.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef bool (*post_known_rule_fn)(const void *context, const posts_entry *entry, lost_words_rule *rule);

typedef struct post_known_books {
    const posting_content_state *content;
    const posts_state *posts;
    const publications_book *pubs;
    const pub_follow_state *follow;
    const posting_alerts_state *alerts;
    const drafting_state *drafting;
    post_known_rule_fn rule_check;
    const void *rule_context;
} post_known_books;

void post_known_put_why(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *lost);
bool post_known_put_rule_why(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry);
bool post_known_put_rule_parts(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry);
void post_known_rule_step(const post_known_books *books, const posts_entry *entry, lost_words_step *step);
const uint8_t *post_known_lost_change(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void post_known_note_rights(const post_known_books *books, live_words_case *item, const posting_alert_record *record);
uint8_t post_known_change_is_ended(const post_known_books *books, const posts_entry *entry, uint8_t channel);
bool post_known_halted_deletion(const post_known_books *books, const posting_alert_record *record);
bool post_known_is_double(const post_known_books *books, const posting_alert_record *record);
core_str_t post_known_typed_number(const post_known_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool post_known_is_left_typed(const post_known_books *books, const posting_alert_record *record);
bool post_known_is_beside_a_new_post(const post_known_books *books, const posting_alert_record *record);
const posting_alert_record *post_known_lost_or_failed(const post_known_books *books, const posts_entry *entry,
                                                      bool *lost);

bool post_known_change_was_not_sent(const post_known_books *books, const posting_alert_record *record);
const publications_record *post_known_message_of_post(const post_known_books *books,
                                                      const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool post_known_event_is_hidden(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool post_known_lost_is_moot(const post_known_books *books, const posting_alert_record *record);
bool post_known_holds_a_new_post(const post_known_books *books, const posts_entry *entry);
bool post_known_tells_a_withdrawal(uint8_t reason);
bool post_known_tells_withdrawal(const post_known_books *books, const posting_alert_record *record);
bool post_known_is_wanted_again(const post_known_books *books, const posting_alert_record *record);
bool post_known_may_keep_the_old(const post_known_books *books, const posts_entry *entry,
                                 const stand_words_step *words);
uint32_t post_known_limit_of(const post_known_books *books);
bool post_known_waits_for_the_deletion(const post_known_books *books, const publications_record *record,
                                       const posts_entry *entry);
bool post_known_is_being_sent(const post_known_books *books, const posts_entry *entry);
bool post_known_lacks_text(const post_known_books *books, const posts_entry *entry);

bool post_known_is_looked_for(const publications_record *pub);
bool post_known_is_undecided(const publications_record *pub);
const publications_record *post_known_undecided_of(const post_known_books *books, const posting_alert_record *record);
const char *post_known_unclear_words(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool post_known_settle_shows(const post_known_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool post_known_put_answer_reason(const post_known_books *books, posting_view_buf *buf,
                                  const posting_alert_record *record);
bool post_known_put_answer_step(const post_known_books *books, posting_view_buf *buf,
                                const posting_alert_record *record);
const posting_alert_record *post_known_stop_of_pub(const post_known_books *books, const publications_record *rec);
bool post_known_still_wanted(const post_known_books *books, const publications_record *rec);
void post_known_put_failed_why(const post_known_books *books, posting_view_buf *buf, const publications_record *rec);
const posting_book_sent *post_known_sent_of(const post_known_books *books, const posting_alert_record *record);
bool post_known_source_of(const post_known_books *books, const posts_entry *entry, uint8_t now[EDITORIAL_HASH_BYTES]);
bool post_known_event_is_shown(const post_known_books *books, const posting_alert_record *record);
bool post_known_title_has_changed(const post_known_books *books, const posting_alert_record *record,
                                  const posts_entry *entry);
int64_t post_known_start_online(const post_known_books *books, const posting_alert_record *record);
bool post_known_event_has_changed(const post_known_books *books, const posting_alert_record *record);
bool post_known_is_no_news(const post_known_books *books, const posting_alert_record *record);

#endif
