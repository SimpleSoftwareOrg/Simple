#ifndef SYSTEMS_INBOX_MAIL_REPLY_RULES_REPLY_RULES_H
#define SYSTEMS_INBOX_MAIL_REPLY_RULES_REPLY_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/inbox/mail/catalog/mail_catalog.h"

bool mail_reply_all_zero(const uint8_t *bytes, size_t count);
bool mail_reply_valid_channel(uint8_t channel);
bool mail_reply_valid_author(uint8_t author_kind, uint32_t person);
bool mail_reply_valid_retention(uint16_t days);
bool mail_reply_is_open_state(uint8_t state);
bool mail_reply_is_closed_state(uint8_t state);
bool mail_replies_can_move(uint8_t from_state, uint8_t to_state);
const char *mail_replies_reason_text(uint8_t reason);

bool mail_replies_derive_id(const uint8_t thread_id[MAIL_ID_BYTES], const uint8_t nonce[MAIL_ID_BYTES],
                            uint8_t out_id[MAIL_ID_BYTES]);
bool mail_reply_derive_msg_id(uint8_t channel, const uint8_t ext_hash[MAIL_HASH_BYTES],
                              const uint8_t thread_hash[MAIL_HASH_BYTES], uint8_t out_id[MAIL_ID_BYTES]);
bool mail_reply_derive_thread_id(uint8_t channel, const uint8_t thread_hash[MAIL_HASH_BYTES],
                                 uint8_t out_id[MAIL_ID_BYTES]);

int64_t mail_reply_time_seconds(int64_t time_us);
int64_t mail_reply_add_days_sat(int64_t base_utc, uint16_t days);
int64_t mail_reply_add_window_sat(int64_t base_utc, uint32_t window_s);

uint8_t mail_reply_pick_closed_window(int64_t now_utc, int64_t record_close, int64_t channel_close,
                                      int64_t *out_closes_utc);
bool mail_reply_pick_effective_close(int64_t record_close, int64_t channel_close, int64_t *out_closes_utc);
void mail_reply_bump_counter(uint32_t *counter);

uint8_t mail_reply_check_draft_fields(const mail_reply_draft *event);
uint8_t mail_reply_check_edit_fields(const mail_reply_edit *event);
uint8_t mail_reply_check_rewrite_fields(const mail_reply_rewrite *event);
uint8_t mail_reply_check_approve_fields(const mail_reply_approve *event);
uint8_t mail_reply_check_withdraw_fields(const mail_reply_withdraw *event);
uint8_t mail_reply_check_resolve_fields(const mail_reply_resolve_unknown *event);
uint8_t mail_reply_check_window_set_fields(const mail_answer_window_set *event);
uint8_t mail_reply_check_sent_fields(const mail_reply_sent *event);
uint8_t mail_reply_next_disclosure_version(uint8_t existing, uint8_t disclosure, uint8_t version);
bool mail_reply_valid_receive_fields(const mail_receive_message *event);
bool mail_reply_valid_drafted_fields(const mail_reply_drafted *event);
uint8_t mail_reply_check_editable_fields(uint8_t state, uint8_t swept, uint32_t revision);
uint8_t mail_reply_check_approve_slot_fields(uint8_t state, uint8_t swept, uint8_t disclosure, uint8_t model_drafted);
bool mail_reply_approve_matches(const mail_reply_approve *event, const uint8_t text_hash[MAIL_HASH_BYTES],
                                uint32_t revision);
bool mail_reply_valid_revised_fields(const mail_reply_revised *event, uint32_t revision);
bool mail_reply_valid_approved_fields(const mail_reply_approved *event, const uint8_t text_hash[MAIL_HASH_BYTES],
                                      uint32_t revision, uint8_t disclosure);

#endif
