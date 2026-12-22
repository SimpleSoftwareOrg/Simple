#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_answer/verify_answer.h"

typedef struct verify_answer_audit_box {
    uint64_t lead;
    verify_answer_result result;
    uint64_t tail;
} verify_answer_audit_box;

static const uint8_t verify_answer_audit_ids[4] = {1u, 3u, 7u, 64u};

verify_answer_steps verify_answer_audit_default_steps(void) {
    verify_answer_steps steps = {.ids = verify_answer_audit_ids, .count = 4u};
    return steps;
}

verify_answer_result verify_answer_audit_make_result(uint8_t answer_code, uint16_t point_x,
                                                     uint16_t point_y, uint8_t step_id) {
    verify_answer_result result = {
        .point_x = point_x,
        .point_y = point_y,
        .step_id = step_id,
        .answer_code = answer_code
    };
    return result;
}

bool verify_answer_audit_run(verify_answer_audit_box *box, uint8_t question_id,
                             const verify_answer_steps *steps, core_str_t reply) {
    memset(box, 0xA5, sizeof *box);
    box->lead = 0x1122334455667788ULL;
    box->tail = 0x8877665544332211ULL;
    return verify_answer_parse(question_id, steps, reply, &box->result);
}

void verify_answer_audit_check_guard(ctest_t *test, const verify_answer_audit_box *box) {
    CHECK_EQ_U64(test, box->lead, 0x1122334455667788ULL);
    CHECK_EQ_U64(test, box->tail, 0x8877665544332211ULL);
    CHECK_EQ_U64(test, box->result.answer_code, 8u);
    CHECK_EQ_U64(test, box->result.point_x, 0u);
    CHECK_EQ_U64(test, box->result.point_y, 0u);
    CHECK_EQ_U64(test, box->result.step_id, 0u);
    CHECK_EQ_U64(test, box->result.reserved[0], 0u);
    CHECK_EQ_U64(test, box->result.reserved[1], 0u);
}

void verify_answer_audit_expect_accept_core_default(ctest_t *test, uint8_t question_id,
                                                    core_str_t reply,
                                                    const verify_answer_result *expected) {
    verify_answer_audit_box box;
    verify_answer_steps steps = verify_answer_audit_default_steps();
    bool parsed = verify_answer_audit_run(&box, question_id, &steps, reply);
    CHECK(test, parsed);
    CHECK_EQ_U64(test, box.lead, 0x1122334455667788ULL);
    CHECK_EQ_U64(test, box.tail, 0x8877665544332211ULL);
    CHECK_EQ_MEM(test, &box.result, sizeof box.result, expected, sizeof *expected);
}

void verify_answer_audit_expect_accept_default(ctest_t *test, uint8_t question_id,
                                               const char *reply,
                                               const verify_answer_result *expected) {
    verify_answer_audit_expect_accept_core_default(test, question_id, core_str_from_cstr(reply),
                                                   expected);
}

void verify_answer_audit_expect_reject_core(ctest_t *test, uint8_t question_id,
                                            const verify_answer_steps *steps, core_str_t reply) {
    verify_answer_audit_box box;
    bool parsed = verify_answer_audit_run(&box, question_id, steps, reply);
    CHECK(test, !parsed);
    verify_answer_audit_check_guard(test, &box);
}

void verify_answer_audit_expect_reject(ctest_t *test, uint8_t question_id,
                                       const verify_answer_steps *steps, const char *reply) {
    verify_answer_audit_expect_reject_core(test, question_id, steps, core_str_from_cstr(reply));
}

void verify_answer_audit_expect_reject_core_default(ctest_t *test, uint8_t question_id,
                                                    core_str_t reply) {
    verify_answer_steps steps = verify_answer_audit_default_steps();
    verify_answer_audit_expect_reject_core(test, question_id, &steps, reply);
}

void verify_answer_audit_expect_reject_default(ctest_t *test, uint8_t question_id, const char *reply) {
    verify_answer_audit_expect_reject_core_default(test, question_id, core_str_from_cstr(reply));
}

void verify_answer_audit_expect_reject_table(ctest_t *test, uint8_t question_id,
                                             const char *const *replies, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        verify_answer_audit_expect_reject_default(test, question_id, replies[index]);
    }
}
