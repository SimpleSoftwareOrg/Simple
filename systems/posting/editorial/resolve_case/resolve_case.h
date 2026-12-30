#ifndef SYSTEMS_POSTING_EDITORIAL_RESOLVE_CASE_RESOLVE_CASE_H
#define SYSTEMS_POSTING_EDITORIAL_RESOLVE_CASE_RESOLVE_CASE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/resolve_number/resolve_number.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

typedef struct resolve_case_sources {
    const posting_content_state *content;
    posting_content_approval *approval;
} resolve_case_sources;

typedef struct resolve_case_clock {
    const uint8_t *event_id;
    uint32_t missed_limit;
    uint8_t reserved[4];
} resolve_case_clock;

typedef struct resolve_case_number_ask {
    message_number_given given;
    core_str_t known;
    message_number_service service;
    uint8_t is_corrected;
    uint8_t is_edit;
    uint8_t reserved[2];
} resolve_case_number_ask;

__attribute__((warn_unused_result)) uint8_t resolve_case_next_step(const posts_entry *entry);
__attribute__((warn_unused_result)) resolve_words_no resolve_case_no_second_send(const resolve_words_case *words, uint8_t mode);
__attribute__((warn_unused_result)) uint8_t resolve_case_channel(const posting_content_state *content, const publications_record *record,
                                                                 resolve_words_case *words);
void resolve_case_init_words(const publications_record *record, int64_t now_utc, const posting_when_moment *due,
                             resolve_words_case *words);
__attribute__((warn_unused_result)) uint8_t resolve_case_is_changed(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                    posting_content_approval *found);
__attribute__((warn_unused_result)) bool resolve_case_time_over(posting_view_buf *buf, const resolve_words_case *words, const resolve_case_clock *clock,
                                                                posting_when_answer *answer);
__attribute__((warn_unused_result)) resolve_words_no resolve_case_read_number(const posting_content_state *content, const publications_record *record,
                                                                              const resolve_case_number_ask *ask, message_number *dest);
__attribute__((warn_unused_result)) resolve_words_no resolve_case_check_number(const publications_record *record, resolve_words_case *words,
                                                                               const message_number *number, resolve_words_no why);
__attribute__((warn_unused_result)) editorial_pub_due_wanted resolve_case_due_again(const publications_record *record);
__attribute__((warn_unused_result)) editorial_pub_failed_report resolve_case_left(const publications_record *record, uint32_t person);
__attribute__((warn_unused_result)) editorial_pub_live_report resolve_case_online(const publications_record *record, uint32_t person, int64_t now_utc);
__attribute__((warn_unused_result)) editorial_pub_follow_op resolve_case_delete_again(const pub_follow_action *action);
__attribute__((warn_unused_result)) editorial_pub_follow_alert resolve_case_to_a_person(const publications_record *record, const posts_entry *entry,
                                                                                        uint8_t reason);
__attribute__((warn_unused_result)) editorial_pub_follow_closed resolve_case_closed(const publications_record *record);
void resolve_case_note_post(const resolve_case_sources *from, const publications_record *record, const posts_entry *entry,
                            resolve_words_case *words);
void resolve_case_note_why(resolve_words_deletion *told, change_held_why why, const publications_record *record);
__attribute__((warn_unused_result)) bool resolve_case_is_held(const change_held_facts *held, const publications_record *record);
__attribute__((warn_unused_result)) bool resolve_case_note_held(const change_held_facts *held, const publications_record *record, resolve_words_deletion *told);
void resolve_case_put_held(const change_held_facts *held, const publications_record *record, posting_view_buf *buf);
__attribute__((warn_unused_result)) bool resolve_case_seen_not_found(const pub_follow_state *follow, const posting_alerts_state *alerts,
                                                                     const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) bool resolve_case_put_not_found(posting_view_buf *buf, const change_held_facts *held,
                                                                    const publications_record *record, bool is_beside);

#endif
