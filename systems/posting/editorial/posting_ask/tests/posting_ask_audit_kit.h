#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_AUDIT_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_AUDIT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

typedef struct posting_ask_audit_call {
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
    uint32_t person;
    const char *args;
} posting_ask_audit_call;

void posting_ask_audit_open(ctest_t *test);
void posting_ask_audit_grant_editor(ctest_t *test, uint32_t person, uint8_t role);
void posting_ask_audit_grant_approver(ctest_t *test, uint32_t person, uint8_t enabled);
void posting_ask_audit_snapshot(void);
void posting_ask_audit_state_unchanged(ctest_t *test);
void posting_ask_audit_run(ctest_t *test, const posting_ask_audit_call *call);
void posting_ask_audit_refused(ctest_t *test, const posting_ask_audit_call *call, uint8_t outcome, uint8_t reason);
void posting_ask_audit_ok(ctest_t *test, const posting_ask_audit_call *call);

const editorial_posting_answered *posting_ask_audit_answer(void);
const editorial_posting_audited *posting_ask_audit_audit(void);
posting_ask_bench *posting_ask_audit_bench_ref(void);
const char *posting_ask_audit_reason_sentence(uint8_t reason);

void posting_ask_audit_id_hex(uint8_t tag, uint32_t num, char out[33]);
void posting_ask_audit_hash_hex(const uint8_t hash[EDITORIAL_HASH_BYTES], char out[65]);
void posting_ask_audit_put_blob(const void *data, uint32_t len, uint8_t out_hash[EDITORIAL_HASH_BYTES]);
void posting_ask_audit_corrupt_blob(uint32_t slot, unsigned char byte);
void posting_ask_audit_hide_blobs(bool hide);

#endif
