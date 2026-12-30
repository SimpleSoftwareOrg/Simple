#ifndef SYSTEMS_INBOX_MAIL_REPLIES_TESTS_REPLIES_BENCH_H
#define SYSTEMS_INBOX_MAIL_REPLIES_TESTS_REPLIES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/sim/simclock/simclock.h"
#include "systems/inbox/mail/replies/replies.h"

enum { REPLIES_BENCH_BASE_UTC = 1700000000 };

__attribute__((warn_unused_result)) bool replies_bench_open(void);
void replies_bench_reset_clock(int64_t utc_sec);
void replies_bench_advance_seconds(uint64_t seconds);
__attribute__((warn_unused_result)) int64_t replies_bench_now_sec(void);
__attribute__((warn_unused_result)) evtest_kit *replies_bench_kit(void);
__attribute__((warn_unused_result)) const mail_replies_book *replies_bench_book(void);
__attribute__((warn_unused_result)) bool replies_bench_refold(void);
__attribute__((warn_unused_result)) bool replies_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length);

void replies_bench_hash(uint8_t out[MAIL_HASH_BYTES], uint8_t tag, uint32_t number);
void replies_bench_id(uint8_t out[MAIL_ID_BYTES], uint8_t tag, uint32_t number);
__attribute__((warn_unused_result)) bool replies_bench_seed_inbound(uint8_t channel, uint32_t thread_num, uint32_t msg_num, uint32_t mark_num);
__attribute__((warn_unused_result)) bool replies_bench_seed_inbound_at(uint8_t channel, uint32_t thread_num, uint32_t msg_num,
                                                                       const uint8_t mark_hash[MAIL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool replies_bench_seed_receive(uint8_t channel, uint32_t ext_num, uint32_t thread_num,
                                                                    uint8_t out_thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool replies_bench_fold_window(uint8_t channel, uint32_t ext_num, int64_t closes_utc);
__attribute__((warn_unused_result)) bool replies_bench_draft(const mail_reply_draft *req);
__attribute__((warn_unused_result)) bool replies_bench_edit(const mail_reply_edit *req);
__attribute__((warn_unused_result)) bool replies_bench_rewrite(const mail_reply_rewrite *req);
__attribute__((warn_unused_result)) bool replies_bench_approve(const mail_reply_approve *req);
__attribute__((warn_unused_result)) bool replies_bench_withdraw(const uint8_t reply_id[MAIL_ID_BYTES], uint32_t person);
__attribute__((warn_unused_result)) bool replies_bench_resolve(const mail_reply_resolve_unknown *req);
__attribute__((warn_unused_result)) bool replies_bench_set_window(uint8_t channel, uint32_t window_s);
__attribute__((warn_unused_result)) bool replies_bench_send_outcome_sent(const uint8_t reply_id[MAIL_ID_BYTES], uint32_t far_num);
__attribute__((warn_unused_result)) bool replies_bench_send_outcome_failed(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t reason);
__attribute__((warn_unused_result)) bool replies_bench_send_outcome_unknown(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t reason);
__attribute__((warn_unused_result)) bool replies_bench_tick(void);
__attribute__((warn_unused_result)) bool replies_bench_fold_retention(uint8_t channel, uint16_t open_days, uint16_t closed_days);
__attribute__((warn_unused_result)) bool replies_bench_fold_thread_erased(const uint8_t thread_id[MAIL_ID_BYTES], uint32_t person);
__attribute__((warn_unused_result)) bool replies_bench_fold_message_dropped(uint8_t channel, const uint8_t message_id[MAIL_ID_BYTES], uint32_t person);
__attribute__((warn_unused_result)) bool replies_bench_fold_message_removed(uint8_t channel, const uint8_t message_id[MAIL_ID_BYTES],
                                                                            const uint8_t blob_hash[MAIL_HASH_BYTES], uint8_t reason);
__attribute__((warn_unused_result)) bool replies_bench_journal_lacks(const char *needle);

__attribute__((warn_unused_result)) uint32_t replies_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t replies_bench_output_kind(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *replies_bench_output_payload(uint32_t index);
__attribute__((warn_unused_result)) uint8_t replies_bench_last_reject(int64_t *out_detail_utc);
__attribute__((warn_unused_result)) uint32_t replies_bench_count_output(uint16_t kind);

#endif
