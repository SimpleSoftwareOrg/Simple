#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram_answer/instagram_answer.h"

typedef struct instagram_refusal_verdict_box {
    uint64_t lead;
    instagram_list_verdict value;
    unsigned char tail[16];
} instagram_refusal_verdict_box;

static instagram_parse_work instagram_refusal_list_work;
static instagram_refusal_verdict_box instagram_refusal_verdict_slot;
static const unsigned char instagram_refusal_verdict_tail[16] = "guard-tail-0003";

static void instagram_refusal_verdict_begin(void) {
    memset(&instagram_refusal_verdict_slot, 0, sizeof instagram_refusal_verdict_slot);
    instagram_refusal_verdict_slot.lead = 0xAAAABBBBCCCCDDDDULL;
    memcpy(instagram_refusal_verdict_slot.tail, instagram_refusal_verdict_tail,
           sizeof instagram_refusal_verdict_slot.tail);
}

static void instagram_refusal_verdict_guard(ctest_t *test) {
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.lead, 0xAAAABBBBCCCCDDDDULL);
    CHECK_EQ_MEM(test, instagram_refusal_verdict_slot.tail, sizeof instagram_refusal_verdict_slot.tail,
                 instagram_refusal_verdict_tail, 16);
}

static void instagram_refusal_list_call(core_str_t body, const instagram_check_target *target) {
    static instagram_check_target saved_target;
    instagram_refusal_verdict_begin();
    if (target != NULL) saved_target = *target;
    instagram_parse_list_body(body, target != NULL ? &saved_target : NULL, &instagram_refusal_list_work,
                              &instagram_refusal_verdict_slot.value);
}

static instagram_check_target instagram_refusal_target(int64_t start_utc, const char *prefix, size_t length) {
    instagram_check_target target;
    size_t keep = length <= INSTAGRAM_CHECK_PREFIX_BYTES ? length : INSTAGRAM_CHECK_PREFIX_BYTES;
    memset(&target, 0, sizeof target);
    target.has_target = 1;
    target.start_utc = start_utc;
    if (prefix != NULL && keep > 0) memcpy(target.prefix, prefix, keep);
    target.prefix_bytes = posting_media_to_u8(length);
    return target;
}

static core_str_t instagram_refusal_long_link_body(void) {
    static const char header[] =
        "{\"data\":[{\"id\":\"m_1\",\"caption\":\"Wanted\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\",\"permalink\":\"https://";
    static const char footer[] = "\"}]}";
    static char body[800];
    size_t header_len = strlen(header);
    size_t footer_len = strlen(footer);
    memcpy(body, header, header_len);
    memset(body + header_len, 'a', 520);
    memcpy(body + header_len + 520, footer, footer_len);
    return (core_str_t){body, header_len + 520 + footer_len};
}

static void t_refuse_list_body_empty(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(""), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 1);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_body_null_pointer(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call((core_str_t){NULL, 4}, &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 1);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_body_null_work(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_verdict_begin();
    instagram_parse_list_body(core_str_from_cstr("{\"data\":[]}"), &target, NULL,
                              &instagram_refusal_verdict_slot.value);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 1);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_target_absent(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    target.has_target = 0;
    instagram_refusal_list_call(core_str_from_cstr("{\"data\":[]}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_target_empty_prefix(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 0);
    instagram_refusal_list_call(core_str_from_cstr("{\"data\":[]}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_loop_error(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr("{\"data\":}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 1);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_duplicate_data(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr("{\"data\":[],\"data\":[]}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 1);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_error_key(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr("{\"error\":{}}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 1);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_data_scalar(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr("{\"data\":5}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 1);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_data_item_scalar(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr("{\"data\":[1]}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 1);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_item_field_number(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr("{\"data\":[{\"id\":5}]}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_item_field_object(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr("{\"data\":[{\"id\":{}}]}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_item_invalid_id(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"bad/id\",\"caption\":\"Wanted\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.remote_bytes, 0);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_item_id_over_max(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"0123456789012345678901234567890123456\",\"caption\":\"Wanted\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_item_duplicate_id(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\",\"id\":\"m_2\",\"caption\":\"Wanted\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_item_duplicate_time(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\",\"caption\":\"Wanted\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_item_duplicate_caption(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\",\"caption\":\"Wanted\",\"caption\":\"Wanted\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_item_missing_id(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"caption\":\"Wanted\",\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_item_missing_time(ctest_t *test) {
    static const char body[] = "{\"data\":[{\"id\":\"m_1\",\"caption\":\"Wanted\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_UNSURE);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_permalink_over_max(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(instagram_refusal_long_link_body(), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.permalink_bytes, 0);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_permalink_scheme(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\",\"caption\":\"Wanted\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\",\"permalink\":\"http://example.invalid/p\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.permalink_bytes, 0);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_caption_short_of_64(ctest_t *test) {
    static const char prefix[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\",\"caption\":\"short\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, prefix, 64);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_ABSENT);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_caption_mismatch_64(ctest_t *test) {
    static const char prefix[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\","
        "\"caption\":\"abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, prefix, 64);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_ABSENT);
    instagram_refusal_verdict_guard(test);
}

static void t_refuse_list_caption_mismatch_short(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\",\"caption\":\"WanteD\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_ABSENT);
    instagram_refusal_verdict_guard(test);
}

static void t_show_list_target_prefix_over_max(ctest_t *test) {
    static const char prefix[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\","
        "\"caption\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, prefix, 65);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_ABSENT);
    instagram_refusal_verdict_guard(test);
}

static void t_show_list_array_item_accepted(ctest_t *test) {
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr("{\"data\":[[]]}"), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_ABSENT);
    instagram_refusal_verdict_guard(test);
}

static void t_show_list_duplicate_permalink_accepted(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"m_1\",\"caption\":\"Wanted\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\","
        "\"permalink\":\"https://example.invalid/one\","
        "\"permalink\":\"https://example.invalid/two\"}]}";
    instagram_check_target target = instagram_refusal_target(1769889600, "Wanted", 6);
    instagram_refusal_list_call(core_str_from_cstr(body), &target);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, instagram_refusal_verdict_slot.value.permalink_bytes, 27);
    CHECK_EQ_MEM(test, instagram_refusal_verdict_slot.value.permalink, 27, "https://example.invalid/two", 27);
    instagram_refusal_verdict_guard(test);
}

CTEST_SUITE("instagram_refusal_list",
            {"refuse_list_body_empty", t_refuse_list_body_empty},
            {"refuse_list_body_null_pointer", t_refuse_list_body_null_pointer},
            {"refuse_list_body_null_work", t_refuse_list_body_null_work},
            {"refuse_list_target_absent", t_refuse_list_target_absent},
            {"refuse_list_target_empty_prefix", t_refuse_list_target_empty_prefix},
            {"refuse_list_loop_error", t_refuse_list_loop_error},
            {"refuse_list_duplicate_data", t_refuse_list_duplicate_data},
            {"refuse_list_error_key", t_refuse_list_error_key},
            {"refuse_list_data_scalar", t_refuse_list_data_scalar},
            {"refuse_list_data_item_scalar", t_refuse_list_data_item_scalar},
            {"refuse_list_item_field_number", t_refuse_list_item_field_number},
            {"refuse_list_item_field_object", t_refuse_list_item_field_object},
            {"refuse_list_item_invalid_id", t_refuse_list_item_invalid_id},
            {"refuse_list_item_id_over_max", t_refuse_list_item_id_over_max},
            {"refuse_list_item_duplicate_id", t_refuse_list_item_duplicate_id},
            {"refuse_list_item_duplicate_time", t_refuse_list_item_duplicate_time},
            {"refuse_list_item_duplicate_caption", t_refuse_list_item_duplicate_caption},
            {"refuse_list_item_missing_id", t_refuse_list_item_missing_id},
            {"refuse_list_item_missing_time", t_refuse_list_item_missing_time},
            {"refuse_list_permalink_over_max", t_refuse_list_permalink_over_max},
            {"refuse_list_permalink_scheme", t_refuse_list_permalink_scheme},
            {"refuse_list_caption_short_of_64", t_refuse_list_caption_short_of_64},
            {"refuse_list_caption_mismatch_64", t_refuse_list_caption_mismatch_64},
            {"refuse_list_caption_mismatch_short", t_refuse_list_caption_mismatch_short},
            {"show_list_target_prefix_over_max", t_show_list_target_prefix_over_max},
            {"show_list_array_item_accepted", t_show_list_array_item_accepted},
            {"show_list_duplicate_permalink_accepted", t_show_list_duplicate_permalink_accepted})
