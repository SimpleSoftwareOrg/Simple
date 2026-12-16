#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/upload/catalog/upload_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 4096, HASHES = 64 };

static unsigned char payload[PAYLOAD_CAP];

static evcat_validity verdict(const ev_entry *entry, uint32_t len) {
    evcat_validity layout = evcat_layout(entry, payload, len);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, len);
}

static void place(const void *fixed, size_t bytes) {
    memset(payload, 'x', sizeof payload);
    memcpy(payload, fixed, bytes);
}

static void t_a_asked_has_exactly_its_length(ctest_t *test) {
    upload_asked fixed = {.starts = 4, .conn = 77, .email_bytes = 5, .route = UPLOAD_ASK_OPEN};
    uint32_t len = 45;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_asked_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&upload_asked_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&upload_asked_entry, len + 1) != EVCAT_VALID);
    payload[38] = 1;
    CHECK_EQ_I64(test, verdict(&upload_asked_entry, len), EVCAT_NOT_ZERO);
}

static void t_a_asked_keeps_its_ranges(ctest_t *test) {
    upload_asked good = {.starts = 4, .conn = 77, .email_bytes = 5, .route = UPLOAD_ASK_OPEN};
    upload_asked fixed;
    fixed = good;
    fixed.route = 0;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_asked_entry, 45), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.route = 7;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_asked_entry, 45), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.kind = 3;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_asked_entry, 45), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.scope = 4;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_asked_entry, 45), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.part = 64;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_asked_entry, 45), EVCAT_OUT_OF_RANGE);
}

static void t_a_part_put_has_exactly_its_length(ctest_t *test) {
    upload_part_put fixed = {.starts = 4, .conn = 77, .upload = 1, .bytes = 9};
    uint32_t len = 32;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_part_put_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&upload_part_put_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&upload_part_put_entry, len + 1) != EVCAT_VALID);
    payload[27] = 1;
    CHECK_EQ_I64(test, verdict(&upload_part_put_entry, len), EVCAT_NOT_ZERO);
}

static void t_a_part_put_keeps_its_ranges(ctest_t *test) {
    upload_part_put good = {.starts = 4, .conn = 77, .upload = 1, .bytes = 9};
    upload_part_put fixed;
    fixed = good;
    fixed.upload = 0;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_part_put_entry, 32), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.bytes = 1048577;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_part_put_entry, 32), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.outcome = 8;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_part_put_entry, 32), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.part = 64;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_part_put_entry, 32), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.type = 8;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_part_put_entry, 32), EVCAT_OUT_OF_RANGE);
}

static void t_a_finished_has_exactly_its_length(ctest_t *test) {
    upload_finished fixed = {.starts = 4, .conn = 77, .upload = 1, .parts = 2};
    uint32_t len = 128;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_finished_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&upload_finished_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&upload_finished_entry, len + 1) != EVCAT_VALID);
    payload[31] = 1;
    CHECK_EQ_I64(test, verdict(&upload_finished_entry, len), EVCAT_NOT_ZERO);
}

static void t_a_finished_keeps_its_ranges(ctest_t *test) {
    upload_finished good = {.starts = 4, .conn = 77, .upload = 1, .parts = 2};
    upload_finished fixed;
    fixed = good;
    fixed.upload = 0;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_finished_entry, 128), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.outcome = 8;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_finished_entry, 128), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.type = 8;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_finished_entry, 128), EVCAT_OUT_OF_RANGE);
}

static void t_a_answer_has_exactly_its_length(ctest_t *test) {
    upload_answer fixed = {.starts = 4, .conn = 77, .status = 200};
    uint32_t len = 40;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_answer_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&upload_answer_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&upload_answer_entry, len + 1) != EVCAT_VALID);
    payload[35] = 1;
    CHECK_EQ_I64(test, verdict(&upload_answer_entry, len), EVCAT_NOT_ZERO);
}

static void t_a_answer_keeps_its_ranges(ctest_t *test) {
    upload_answer good = {.starts = 4, .conn = 77, .status = 200};
    upload_answer fixed;
    fixed = good;
    fixed.status = 199;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_answer_entry, 40), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.status = 600;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_answer_entry, 40), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.parts = 65;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_answer_entry, 40), EVCAT_OUT_OF_RANGE);
}

static void t_a_serve_has_exactly_its_length(ctest_t *test) {
    upload_serve fixed = {.starts = 4, .conn = 77, .media = 1, .type = UPLOAD_TYPE_JPEG, .store = UPLOAD_STORE_MEDIA, .parts = 2};
    uint32_t len = 96;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_serve_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&upload_serve_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&upload_serve_entry, len + 1) != EVCAT_VALID);
    payload[31] = 1;
    CHECK_EQ_I64(test, verdict(&upload_serve_entry, len), EVCAT_NOT_ZERO);
}

static void t_a_serve_keeps_its_ranges(ctest_t *test) {
    upload_serve good = {.starts = 4, .conn = 77, .media = 1, .type = UPLOAD_TYPE_JPEG, .store = UPLOAD_STORE_MEDIA, .parts = 2};
    upload_serve fixed;
    fixed = good;
    fixed.media = 0;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_serve_entry, 96), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.type = 0;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_serve_entry, 96), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.type = 8;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_serve_entry, 96), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.store = 0;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_serve_entry, 96), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.store = 3;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_serve_entry, 96), EVCAT_OUT_OF_RANGE);
}

static void t_a_sent_has_exactly_its_length(ctest_t *test) {
    upload_sent fixed = {.starts = 4, .conn = 77, .media = 1};
    uint32_t len = 32;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_sent_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&upload_sent_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&upload_sent_entry, len + 1) != EVCAT_VALID);
    payload[29] = 1;
    CHECK_EQ_I64(test, verdict(&upload_sent_entry, len), EVCAT_NOT_ZERO);
}

static void t_a_sent_keeps_its_ranges(ctest_t *test) {
    upload_sent good = {.starts = 4, .conn = 77, .media = 1};
    upload_sent fixed;
    fixed = good;
    fixed.media = 0;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_sent_entry, 32), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.outcome = 3;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_sent_entry, 32), EVCAT_OUT_OF_RANGE);
}

static void t_a_revoked_has_exactly_its_length(ctest_t *test) {
    upload_revoked fixed = {.starts = 4, .conn = 77};
    uint32_t len = 16;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_revoked_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&upload_revoked_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&upload_revoked_entry, len + 1) != EVCAT_VALID);
}

static void t_a_sweep_has_exactly_its_length(ctest_t *test) {
    upload_sweep fixed = {.starts = 4};
    uint32_t len = 8;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&upload_sweep_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&upload_sweep_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&upload_sweep_entry, len + 1) != EVCAT_VALID);
}

static void t_the_longest_tails_fit(ctest_t *test) {
    upload_asked asked = {.starts = 4, .conn = 77, .email_bytes = UPLOAD_EMAIL_MAX, .route = UPLOAD_ASK_EXPORT};
    upload_serve serve = {.starts = 4, .conn = 77, .media = 1, .type = UPLOAD_TYPE_MARKDOWN, .store = UPLOAD_STORE_EXPORTS, .parts = HASHES};
    place(&asked, sizeof asked);
    CHECK_EQ_I64(test, verdict(&upload_asked_entry, sizeof asked + UPLOAD_EMAIL_MAX), EVCAT_VALID);
    place(&serve, sizeof serve);
    CHECK_EQ_I64(test, verdict(&upload_serve_entry, sizeof serve + HASHES * UPLOAD_HASH_BYTES), EVCAT_VALID);
}

CTEST_SUITE("upload_payload",
            {"a_asked_has_exactly_its_length", t_a_asked_has_exactly_its_length},
            {"a_asked_keeps_its_ranges", t_a_asked_keeps_its_ranges},
            {"a_part_put_has_exactly_its_length", t_a_part_put_has_exactly_its_length},
            {"a_part_put_keeps_its_ranges", t_a_part_put_keeps_its_ranges},
            {"a_finished_has_exactly_its_length", t_a_finished_has_exactly_its_length},
            {"a_finished_keeps_its_ranges", t_a_finished_keeps_its_ranges},
            {"a_answer_has_exactly_its_length", t_a_answer_has_exactly_its_length},
            {"a_answer_keeps_its_ranges", t_a_answer_keeps_its_ranges},
            {"a_serve_has_exactly_its_length", t_a_serve_has_exactly_its_length},
            {"a_serve_keeps_its_ranges", t_a_serve_keeps_its_ranges},
            {"a_sent_has_exactly_its_length", t_a_sent_has_exactly_its_length},
            {"a_sent_keeps_its_ranges", t_a_sent_keeps_its_ranges},
            {"a_revoked_has_exactly_its_length", t_a_revoked_has_exactly_its_length},
            {"a_sweep_has_exactly_its_length", t_a_sweep_has_exactly_its_length},
            {"the_longest_tails_fit", t_the_longest_tails_fit})
