#ifndef SYSTEMS_INBOX_MAIL_MESSAGES_TESTS_MESSAGES_BENCH_H
#define SYSTEMS_INBOX_MAIL_MESSAGES_TESTS_MESSAGES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "lib/sim/simclock/simclock.h"
#include "systems/inbox/mail/messages/messages.h"

enum { BENCH_BASE_UTC = 1700000000 };

__attribute__((warn_unused_result)) bool messages_bench_open(void);
void messages_bench_reset_clock(int64_t utc_sec);
void messages_bench_advance_seconds(uint64_t seconds);
__attribute__((warn_unused_result)) int64_t messages_bench_now_sec(void);
__attribute__((warn_unused_result)) evtest_kit *messages_bench_kit(void);
__attribute__((warn_unused_result)) const mail_messages_book *messages_bench_book(void);
__attribute__((warn_unused_result)) messages_state *messages_bench_state_mut(void);
__attribute__((warn_unused_result)) bool messages_bench_refold(void);
__attribute__((warn_unused_result)) bool messages_bench_preset(const mail_messages_book *book);
__attribute__((warn_unused_result)) bool messages_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length);

void messages_bench_hash(uint8_t out[MAIL_HASH_BYTES], uint8_t tag, uint32_t number);
__attribute__((warn_unused_result)) mail_receive_message messages_bench_make_receive(uint8_t channel, uint32_t ext_num, uint32_t thread_num, uint32_t text_num);
__attribute__((warn_unused_result)) bool messages_bench_receive(const mail_receive_message *req);
__attribute__((warn_unused_result)) bool messages_bench_receive_window(uint8_t channel, const uint8_t ext_hash[MAIL_HASH_BYTES], int64_t closes_utc);
__attribute__((warn_unused_result)) bool messages_bench_mark(uint16_t kind, const uint8_t message_id[MAIL_ID_BYTES], uint32_t person);
__attribute__((warn_unused_result)) bool messages_bench_set_retention(uint8_t channel, uint16_t open_days, uint16_t closed_days);
__attribute__((warn_unused_result)) bool messages_bench_tick(void);

__attribute__((warn_unused_result)) uint32_t messages_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t messages_bench_output_kind(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *messages_bench_output_payload(uint32_t index);
__attribute__((warn_unused_result)) bool messages_bench_id_for(const mail_receive_message *req, uint8_t out_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool messages_bench_thread_id_for(const mail_receive_message *req, uint8_t out_id[MAIL_ID_BYTES]);

#endif
