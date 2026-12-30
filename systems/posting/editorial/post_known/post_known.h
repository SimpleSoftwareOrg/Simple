#ifndef SYSTEMS_POSTING_EDITORIAL_POST_KNOWN_POST_KNOWN_H
#define SYSTEMS_POSTING_EDITORIAL_POST_KNOWN_POST_KNOWN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/post_stand/post_stand.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/publications_book/publications_book.h"
#include "systems/posting/editorial/stand_words/stand_words.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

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

typedef struct post_known_wait {
    int64_t now_utc;
    uint8_t is_pack;
    uint8_t reserved[7];
} post_known_wait;

__attribute__((warn_unused_result)) bool post_known_new_text_is_held(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) const lost_words_step *post_known_held_step(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) const lost_words_step *post_known_refused_yes(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) const lost_words_step *post_known_week_step(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_known_week_took_the_yes(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void post_known_put_why(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *lost);
__attribute__((warn_unused_result)) bool post_known_put_rule_why(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry);
void post_known_write_rule_why(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_known_put_rule_parts(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry);
void post_known_rule_step(const post_known_books *books, const posts_entry *entry, lost_words_step *step);
__attribute__((warn_unused_result)) const uint8_t *post_known_lost_change(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void post_known_note_rights(const post_known_books *books, live_words_case *item, const posting_alert_record *record);
__attribute__((warn_unused_result)) uint8_t post_known_change_is_ended(const post_known_books *books, const posts_entry *entry, uint8_t channel);
__attribute__((warn_unused_result)) bool post_known_halted_deletion(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_is_double(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) core_str_t post_known_typed_number(const post_known_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool post_known_is_left_typed(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_is_beside_a_new_post(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) const posting_alert_record *post_known_lost_or_failed(const post_known_books *books, const posts_entry *entry,
                                                                                          bool *lost);

__attribute__((warn_unused_result)) bool post_known_change_was_not_sent(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) const publications_record *post_known_message_of_post(const post_known_books *books,
                                                                                          const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool post_known_event_is_hidden(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool post_known_lost_is_moot(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_holds_a_new_post(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_known_tells_a_withdrawal(uint8_t reason);
__attribute__((warn_unused_result)) bool post_known_tells_withdrawal(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_is_wanted_again(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_may_keep_the_old(const post_known_books *books, const posts_entry *entry,
                                                                     const stand_words_step *words);
__attribute__((warn_unused_result)) uint32_t post_known_limit_of(const post_known_books *books);
__attribute__((warn_unused_result)) bool post_known_waits_for_the_deletion(const post_known_books *books, const publications_record *record,
                                                                           const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_known_is_being_sent(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_known_lacks_text(const post_known_books *books, const posts_entry *entry);

__attribute__((warn_unused_result)) bool post_known_is_looked_for(const publications_record *pub);
__attribute__((warn_unused_result)) bool post_known_is_undecided(const publications_record *pub);
__attribute__((warn_unused_result)) const publications_record *post_known_undecided_of(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) const char *post_known_unclear_words(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool post_known_settle_shows(const post_known_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool post_known_put_answer_reason(const post_known_books *books, posting_view_buf *buf,
                                                                      const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_put_left_pack(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                                                  int64_t now_utc);
__attribute__((warn_unused_result)) const char *post_known_pack_action(const posting_content_state *content, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void post_known_put_wait_step(const post_known_books *books, posting_view_buf *buf, const publications_record *rec,
                              const post_known_wait *wait);
__attribute__((warn_unused_result)) const char *post_known_over_words(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t phase);
__attribute__((warn_unused_result)) bool post_known_put_answer_step(const post_known_books *books, posting_view_buf *buf,
                                                                    const posting_alert_record *record);
__attribute__((warn_unused_result)) const posting_alert_record *post_known_stop_of_pub(const post_known_books *books, const publications_record *rec);
__attribute__((warn_unused_result)) bool post_known_still_wanted(const post_known_books *books, const publications_record *rec);
void post_known_put_failed_why(const post_known_books *books, posting_view_buf *buf, const publications_record *rec);
__attribute__((warn_unused_result)) const posting_book_sent *post_known_sent_of(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_source_of(const post_known_books *books, const posts_entry *entry, uint8_t now[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool post_known_event_is_shown(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_title_has_changed(const post_known_books *books, const posting_alert_record *record,
                                                                      const posts_entry *entry);
__attribute__((warn_unused_result)) int64_t post_known_start_online(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_event_has_changed(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_is_no_news(const post_known_books *books, const posting_alert_record *record);

__attribute__((warn_unused_result)) change_held_why post_known_held_deletion(const post_known_books *books, const publications_record *rec, int64_t now_utc);
__attribute__((warn_unused_result)) change_held_why post_known_held_edit(const post_known_books *books, const publications_record *rec, int64_t now_utc);
__attribute__((warn_unused_result)) change_held_why post_known_held_send(const post_known_books *books, const publications_record *rec, int64_t now_utc);
__attribute__((warn_unused_result)) bool post_known_pub_stopped(const post_known_books *books, const uint8_t pub_id[EDITORIAL_ID_BYTES], int64_t now_utc);
__attribute__((warn_unused_result)) uint8_t post_known_held_group(const post_known_books *books, const publications_record *rec, int64_t now_utc);
__attribute__((warn_unused_result)) bool post_known_put_unsent_why(const post_known_books *books, posting_view_buf *buf, const publications_record *rec,
                                                                   const char *label);
__attribute__((warn_unused_result)) bool post_known_append_stopped(const post_known_books *books, posting_view_buf *buf,
                                                                   const uint8_t pub_id[EDITORIAL_ID_BYTES], int64_t now_utc);
void post_known_put_pub_reason(const post_known_books *books, posting_view_buf *buf, const publications_record *rec);

__attribute__((warn_unused_result)) int64_t post_known_event_start(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) int64_t post_known_rank(const post_known_books *books, const posts_entry *entry, int64_t now_utc);
__attribute__((warn_unused_result)) uint8_t post_known_phase(const post_known_books *books, const posts_entry *entry, int64_t now_utc);
__attribute__((warn_unused_result)) uint8_t post_known_phase_of(const post_known_books *books, const posts_entry *entry, int64_t now_utc);
__attribute__((warn_unused_result)) bool post_known_is_ahead(const post_known_books *books, const posts_entry *entry, int64_t now_utc);
__attribute__((warn_unused_result)) const posting_alert_record *post_known_missed_of(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_known_pub_has_begun(const post_known_books *books, const publications_record *rec, int64_t now_utc);
__attribute__((warn_unused_result)) bool post_known_pub_never_left(const post_known_books *books, const publications_record *rec, int64_t now_utc);
__attribute__((warn_unused_result)) bool post_known_put_not_sent(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                                                 int64_t now_utc);
__attribute__((warn_unused_result)) int64_t post_known_wait_stamp(const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_known_is_kept(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) const publications_record *post_known_own_pub(const post_known_books *books, const posts_entry *entry);

__attribute__((warn_unused_result)) const posting_alert_record *post_known_refused_of(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_known_failed_too_long(const post_known_books *books, const publications_record *rec);
void post_known_put_side(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_known_put_not_changed(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record);
void post_known_put_failed_plan(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *failed);
__attribute__((warn_unused_result)) lost_words_step post_known_failed_step(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) uint8_t post_known_after_live_of(const post_known_books *books, const posts_entry *entry, const uint8_t **out_gone);
__attribute__((warn_unused_result)) bool post_known_is_too_long(const post_known_books *books, const posts_entry *entry);
__attribute__((warn_unused_result)) need_words_post post_known_look_at(const post_known_books *books, const posts_entry *entry, int64_t now_utc);

__attribute__((warn_unused_result)) bool post_known_looks_at(const post_known_books *books, uint8_t channel, posting_content_channel *found);
__attribute__((warn_unused_result)) bool post_known_is_past(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES], int64_t now_utc);
__attribute__((warn_unused_result)) bool post_known_is_live_still(const post_known_books *books, const publications_record *rec, int64_t now_utc);
void post_known_put_follow(const post_known_books *books, posting_view_buf *buf, const publications_channel_view *item);
__attribute__((warn_unused_result)) const publications_record *post_known_sent_revision(const post_known_books *books, const posts_entry *entry);
void post_known_put_what_differs(const post_known_books *books, posting_view_buf *buf,
                                 const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint8_t post_known_withdrawn_for(const post_known_books *books, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool post_known_only_place_changed(const post_known_books *books, const posts_entry *entry);
void post_known_put_nowhere_note(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry);
void post_known_put_nowhere_why(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry, bool is_held);
__attribute__((warn_unused_result)) bool post_known_rule_refuses(const post_known_books *books, const posts_entry *entry);

__attribute__((warn_unused_result)) live_words_case post_known_live_case(const post_known_books *books, const posting_alert_record *record, int64_t now_utc);
void post_known_put_live_action(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                const live_words_case *item);
void post_known_put_left_reason(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record);
void post_known_put_week_reason(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                int64_t now_utc);
__attribute__((warn_unused_result)) bool post_known_put_waiting_deletion(const post_known_books *books, posting_view_buf *buf,
                                                                         const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_has_live_words(const post_known_books *books, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_put_typed_reason(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                                                     int64_t now_utc);
__attribute__((warn_unused_result)) bool post_known_put_settle_show(const post_known_books *books, posting_view_buf *buf, const posting_alert_record *record,
                                                                    const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool post_known_is_about(const post_stand *stand, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool post_known_moved_away(const posts_entry *entry, const live_words_case *item);
__attribute__((warn_unused_result)) bool post_known_is_new_text(const posts_entry *entry, const publications_record *online);
__attribute__((warn_unused_result)) bool post_known_quiet_holds(const post_known_books *books, const posts_entry *entry);
void post_known_put_failed_row(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry,
                               const publications_record *rec);
void post_known_put_failed_show(const post_known_books *books, posting_view_buf *buf, const posts_entry *entry,
                                const publications_record *rec);
__attribute__((warn_unused_result)) bool post_known_put_seen_row(const post_known_books *books, posting_view_buf *buf, const publications_record *rec);

#endif
