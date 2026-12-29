#ifndef SYSTEMS_INBOX_SOURCES_TELEGRAM_SEND_TESTS_TELEGRAM_SEND_AUDIT_SUPPORT_H
#define SYSTEMS_INBOX_SOURCES_TELEGRAM_SEND_TESTS_TELEGRAM_SEND_AUDIT_SUPPORT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/inbox/sources/telegram_send/tests/telegram_send_bench.h"

void telegram_send_audit_mark_state(void);
__attribute__((warn_unused_result)) bool telegram_send_audit_state_unchanged(void);
__attribute__((warn_unused_result)) uint32_t telegram_send_audit_output_count(void);
__attribute__((warn_unused_result)) bool telegram_send_audit_last_result(outcall_result *out_result);
__attribute__((warn_unused_result)) bool telegram_send_audit_last_ended(sources_send_ended *out_ended);
__attribute__((warn_unused_result)) bool telegram_send_audit_find_want(outcall_want *out_want);
__attribute__((warn_unused_result)) bool telegram_send_audit_find_request(telegram_send_req_parts *out_parts);
__attribute__((warn_unused_result)) bool telegram_send_audit_step(uint16_t kind, const void *payload, uint32_t len, bool stored);
__attribute__((warn_unused_result)) bool telegram_send_audit_fold(uint16_t kind, const void *payload, uint32_t len, bool stored);
__attribute__((warn_unused_result)) bool telegram_send_audit_step_answered(const outcall_answered_blobs *head, const unsigned char *tail,
                                                                           uint32_t tail_len, bool stored);
void telegram_send_audit_inline_spec(telegram_send_answer_spec *spec, uint16_t status, const char *json,
                                     uint32_t retry_header);
__attribute__((warn_unused_result)) bool telegram_send_audit_queue_default(telegram_send_item *out_item);
__attribute__((warn_unused_result)) bool telegram_send_audit_start_default(telegram_send_item *out_item);
__attribute__((warn_unused_result)) bool telegram_send_audit_answer_default(const telegram_send_answer_spec *spec, telegram_send_item *out_item,
                                                                            outcall_result *out_result);
__attribute__((warn_unused_result)) bool telegram_send_audit_send_done(const telegram_send_item *item, const outcall_result *result);
__attribute__((warn_unused_result)) bool telegram_send_audit_finish_result(const telegram_send_item *item, const outcall_result *result,
                                                                           sources_send_ended *out_ended);
__attribute__((warn_unused_result)) bool telegram_send_audit_finish_default(const telegram_send_answer_spec *spec, outcall_result *out_result,
                                                                            sources_send_ended *out_ended);
__attribute__((warn_unused_result)) bool telegram_send_audit_expect_wanted_refused(const sources_send_wanted *wanted, uint8_t expect_reason);
__attribute__((warn_unused_result)) bool telegram_send_audit_expect_dropped_go_refused(const sources_send_wanted *wanted);
__attribute__((warn_unused_result)) bool telegram_send_audit_malformed_case(const char *json);

#endif
