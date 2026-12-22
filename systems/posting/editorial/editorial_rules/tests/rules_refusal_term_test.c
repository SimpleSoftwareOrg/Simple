#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

typedef struct rules_refusal_term_state_box {
    uint64_t lead;
    rules_state value;
    unsigned char tail[16];
} rules_refusal_term_state_box;

typedef struct rules_refusal_term_text_box {
    uint64_t lead;
    rules_text_answer value;
    unsigned char tail[16];
} rules_refusal_term_text_box;

static rules_refusal_term_state_box rules_refusal_term_state_slot;
static rules_refusal_term_state_box rules_refusal_term_state_snapshot;
static rules_refusal_term_text_box rules_refusal_term_text_slot;
static const unsigned char rules_refusal_term_state_tail[16] = "rules-term-grd01";
static const unsigned char rules_refusal_term_text_tail[16] = "rules-text-guard";

static void rules_refusal_term_state_begin(void) {
    memset(&rules_refusal_term_state_slot, 0xA5, sizeof rules_refusal_term_state_slot);
    rules_refusal_term_state_slot.lead = 0x2020303040405050ULL;
    memcpy(rules_refusal_term_state_slot.tail, rules_refusal_term_state_tail,
           sizeof rules_refusal_term_state_slot.tail);
    rules_state_init(&rules_refusal_term_state_slot.value);
}

static void rules_refusal_term_state_mark(void) {
    memcpy(&rules_refusal_term_state_snapshot, &rules_refusal_term_state_slot,
           sizeof rules_refusal_term_state_slot);
}

static void rules_refusal_term_state_guard(ctest_t *test) {
    CHECK_EQ_U64(test, rules_refusal_term_state_slot.lead, 0x2020303040405050ULL);
    CHECK_EQ_MEM(test, rules_refusal_term_state_slot.tail, sizeof rules_refusal_term_state_slot.tail,
                 rules_refusal_term_state_tail, sizeof rules_refusal_term_state_tail);
    CHECK_EQ_I64(test, memcmp(&rules_refusal_term_state_slot, &rules_refusal_term_state_snapshot,
                              sizeof rules_refusal_term_state_slot), 0);
}

static void rules_refusal_term_text_begin(void) {
    memset(&rules_refusal_term_text_slot, 0xA5, sizeof rules_refusal_term_text_slot);
    rules_refusal_term_text_slot.lead = 0x3030404050506060ULL;
    memcpy(rules_refusal_term_text_slot.tail, rules_refusal_term_text_tail,
           sizeof rules_refusal_term_text_slot.tail);
}

static void rules_refusal_term_text_edges(ctest_t *test) {
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.lead, 0x3030404050506060ULL);
    CHECK_EQ_MEM(test, rules_refusal_term_text_slot.tail, sizeof rules_refusal_term_text_slot.tail,
                 rules_refusal_term_text_tail, sizeof rules_refusal_term_text_tail);
}

static void rules_refusal_term_text_expect(ctest_t *test, uint64_t reason) {
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.allowed, 0);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.reason, reason);
    rules_refusal_term_text_edges(test);
}

static void t_refuse_apply_term_add_null_state(ctest_t *test) {
    static const uint8_t word[1] = {'a'};
    rules_refusal_term_state_begin();
    rules_refusal_term_state_mark();
    CHECK_EQ_U64(test, rules_apply_term_add(NULL, word, sizeof word), RULES_REFUSE_BAD_INPUT);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_apply_term_add_empty_length(ctest_t *test) {
    static const uint8_t word[1] = {'a'};
    rules_refusal_term_state_begin();
    rules_refusal_term_state_mark();
    CHECK_EQ_U64(test, rules_apply_term_add(&rules_refusal_term_state_slot.value, word, 0),
                 RULES_REFUSE_BAD_TERM);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_apply_term_add_null_bytes(ctest_t *test) {
    rules_refusal_term_state_begin();
    rules_refusal_term_state_mark();
    CHECK_EQ_U64(test, rules_apply_term_add(&rules_refusal_term_state_slot.value, NULL, 1),
                 RULES_REFUSE_BAD_TERM);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_apply_term_remove_null_state(ctest_t *test) {
    static const uint8_t word[1] = {'a'};
    rules_refusal_term_state_begin();
    rules_refusal_term_state_mark();
    CHECK_EQ_U64(test, rules_apply_term_remove(NULL, word, sizeof word), RULES_REFUSE_BAD_INPUT);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_apply_term_remove_empty_length(ctest_t *test) {
    static const uint8_t word[1] = {'a'};
    rules_refusal_term_state_begin();
    rules_refusal_term_state_mark();
    CHECK_EQ_U64(test, rules_apply_term_remove(&rules_refusal_term_state_slot.value, word, 0),
                 RULES_REFUSE_BAD_TERM);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_apply_term_remove_null_bytes(ctest_t *test) {
    rules_refusal_term_state_begin();
    rules_refusal_term_state_mark();
    CHECK_EQ_U64(test, rules_apply_term_remove(&rules_refusal_term_state_slot.value, NULL, 1),
                 RULES_REFUSE_BAD_TERM);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_apply_term_remove_nul_byte(ctest_t *test) {
    static const uint8_t with_nul[3] = {'a', 0, 'b'};
    rules_refusal_term_state_begin();
    rules_refusal_term_state_mark();
    CHECK_EQ_U64(test, rules_apply_term_remove(&rules_refusal_term_state_slot.value, with_nul,
                                              sizeof with_nul), RULES_REFUSE_BAD_TERM);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_apply_term_remove_too_long(ctest_t *test) {
    uint8_t word[65];
    rules_refusal_term_state_begin();
    memset(word, 'a', sizeof word);
    rules_refusal_term_state_mark();
    CHECK_EQ_U64(test, rules_apply_term_remove(&rules_refusal_term_state_slot.value, word, sizeof word),
                 RULES_REFUSE_TERM_TOO_LONG);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_apply_term_remove_invalid_utf8(ctest_t *test) {
    static const uint8_t bad_utf8[1] = {0xFF};
    rules_refusal_term_state_begin();
    rules_refusal_term_state_mark();
    CHECK_EQ_U64(test, rules_apply_term_remove(&rules_refusal_term_state_slot.value, bad_utf8,
                                              sizeof bad_utf8), RULES_REFUSE_INVALID_UTF8);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_check_text_null_state(ctest_t *test) {
    static const uint8_t text[1] = {'a'};
    rules_refusal_term_text_begin();
    rules_check_text(NULL, text, sizeof text, &rules_refusal_term_text_slot.value);
    rules_refusal_term_text_expect(test, RULES_REFUSE_BAD_INPUT);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.match_offset, 0);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.match_len, 0);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.term_len, 0);
}

static void t_refuse_check_text_null_bytes_positive_length(ctest_t *test) {
    rules_refusal_term_state_begin();
    rules_refusal_term_state_mark();
    rules_refusal_term_text_begin();
    rules_check_text(&rules_refusal_term_state_slot.value, NULL, 1, &rules_refusal_term_text_slot.value);
    rules_refusal_term_text_expect(test, RULES_REFUSE_INVALID_UTF8);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.match_offset, 0);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.term_len, 0);
    rules_refusal_term_state_guard(test);
}

static void t_refuse_check_post_text_null_state(ctest_t *test) {
    static const uint8_t text[1] = {'a'};
    rules_post_text_req request = {.bytes = text, .length = sizeof text, .channel = 1};
    rules_refusal_term_text_begin();
    rules_check_post_text(NULL, &request, &rules_refusal_term_text_slot.value);
    rules_refusal_term_text_expect(test, RULES_REFUSE_BAD_INPUT);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.match_offset, 0);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.term_len, 0);
}

static void t_refuse_check_post_text_null_request(ctest_t *test) {
    rules_refusal_term_state_begin();
    rules_refusal_term_text_begin();
    rules_check_post_text(&rules_refusal_term_state_slot.value, NULL, &rules_refusal_term_text_slot.value);
    rules_refusal_term_text_expect(test, RULES_REFUSE_BAD_INPUT);
}

static void t_refuse_check_post_text_bad_channel(ctest_t *test) {
    static const uint8_t text[1] = {'a'};
    rules_post_text_req request = {.bytes = text, .length = sizeof text, .channel = 0};
    rules_refusal_term_state_begin();
    rules_refusal_term_text_begin();
    rules_check_post_text(&rules_refusal_term_state_slot.value, &request, &rules_refusal_term_text_slot.value);
    rules_refusal_term_text_expect(test, RULES_REFUSE_BAD_CHANNEL);
    request.channel = 17;
    rules_refusal_term_text_begin();
    rules_check_post_text(&rules_refusal_term_state_slot.value, &request, &rules_refusal_term_text_slot.value);
    rules_refusal_term_text_expect(test, RULES_REFUSE_BAD_CHANNEL);
}

static void t_refuse_check_post_text_invalid_utf8(ctest_t *test) {
    static const uint8_t bad_utf8[1] = {0xFF};
    rules_post_text_req request = {.bytes = bad_utf8, .length = sizeof bad_utf8, .channel = 1};
    rules_refusal_term_state_begin();
    rules_refusal_term_text_begin();
    rules_check_post_text(&rules_refusal_term_state_slot.value, &request, &rules_refusal_term_text_slot.value);
    rules_refusal_term_text_expect(test, RULES_REFUSE_INVALID_UTF8);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.match_offset, 0);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.term_len, 0);
}

static void t_refuse_check_post_text_restricted_term(ctest_t *test) {
    static const uint8_t word[3] = {'b', 'a', 'd'};
    rules_post_text_req request = {.bytes = word, .length = sizeof word, .channel = 1};
    rules_refusal_term_state_begin();
    CHECK_EQ_U64(test, rules_apply_term_add(&rules_refusal_term_state_slot.value, word, sizeof word),
                 RULES_OK);
    rules_refusal_term_text_begin();
    rules_check_post_text(&rules_refusal_term_state_slot.value, &request, &rules_refusal_term_text_slot.value);
    rules_refusal_term_text_expect(test, RULES_REFUSE_RESTRICTED_TERM);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.match_offset, 0);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.match_len, 3);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.term_len, 3);
    CHECK_EQ_MEM(test, rules_refusal_term_text_slot.value.term, 3, word, sizeof word);
}

static void t_accept_check_post_text_nonzero_reserved(ctest_t *test) {
    static const uint8_t text[2] = {'o', 'k'};
    rules_post_text_req request = {.bytes = text, .length = sizeof text, .channel = 1};
    rules_refusal_term_state_begin();
    request.reserved[0] = 1;
    rules_refusal_term_text_begin();
    rules_check_post_text(&rules_refusal_term_state_slot.value, &request, &rules_refusal_term_text_slot.value);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.allowed, 1);
    CHECK_EQ_U64(test, rules_refusal_term_text_slot.value.reason, RULES_OK);
    rules_refusal_term_text_edges(test);
}

CTEST_SUITE("rules_refusal_term",
            {"refuse_apply_term_add_null_state", t_refuse_apply_term_add_null_state},
            {"refuse_apply_term_add_empty_length", t_refuse_apply_term_add_empty_length},
            {"refuse_apply_term_add_null_bytes", t_refuse_apply_term_add_null_bytes},
            {"refuse_apply_term_remove_null_state", t_refuse_apply_term_remove_null_state},
            {"refuse_apply_term_remove_empty_length", t_refuse_apply_term_remove_empty_length},
            {"refuse_apply_term_remove_null_bytes", t_refuse_apply_term_remove_null_bytes},
            {"refuse_apply_term_remove_nul_byte", t_refuse_apply_term_remove_nul_byte},
            {"refuse_apply_term_remove_too_long", t_refuse_apply_term_remove_too_long},
            {"refuse_apply_term_remove_invalid_utf8", t_refuse_apply_term_remove_invalid_utf8},
            {"refuse_check_text_null_state", t_refuse_check_text_null_state},
            {"refuse_check_text_null_bytes_positive_length", t_refuse_check_text_null_bytes_positive_length},
            {"refuse_check_post_text_null_state", t_refuse_check_post_text_null_state},
            {"refuse_check_post_text_null_request", t_refuse_check_post_text_null_request},
            {"refuse_check_post_text_bad_channel", t_refuse_check_post_text_bad_channel},
            {"refuse_check_post_text_invalid_utf8", t_refuse_check_post_text_invalid_utf8},
            {"refuse_check_post_text_restricted_term", t_refuse_check_post_text_restricted_term},
            {"accept_check_post_text_nonzero_reserved", t_accept_check_post_text_nonzero_reserved})
