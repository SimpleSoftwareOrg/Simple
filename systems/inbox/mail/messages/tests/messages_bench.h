#ifndef SYSTEMS_INBOX_MAIL_MESSAGES_TESTS_MESSAGES_BENCH_H
#define SYSTEMS_INBOX_MAIL_MESSAGES_TESTS_MESSAGES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "lib/sim/simclock/simclock.h"
#include "systems/inbox/mail/messages/messages.h"

enum { BENCH_BASE_UTC = 1700000000 };

bool messages_bench_open(void);
void messages_bench_reset_clock(int64_t utc_sec);
void messages_bench_advance_seconds(uint64_t seconds);
int64_t messages_bench_now_sec(void);
evtest_kit *messages_bench_kit(void);
const mail_messages_book *messages_bench_book(void);
messages_state *messages_bench_state_mut(void);
bool messages_bench_refold(void);
bool messages_bench_preset(const mail_messages_book *book);
bool messages_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length);

void messages_bench_hash(uint8_t out[MAIL_HASH_BYTES], uint8_t tag, uint32_t number);
mail_receive_message messages_bench_make_receive(uint8_t channel, uint32_t ext_num, uint32_t thread_num, uint32_t text_num);
bool messages_bench_receive(const mail_receive_message *req);
bool messages_bench_receive_window(uint8_t channel, const uint8_t ext_hash[MAIL_HASH_BYTES], int64_t closes_utc);
bool messages_bench_mark(uint16_t kind, const uint8_t message_id[MAIL_ID_BYTES], uint32_t person);
bool messages_bench_set_retention(uint8_t channel, uint16_t open_days, uint16_t closed_days);
bool messages_bench_tick(void);

uint32_t messages_bench_outputs(void);
uint16_t messages_bench_output_kind(uint32_t index);
const unsigned char *messages_bench_output_payload(uint32_t index);
bool messages_bench_id_for(const mail_receive_message *req, uint8_t out_id[MAIL_ID_BYTES]);
bool messages_bench_thread_id_for(const mail_receive_message *req, uint8_t out_id[MAIL_ID_BYTES]);

#endif
