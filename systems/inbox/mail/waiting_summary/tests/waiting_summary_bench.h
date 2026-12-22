#ifndef SYSTEMS_INBOX_MAIL_WAITING_SUMMARY_TESTS_WAITING_SUMMARY_BENCH_H
#define SYSTEMS_INBOX_MAIL_WAITING_SUMMARY_TESTS_WAITING_SUMMARY_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"
#include "systems/inbox/mail/waiting_summary/waiting_summary.h"

enum { WAITING_SUMMARY_BENCH_START_UTC = 1769940000 };

typedef struct waiting_summary_bench {
    messages_state messages;
    replies_state replies;
    waiting_summary_state summary;
    evtest_kit kit;
    int64_t time_us;
} waiting_summary_bench;

typedef struct waiting_summary_bench_message {
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
} waiting_summary_bench_message;

bool waiting_summary_bench_open(waiting_summary_bench *bench);
bool waiting_summary_bench_start(waiting_summary_bench *bench, int64_t utc_sec);
bool waiting_summary_bench_tick(waiting_summary_bench *bench, int64_t utc_sec);
bool waiting_summary_bench_receive(waiting_summary_bench *bench, int64_t utc_sec, uint8_t tag,
                                   waiting_summary_bench_message *out_message);
bool waiting_summary_bench_mark(waiting_summary_bench *bench, int64_t utc_sec, uint16_t kind,
                                const uint8_t message_id[MAIL_ID_BYTES]);
bool waiting_summary_bench_reply_id(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t tag,
                                    uint8_t out_reply_id[MAIL_ID_BYTES]);
bool waiting_summary_bench_draft_reply(waiting_summary_bench *bench, int64_t utc_sec,
                                       const uint8_t thread_id[MAIL_ID_BYTES], uint8_t tag);
bool waiting_summary_bench_approve_reply(waiting_summary_bench *bench, int64_t utc_sec,
                                         const uint8_t reply_id[MAIL_ID_BYTES], uint8_t tag);
bool waiting_summary_bench_reply_unknown(waiting_summary_bench *bench, int64_t utc_sec,
                                         const uint8_t reply_id[MAIL_ID_BYTES], uint8_t reason);
bool waiting_summary_bench_reply_sent(waiting_summary_bench *bench, int64_t utc_sec,
                                      const uint8_t reply_id[MAIL_ID_BYTES]);
bool waiting_summary_bench_resolve_unknown(waiting_summary_bench *bench, int64_t utc_sec,
                                           const uint8_t reply_id[MAIL_ID_BYTES], uint8_t resolution);
bool waiting_summary_bench_fold_old_log(waiting_summary_bench *bench, int64_t utc_sec, uint8_t tag);
bool waiting_summary_bench_refold_matches(waiting_summary_bench *bench);
uint32_t waiting_summary_bench_output_count(const waiting_summary_bench *bench, uint16_t kind);
bool waiting_summary_bench_output_summary(const waiting_summary_bench *bench, mail_waiting_summary *out_summary);
bool waiting_summary_bench_output_bytes(const waiting_summary_bench *bench,
                                        unsigned char out_bytes[MAIL_WAITING_SUMMARY_BYTES]);
bool waiting_summary_bench_posted_summary(const waiting_summary_bench *bench,
                                          mail_waiting_for_posting *out_posting);
bool waiting_summary_bench_posted_raw(const waiting_summary_bench *bench,
                                                 unsigned char out_bytes[MAIL_WAITING_FOR_POSTING_BYTES]);
const waiting_summary_book *waiting_summary_bench_book(const waiting_summary_bench *bench);

#endif
