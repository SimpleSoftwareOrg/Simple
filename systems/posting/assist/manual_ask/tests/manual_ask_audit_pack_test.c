#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "manual_ask_audit_helpers.h"

static manual_ask_bench manual_ask_audit_pack_bench;
static const manual_ask_audit_expect manual_ask_audit_pack_bad_args = {
    .reply = "invalid_argument", .outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS
};
static const manual_ask_audit_expect manual_ask_audit_pack_bad_content = {
    .reply = "bad_content", .outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_BAD_CONTENT
};

static void manual_ask_audit_pack_refuse(ctest_t *test, const char *args,
                                         const manual_ask_audit_expect *spec) {
    manual_ask_bench_call call = {.tool = 9u, .caller = CALL_CALLER_PERSON,
                                  .person = MANUAL_ASK_BENCH_EDITOR, .args = args};
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_pack_bench, &call, spec);
}

static void manual_ask_audit_pack_allow(ctest_t *test, const char *args) {
    manual_ask_audit_expect spec = {.outputs = 2u, .outcome = ASSIST_AUDIT_ALLOWED,
                                    .reason = MANUAL_ASK_REASON_OK};
    manual_ask_bench_call call = {.tool = 9u, .caller = CALL_CALLER_PERSON,
                                  .person = MANUAL_ASK_BENCH_EDITOR, .args = args};
    manual_ask_audit_helpers_check_allowed(test, &manual_ask_audit_pack_bench, &call, &spec);
}

static bool manual_ask_audit_pack_seed(const char *text, uint8_t approved,
                                       uint8_t pub_id[ASSIST_ID_BYTES], uint8_t post_id[ASSIST_ID_BYTES]) {
    manual_ask_bench_pack_spec spec = {.num = 11u, .channel = 6u, .approved = approved,
                                       .due_utc = 1800000200, .text = text, .site_name = "board"};
    return manual_ask_bench_seed_pack(&spec, pub_id, post_id);
}

static const char *manual_ask_audit_pack_args(const uint8_t pub_id[ASSIST_ID_BYTES]) {
    static char args[80];
    char hex[33];
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"}", hex);
    return args;
}

static posting_content_pub *manual_ask_audit_pack_find_pub(const uint8_t pub_id[ASSIST_ID_BYTES]) {
    posting_content_state *content = manual_ask_bench_content();
    for (uint32_t idx = 0u; idx < POSTING_CONTENT_PUBS_CAP; idx++) {
        if (content->pubs[idx].used != 0u && memcmp(content->pubs[idx].pub_id, pub_id, ASSIST_ID_BYTES) == 0) {
            return &content->pubs[idx];
        }
    }
    return NULL;
}

static manual_open_pack *manual_ask_audit_pack_find_open(void) {
    manual_state *manual = manual_ask_bench_manual();
    for (uint32_t idx = 0u; idx < MANUAL_OPEN_CAP; idx++) {
        if (manual->open_packs[idx].state == MANUAL_PACK_OPEN) return &manual->open_packs[idx];
    }
    return NULL;
}

static void t_manual_ask_audit_pack_missing_pub_id_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{}", &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_pub_id_wrong_type_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{\"pub_id\":7}", &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_duplicate_pub_id_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test,
        "{\"pub_id\":\"11111111111111111111111111111111\","
        "\"pub_id\":\"22222222222222222222222222222222\"}", &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_unknown_key_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{\"pub_id\":\"11111111111111111111111111111111\",\"other\":1}",
                                 &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_pub_id_empty_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{\"pub_id\":\"\"}", &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_pub_id_31_chars_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{\"pub_id\":\"1111111111111111111111111111111\"}",
                                 &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_pub_id_33_chars_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{\"pub_id\":\"111111111111111111111111111111111\"}",
                                 &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_pub_id_non_hex_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{\"pub_id\":\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"}",
                                 &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_pub_id_uppercase_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{\"pub_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}",
                                 &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_pub_id_all_zero_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{\"pub_id\":\"00000000000000000000000000000000\"}",
                                 &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_invalid_json_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "{\"pub_id\":", &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_non_object_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    manual_ask_audit_pack_refuse(test, "null", &manual_ask_audit_pack_bad_args);
}

static void t_manual_ask_audit_pack_not_found_refused(ctest_t *test) {
    manual_ask_audit_expect spec = {.reply = "not_found", .outcome = ASSIST_AUDIT_NOT_FOUND,
                                    .reason = MANUAL_ASK_REASON_NOT_FOUND};
    uint8_t pub_id[ASSIST_ID_BYTES];
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    memset(pub_id, 0x11, sizeof pub_id);
    manual_ask_audit_pack_refuse(test, manual_ask_audit_pack_args(pub_id), &spec);
}

static void t_manual_ask_audit_pack_bad_content_lookup_failed(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    posting_content_pub *pub;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    CHECK(test, manual_ask_audit_pack_seed("Body", 1u, pub_id, post_id));
    pub = manual_ask_audit_pack_find_pub(pub_id);
    CHECK(test, pub != NULL);
    pub->used = 0u;
    manual_ask_audit_pack_refuse(test, manual_ask_audit_pack_args(pub_id), &manual_ask_audit_pack_bad_content);
}

static void t_manual_ask_audit_pack_bad_content_unapproved(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    CHECK(test, manual_ask_audit_pack_seed("Body", 0u, pub_id, post_id));
    manual_ask_audit_pack_refuse(test, manual_ask_audit_pack_args(pub_id), &manual_ask_audit_pack_bad_content);
}

static void t_manual_ask_audit_pack_bad_content_revision_mismatch(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    manual_open_pack *pack;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    CHECK(test, manual_ask_audit_pack_seed("Body", 1u, pub_id, post_id));
    pack = manual_ask_audit_pack_find_open();
    CHECK(test, pack != NULL);
    pack->revision = 2u;
    manual_ask_audit_pack_refuse(test, manual_ask_audit_pack_args(pub_id), &manual_ask_audit_pack_bad_content);
}

static void t_manual_ask_audit_pack_bad_content_post_id_mismatch(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    manual_open_pack *pack;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    CHECK(test, manual_ask_audit_pack_seed("Body", 1u, pub_id, post_id));
    pack = manual_ask_audit_pack_find_open();
    CHECK(test, pack != NULL);
    pack->post_id[0] = (uint8_t)(pack->post_id[0] ^ 0xFFu);
    manual_ask_audit_pack_refuse(test, manual_ask_audit_pack_args(pub_id), &manual_ask_audit_pack_bad_content);
}

static void t_manual_ask_audit_pack_bad_content_approval_hash_mismatch(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    manual_open_pack *pack;
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    CHECK(test, manual_ask_audit_pack_seed("Body", 1u, pub_id, post_id));
    pack = manual_ask_audit_pack_find_open();
    CHECK(test, pack != NULL);
    pack->approval_hash[0] = (uint8_t)(pack->approval_hash[0] ^ 0xFFu);
    manual_ask_audit_pack_refuse(test, manual_ask_audit_pack_args(pub_id), &manual_ask_audit_pack_bad_content);
}

static void t_manual_ask_audit_pack_empty_text_accepted_without_blob(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_pack_bench));
    CHECK(test, manual_ask_audit_pack_seed("", 1u, pub_id, post_id));
    manual_ask_audit_pack_allow(test, manual_ask_audit_pack_args(pub_id));
    CHECK_EQ_U64(test, manual_ask_bench_count(&manual_ask_audit_pack_bench, ASSIST_IO_BLOB_PART), 0u);
    CHECK_EQ_U64(test, manual_ask_bench_count(&manual_ask_audit_pack_bench, ASSIST_IO_BLOB_CLOSE), 0u);
    CHECK(test, strstr(manual_ask_audit_pack_bench.reply_text, "\"text_bytes\":0") != NULL);
}

CTEST_SUITE("manual_ask_audit_pack",
            {"missing_pub_id_refused", t_manual_ask_audit_pack_missing_pub_id_refused},
            {"pub_id_wrong_type_refused", t_manual_ask_audit_pack_pub_id_wrong_type_refused},
            {"duplicate_pub_id_refused", t_manual_ask_audit_pack_duplicate_pub_id_refused},
            {"unknown_key_refused", t_manual_ask_audit_pack_unknown_key_refused},
            {"pub_id_empty_refused", t_manual_ask_audit_pack_pub_id_empty_refused},
            {"pub_id_31_chars_refused", t_manual_ask_audit_pack_pub_id_31_chars_refused},
            {"pub_id_33_chars_refused", t_manual_ask_audit_pack_pub_id_33_chars_refused},
            {"pub_id_non_hex_refused", t_manual_ask_audit_pack_pub_id_non_hex_refused},
            {"pub_id_uppercase_refused", t_manual_ask_audit_pack_pub_id_uppercase_refused},
            {"pub_id_all_zero_refused", t_manual_ask_audit_pack_pub_id_all_zero_refused},
            {"invalid_json_refused", t_manual_ask_audit_pack_invalid_json_refused},
            {"non_object_refused", t_manual_ask_audit_pack_non_object_refused},
            {"not_found_refused", t_manual_ask_audit_pack_not_found_refused},
            {"bad_content_lookup_failed", t_manual_ask_audit_pack_bad_content_lookup_failed},
            {"bad_content_unapproved", t_manual_ask_audit_pack_bad_content_unapproved},
            {"bad_content_revision_mismatch", t_manual_ask_audit_pack_bad_content_revision_mismatch},
            {"bad_content_post_id_mismatch", t_manual_ask_audit_pack_bad_content_post_id_mismatch},
            {"bad_content_approval_hash_mismatch", t_manual_ask_audit_pack_bad_content_approval_hash_mismatch},
            {"empty_text_accepted_without_blob", t_manual_ask_audit_pack_empty_text_accepted_without_blob})
