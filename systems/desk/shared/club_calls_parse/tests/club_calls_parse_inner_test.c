#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/shared/club_calls_parse/club_calls_parse.h"
typedef struct ccp_test_inner_field {
    const char *name;
    const char *value;
} ccp_test_inner_field;
typedef struct ccp_test_inner_builder {
    char *buffer;
    size_t cap;
    size_t len;
    bool overflow;
} ccp_test_inner_builder;
typedef struct ccp_test_inner_hex_case {
    const char *name;
    const char *value;
    uint64_t has_ids;
} ccp_test_inner_hex_case;
typedef struct ccp_test_inner_images_case {
    const char *value;
    uint64_t detail;
} ccp_test_inner_images_case;
static _Alignas(8) unsigned char ccp_test_inner_scratch[8192];
static club_calls_done_arg ccp_test_inner_done;
static club_calls_job ccp_test_inner_job;
static char ccp_test_inner_text[20000];
static char ccp_test_inner_images_buf[2048];
static char ccp_test_inner_quoted_buf[9000];
static const ccp_test_inner_field ccp_test_inner_default_fields[] = {
    {"status", "\"job\""},
    {"job_id", "\"0102030405060708090a0b0c0d0e0f10\""},
    {"pub_id", "\"1112131415161718191a1b1c1d1e1f20\""},
    {"playbook_hash", "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\""},
    {"content_hash", "\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\""},
    {"lease_seq", "7"},
    {"lease_end_utc", "1700001000"},
    {"site_id", "3"},
    {"flags", "1"},
    {"text_hash", "\"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc\""},
    {"text_bytes", "120"},
    {"text_blob_hash", NULL},
    {"text", NULL},
    {"images", "[]"},
};
static void ccp_test_inner_builder_init(ccp_test_inner_builder *builder, char *buffer, size_t cap) {
    builder->buffer = buffer;
    builder->cap = cap;
    builder->len = 0u;
    builder->overflow = false;
}
static void ccp_test_inner_builder_add(ccp_test_inner_builder *builder, const char *text) {
    size_t size = strlen(text);
    if (builder->overflow || builder->len > builder->cap || size > builder->cap - builder->len) {
        builder->overflow = true;
        return;
    }
    memcpy(builder->buffer + builder->len, text, size);
    builder->len += size;
}
static void ccp_test_inner_builder_repeat(ccp_test_inner_builder *builder, char byte, size_t count) {
    if (builder->overflow || builder->len > builder->cap || count > builder->cap - builder->len) {
        builder->overflow = true;
        return;
    }
    memset(builder->buffer + builder->len, byte, count);
    builder->len += count;
}
static void ccp_test_inner_build(ccp_test_inner_builder *builder, const ccp_test_inner_field *fields, size_t count) {
    bool first = true;
    ccp_test_inner_builder_add(builder, "{");
    for (size_t index = 0u; index < count; index++) {
        if (fields[index].value == NULL) continue;
        if (!first) ccp_test_inner_builder_add(builder, ",");
        ccp_test_inner_builder_add(builder, "\"");
        ccp_test_inner_builder_add(builder, fields[index].name);
        ccp_test_inner_builder_add(builder, "\":");
        ccp_test_inner_builder_add(builder, fields[index].value);
        first = false;
    }
    ccp_test_inner_builder_add(builder, "}");
}
static size_t ccp_test_inner_default_copy(ccp_test_inner_field *fields, size_t cap) {
    size_t count = sizeof ccp_test_inner_default_fields / sizeof ccp_test_inner_default_fields[0];
    if (count > cap) return 0u;
    memcpy(fields, ccp_test_inner_default_fields, sizeof ccp_test_inner_default_fields);
    return count;
}
static bool ccp_test_inner_set(ccp_test_inner_field *fields, size_t count, const char *name, const char *value) {
    for (size_t index = 0u; index < count; index++) {
        if (strcmp(fields[index].name, name) == 0) {
            fields[index].value = value;
            return true;
        }
    }
    return false;
}
static size_t ccp_test_inner_append(ccp_test_inner_field *fields, size_t count, const char *name, const char *value) {
    if (count >= 24u) return count;
    fields[count].name = name;
    fields[count].value = value;
    return count + 1u;
}
static bool ccp_test_inner_parse(const char *text, size_t len, uint16_t operation) {
    club_calls_inner_in input = {.text = {text, len}, .scratch = ccp_test_inner_scratch,
                                 .scratch_cap = sizeof ccp_test_inner_scratch, .operation = operation};
    return club_calls_json_parse_inner(&input, &ccp_test_inner_done, &ccp_test_inner_job);
}
static bool ccp_test_inner_parse_cstr(const char *text, uint16_t operation) {
    return ccp_test_inner_parse(text, strlen(text), operation);
}
static bool ccp_test_inner_parse_fields(const ccp_test_inner_field *fields, size_t count, uint16_t operation) {
    ccp_test_inner_builder builder;
    ccp_test_inner_builder_init(&builder, ccp_test_inner_text, sizeof ccp_test_inner_text);
    ccp_test_inner_build(&builder, fields, count);
    if (builder.overflow) return false;
    return ccp_test_inner_parse(builder.buffer, builder.len, operation);
}
static bool ccp_test_inner_parse_override(const char *name, const char *value, uint16_t operation) {
    ccp_test_inner_field fields[24];
    size_t count = ccp_test_inner_default_copy(fields, 24u);
    if (!ccp_test_inner_set(fields, count, name, value)) return false;
    return ccp_test_inner_parse_fields(fields, count, operation);
}
static bool ccp_test_inner_parse_inline(const char *value) {
    ccp_test_inner_field fields[24];
    size_t count = ccp_test_inner_default_copy(fields, 24u);
    if (!ccp_test_inner_set(fields, count, "text_hash", NULL)) return false;
    if (!ccp_test_inner_set(fields, count, "text_bytes", NULL)) return false;
    if (!ccp_test_inner_set(fields, count, "text", value)) return false;
    return ccp_test_inner_parse_fields(fields, count, 1u);
}
static const char *ccp_test_inner_make_images(char *buffer, size_t cap, size_t count, const char *bytes_value) {
    ccp_test_inner_builder builder;
    if (cap == 0u) return NULL;
    ccp_test_inner_builder_init(&builder, buffer, cap - 1u);
    ccp_test_inner_builder_add(&builder, "[");
    for (size_t index = 0u; index < count; index++) {
        if (index != 0u) ccp_test_inner_builder_add(&builder, ",");
        ccp_test_inner_builder_add(&builder, "{\"hash\":\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\",\"bytes\":");
        ccp_test_inner_builder_add(&builder, bytes_value);
        ccp_test_inner_builder_add(&builder, "}");
    }
    ccp_test_inner_builder_add(&builder, "]");
    if (builder.overflow) return NULL;
    builder.buffer[builder.len] = '\0';
    return builder.buffer;
}
static const char *ccp_test_inner_make_quoted(char *buffer, size_t cap, size_t count) {
    ccp_test_inner_builder builder;
    if (cap == 0u) return NULL;
    ccp_test_inner_builder_init(&builder, buffer, cap - 1u);
    ccp_test_inner_builder_add(&builder, "\"");
    ccp_test_inner_builder_repeat(&builder, 'a', count);
    ccp_test_inner_builder_add(&builder, "\"");
    if (builder.overflow) return NULL;
    builder.buffer[builder.len] = '\0';
    return builder.buffer;
}
static void ccp_test_inner_expect_bad(ctest_t *test, const char *name, const char *value, uint64_t detail) {
    CHECK_EQ_U64(test, ccp_test_inner_parse_override(name, value, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 3u);
    CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, detail);
}
static void ccp_test_inner_expect_bad_with_ids(ctest_t *test, const char *name, const char *value, uint64_t detail) {
    ccp_test_inner_expect_bad(test, name, value, detail);
    CHECK_EQ_U64(test, ccp_test_inner_done.has_bad_ids, 1u);
}
static void ccp_test_inner_expect_bad_without_ids(ctest_t *test, const char *name, const char *value,
                                                  uint64_t detail) {
    ccp_test_inner_expect_bad(test, name, value, detail);
    CHECK_EQ_U64(test, ccp_test_inner_done.has_bad_ids, 0u);
}
static void ccp_test_inner_bad_hex_table(ctest_t *test, const ccp_test_inner_hex_case *cases, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        ccp_test_inner_expect_bad(test, cases[index].name, cases[index].value, 7u);
        CHECK_EQ_U64(test, ccp_test_inner_done.has_bad_ids, cases[index].has_ids);
    }
}
static void ccp_test_inner_status_none(ctest_t *test) {
    static const char none_body[] = "{\"status\":\"none\"}";
    static const char extra_body[] = "{\"status\":\"none\",\"extra\":1}";
    CHECK_EQ_U64(test, ccp_test_inner_parse_cstr(none_body, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, 0u);
    CHECK_EQ_U64(test, ccp_test_inner_done.lease_seq, 0u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_cstr(extra_body, 1u), 0u);
}
static void ccp_test_inner_status_job(ctest_t *test) {
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("status", "\"job\"", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_done.lease_seq, 7u);
    CHECK_EQ_I64(test, ccp_test_inner_done.lease_end_utc, 1700001000);
    CHECK_EQ_U64(test, ccp_test_inner_job.lease_seq, 7u);
    CHECK_EQ_I64(test, ccp_test_inner_job.lease_end_utc, 1700001000);
    CHECK_EQ_U64(test, ccp_test_inner_job.site_id, 3u);
    CHECK_EQ_U64(test, ccp_test_inner_job.flags, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.text_bytes, 120u);
    CHECK_EQ_U64(test, ccp_test_inner_job.has_text_blob, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.image_count, 0u);
    CHECK_EQ_MEM(test, ccp_test_inner_job.text_blob_hash, 32u, ccp_test_inner_job.text_hash, 32u);
    CHECK_EQ_MEM(test, ccp_test_inner_done.job_id, 16u, ccp_test_inner_job.job_id, 16u);
    CHECK_EQ_U64(test, ccp_test_inner_job.job_id[0], 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.job_id[15], 16u);
    CHECK_EQ_U64(test, ccp_test_inner_job.pub_id[0], 17u);
    CHECK_EQ_U64(test, ccp_test_inner_job.playbook_hash[0], 170u);
}
static void ccp_test_inner_status_refusals(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"status\":\"lease_lost\"}",
        "{\"status\":\"job_unknown\"}",
        "{\"status\":\"not_allowed\"}",
    };
    static const uint64_t verdicts[] = {5u, 6u, 7u};
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK_EQ_U64(test, ccp_test_inner_parse_cstr(bodies[index], 2u), 1u);
        CHECK_EQ_U64(test, ccp_test_inner_done.verdict, verdicts[index]);
        CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, 0u);
    }
}
static void ccp_test_inner_status_ok(ctest_t *test) {
    static const char ok_body[] = "{\"status\":\"ok\"}";
    static const char renew_body[] = "{\"status\":\"ok\",\"lease_end_utc\":1700009000}";
    CHECK_EQ_U64(test, ccp_test_inner_parse_cstr(ok_body, 2u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 4u);
    CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, 0u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_cstr(renew_body, 3u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 8u);
    CHECK_EQ_I64(test, ccp_test_inner_done.lease_end_utc, 1700009000);
    CHECK_EQ_U64(test, ccp_test_inner_parse_cstr(ok_body, 3u), 0u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_cstr(renew_body, 2u), 0u);
}
static void ccp_test_inner_status_rejections(ctest_t *test) {
    static const char *const bodies[] = {
        "{\"status\":\"ok\"}",
        "{\"status\":\"bogus\"}",
        "{\"status\":7}",
        "{}",
        "{\"status\":\"job\"",
        "not json",
    };
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK_EQ_U64(test, ccp_test_inner_parse_cstr(bodies[index], 1u), 0u);
        CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 0u);
    }
    CHECK_EQ_U64(test, ccp_test_inner_parse_cstr("{\"status\":\"bogus\"}", 2u), 0u);
}
static void ccp_test_inner_bad_hex_in_each_hash_field(ctest_t *test) {
    static const ccp_test_inner_hex_case cases[] = {
        {"job_id", "\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"", 0u},
        {"pub_id", "\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"", 1u},
        {"playbook_hash", "\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"", 1u},
        {"content_hash", "\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"", 1u},
        {"text_hash", "\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"", 1u},
        {"text_blob_hash", "\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"", 1u},
        {"job_id", "\"00\"", 0u},
        {"pub_id", "\"00\"", 1u},
        {"playbook_hash", "\"00\"", 1u},
        {"content_hash", "\"00\"", 1u},
        {"text_hash", "\"00\"", 1u},
        {"text_blob_hash", "\"00\"", 1u},
    };
    ccp_test_inner_bad_hex_table(test, cases, sizeof cases / sizeof cases[0]);
}
static void ccp_test_inner_hash_zero_and_case_rules(ctest_t *test) {
    static const char zeros16[] = "\"00000000000000000000000000000000\"";
    static const char zeros32[] = "\"0000000000000000000000000000000000000000000000000000000000000000\"";
    static const char upper16[] = "\"0102030405060708090A0B0C0D0E0F10\"";
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("playbook_hash", zeros32, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("content_hash", zeros32, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("text_hash", zeros32, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("job_id", upper16, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.job_id[9], 10u);
    ccp_test_inner_expect_bad_without_ids(test, "job_id", zeros16, 3u);
    ccp_test_inner_expect_bad_with_ids(test, "pub_id", zeros16, 3u);
    ccp_test_inner_expect_bad_with_ids(test, "text_blob_hash", zeros32, 3u);
}
static void ccp_test_inner_lease_seq_edges(ctest_t *test) {
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("lease_seq", "1", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.lease_seq, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.lease_seq, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("lease_seq", "9223372036854775807", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.lease_seq, 9223372036854775807ULL);
    CHECK_EQ_U64(test, ccp_test_inner_done.lease_seq, 9223372036854775807ULL);
    ccp_test_inner_expect_bad_without_ids(test, "lease_seq", "0", 3u);
    ccp_test_inner_expect_bad_without_ids(test, "lease_seq", "9223372036854775808", 3u);
    ccp_test_inner_expect_bad_without_ids(test, "lease_seq", "-1", 3u);
    ccp_test_inner_expect_bad_without_ids(test, "lease_seq", "1.5", 3u);
    ccp_test_inner_expect_bad_without_ids(test, "lease_seq", "\"7\"", 3u);
}
static void ccp_test_inner_lease_end_utc_edges(ctest_t *test) {
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("lease_end_utc", "1", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_I64(test, ccp_test_inner_job.lease_end_utc, 1);
    CHECK_EQ_I64(test, ccp_test_inner_done.lease_end_utc, 1);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("lease_end_utc", "9223372036854775807", 1u), 1u);
    CHECK_EQ_I64(test, ccp_test_inner_job.lease_end_utc, 9223372036854775807LL);
    ccp_test_inner_expect_bad_with_ids(test, "lease_end_utc", "0", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "lease_end_utc", "-1", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "lease_end_utc", "9223372036854775808", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "lease_end_utc", "-9223372036854775808", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "lease_end_utc", "\"1\"", 3u);
}
static void ccp_test_inner_site_id_edges(ctest_t *test) {
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("site_id", "1", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.site_id, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("site_id", "65535", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.site_id, 65535u);
    ccp_test_inner_expect_bad_with_ids(test, "site_id", "0", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "site_id", "65536", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "site_id", "-1", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "site_id", "\"1\"", 3u);
}
static void ccp_test_inner_flags_edges(ctest_t *test) {
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("flags", "0", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.flags, 0u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("flags", "3", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.flags, 3u);
    ccp_test_inner_expect_bad_with_ids(test, "flags", "4", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "flags", "-1", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "flags", "\"0\"", 3u);
}
static void ccp_test_inner_text_bytes_edges(ctest_t *test) {
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("text_bytes", "0", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.text_bytes, 0u);
    CHECK_EQ_U64(test, ccp_test_inner_job.has_text_blob, 0u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("text_bytes", "8192", 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.text_bytes, 8192u);
    CHECK_EQ_U64(test, ccp_test_inner_job.has_text_blob, 1u);
    ccp_test_inner_expect_bad_with_ids(test, "text_bytes", "8193", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "text_bytes", "-1", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "text_bytes", "\"0\"", 3u);
}
static void ccp_test_inner_images_count_edges(ctest_t *test) {
    const char *images = ccp_test_inner_make_images(ccp_test_inner_images_buf, sizeof ccp_test_inner_images_buf, 0u, "1");
    CHECK_EQ_U64(test, images != NULL, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("images", images, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.image_count, 0u);
    images = ccp_test_inner_make_images(ccp_test_inner_images_buf, sizeof ccp_test_inner_images_buf, 4u, "1");
    CHECK_EQ_U64(test, images != NULL, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("images", images, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.image_count, 4u);
    CHECK_EQ_U64(test, ccp_test_inner_job.images[0].byte_len, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.images[3].byte_len, 1u);
    images = ccp_test_inner_make_images(ccp_test_inner_images_buf, sizeof ccp_test_inner_images_buf, 5u, "1");
    CHECK_EQ_U64(test, images != NULL, 1u);
    ccp_test_inner_expect_bad_with_ids(test, "images", images, 3u);
}
static void ccp_test_inner_images_field_edges(ctest_t *test) {
    static const ccp_test_inner_images_case cases[] = {
        {"[{\"hash\":\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\",\"bytes\":1}]", 7u},
        {"[{\"hash\":\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\"}]", 2u},
        {"[{\"bytes\":1}]", 2u},
        {"[{\"hash\":\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\",\"bytes\":1,\"extra\":1}]", 4u},
        {"[{\"hash\":\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\","
         "\"hash\":\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\",\"bytes\":1}]", 7u},
        {"[{\"hash\":\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\",\"bytes\":1,\"bytes\":1}]", 3u},
        {"[{\"hash\":\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\",\"bytes\":\"1\"}]", 3u},
    };
    const char *images = ccp_test_inner_make_images(ccp_test_inner_images_buf, sizeof ccp_test_inner_images_buf, 1u, "16777216");
    CHECK_EQ_U64(test, images != NULL, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("images", images, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.images[0].byte_len, 16777216u);
    CHECK_EQ_U64(test, ccp_test_inner_job.images[0].blob_hash[0], 221u);
    images = ccp_test_inner_make_images(ccp_test_inner_images_buf, sizeof ccp_test_inner_images_buf, 1u, "0");
    CHECK_EQ_U64(test, images != NULL, 1u);
    ccp_test_inner_expect_bad_with_ids(test, "images", images, 3u);
    images = ccp_test_inner_make_images(ccp_test_inner_images_buf, sizeof ccp_test_inner_images_buf, 1u, "16777217");
    CHECK_EQ_U64(test, images != NULL, 1u);
    ccp_test_inner_expect_bad_with_ids(test, "images", images, 3u);
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        ccp_test_inner_expect_bad_with_ids(test, "images", cases[index].value, cases[index].detail);
    }
}
static void ccp_test_inner_inline_text_accepts_and_hashes(ctest_t *test) {
    static const char inline_text[] = "\"fake venue event copy\"";
    uint8_t expected_hash[32];
    CHECK_EQ_U64(test, sha256_of("fake venue event copy", 21u, expected_hash), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_inline(inline_text), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.text_bytes, 21u);
    CHECK_EQ_U64(test, ccp_test_inner_job.has_text_blob, 0u);
    CHECK_EQ_MEM(test, ccp_test_inner_job.text_hash, 32u, expected_hash, 32u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_inline("\"\""), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.text_bytes, 0u);
}
static void ccp_test_inner_inline_text_length_edges(ctest_t *test) {
    const char *quoted = ccp_test_inner_make_quoted(ccp_test_inner_quoted_buf, sizeof ccp_test_inner_quoted_buf, 8192u);
    CHECK_EQ_U64(test, quoted != NULL, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_inline(quoted), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.text_bytes, 8192u);
    quoted = ccp_test_inner_make_quoted(ccp_test_inner_quoted_buf, sizeof ccp_test_inner_quoted_buf, 8193u);
    CHECK_EQ_U64(test, quoted != NULL, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_parse_inline(quoted), 0u);
    ccp_test_inner_expect_bad_with_ids(test, "text", "5", 3u);
}
static void ccp_test_inner_text_reference_and_blob_rules(ctest_t *test) {
    static const char blob_hash[] = "\"eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee\"";
    CHECK_EQ_U64(test, ccp_test_inner_parse_override("text_blob_hash", blob_hash, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 2u);
    CHECK_EQ_U64(test, ccp_test_inner_job.has_text_blob, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_job.text_blob_hash[0], 238u);
    CHECK_EQ_U64(test, ccp_test_inner_job.text_blob_hash[31], 238u);
    ccp_test_inner_expect_bad_with_ids(test, "text_bytes", NULL, 2u);
    ccp_test_inner_expect_bad_with_ids(test, "text_hash", NULL, 2u);
}
static void ccp_test_inner_mixed_text_rejected(ctest_t *test) {
    ccp_test_inner_field fields[24];
    size_t count = ccp_test_inner_default_copy(fields, 24u);
    count = ccp_test_inner_append(fields, count, "text", "\"hi\"");
    CHECK_EQ_U64(test, ccp_test_inner_parse_fields(fields, count, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 3u);
    CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, 2u);
    count = ccp_test_inner_default_copy(fields, 24u);
    if (!ccp_test_inner_set(fields, count, "text_hash", NULL)) return;
    if (!ccp_test_inner_set(fields, count, "text_bytes", NULL)) return;
    if (!ccp_test_inner_set(fields, count, "text", "\"hi\"")) return;
    count = ccp_test_inner_append(fields, count, "text_blob_hash",
        "\"eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee\"");
    CHECK_EQ_U64(test, ccp_test_inner_parse_fields(fields, count, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 3u);
    CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, 2u);
}
static void ccp_test_inner_unknown_field(ctest_t *test) {
    ccp_test_inner_field fields[24];
    size_t count = ccp_test_inner_default_copy(fields, 24u);
    count = ccp_test_inner_append(fields, count, "extra", "1");
    CHECK_EQ_U64(test, ccp_test_inner_parse_fields(fields, count, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 3u);
    CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, 4u);
    CHECK_EQ_U64(test, ccp_test_inner_done.has_bad_ids, 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.lease_seq, 7u);
}
static void ccp_test_inner_duplicate_fields(ctest_t *test) {
    ccp_test_inner_field fields[24];
    size_t count = ccp_test_inner_default_copy(fields, 24u);
    count = ccp_test_inner_append(fields, count, "job_id", "\"2102030405060708090a0b0c0d0e0f10\"");
    CHECK_EQ_U64(test, ccp_test_inner_parse_fields(fields, count, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.verdict, 3u);
    CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, 5u);
    CHECK_EQ_U64(test, ccp_test_inner_done.has_bad_ids, 0u);
    count = ccp_test_inner_default_copy(fields, 24u);
    count = ccp_test_inner_append(fields, count, "lease_seq", "8");
    CHECK_EQ_U64(test, ccp_test_inner_parse_fields(fields, count, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, 5u);
    CHECK_EQ_U64(test, ccp_test_inner_done.has_bad_ids, 0u);
    count = ccp_test_inner_default_copy(fields, 24u);
    count = ccp_test_inner_append(fields, count, "flags", "0");
    CHECK_EQ_U64(test, ccp_test_inner_parse_fields(fields, count, 1u), 1u);
    CHECK_EQ_U64(test, ccp_test_inner_done.bad_detail, 5u);
    CHECK_EQ_U64(test, ccp_test_inner_done.has_bad_ids, 1u);
}
static void ccp_test_inner_missing_and_type_errors(ctest_t *test) {
    ccp_test_inner_expect_bad_with_ids(test, "flags", NULL, 2u);
    ccp_test_inner_expect_bad_with_ids(test, "images", NULL, 2u);
    ccp_test_inner_expect_bad_without_ids(test, "job_id", NULL, 2u);
    ccp_test_inner_expect_bad_with_ids(test, "site_id", "\"3\"", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "flags", "true", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "lease_end_utc", "null", 3u);
    ccp_test_inner_expect_bad_with_ids(test, "images", "{}", 6u);
    ccp_test_inner_expect_bad_with_ids(test, "text", "5", 3u);
}
CTEST_SUITE("club_calls_parse_inner",
            {"inner_status_none", ccp_test_inner_status_none},
            {"inner_status_job", ccp_test_inner_status_job},
            {"inner_status_refusals", ccp_test_inner_status_refusals},
            {"inner_status_ok", ccp_test_inner_status_ok},
            {"inner_status_rejections", ccp_test_inner_status_rejections},
            {"inner_bad_hex_in_each_hash_field", ccp_test_inner_bad_hex_in_each_hash_field},
            {"inner_hash_zero_and_case_rules", ccp_test_inner_hash_zero_and_case_rules},
            {"inner_lease_seq_edges", ccp_test_inner_lease_seq_edges},
            {"inner_lease_end_utc_edges", ccp_test_inner_lease_end_utc_edges},
            {"inner_site_id_edges", ccp_test_inner_site_id_edges},
            {"inner_flags_edges", ccp_test_inner_flags_edges},
            {"inner_text_bytes_edges", ccp_test_inner_text_bytes_edges},
            {"inner_images_count_edges", ccp_test_inner_images_count_edges},
            {"inner_images_field_edges", ccp_test_inner_images_field_edges},
            {"inner_inline_text_accepts_and_hashes", ccp_test_inner_inline_text_accepts_and_hashes},
            {"inner_inline_text_length_edges", ccp_test_inner_inline_text_length_edges},
            {"inner_text_reference_and_blob_rules", ccp_test_inner_text_reference_and_blob_rules},
            {"inner_mixed_text_rejected", ccp_test_inner_mixed_text_rejected},
            {"inner_unknown_field", ccp_test_inner_unknown_field},
            {"inner_duplicate_fields", ccp_test_inner_duplicate_fields},
            {"inner_missing_and_type_errors", ccp_test_inner_missing_and_type_errors})
