#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/assist/manual_ask/tests/manual_ask_bench.h"

static manual_ask_bench bench;
static unsigned char blob_buf[8192];
static char posted_url_out[ASSIST_URL_MAX];

static void manual_ask_actions_t_list_oldest_first_and_small(ctest_t *test) {
    uint8_t pub_first[ASSIST_ID_BYTES], post_first[ASSIST_ID_BYTES];
    uint8_t pub_second[ASSIST_ID_BYTES], post_second[ASSIST_ID_BYTES];
    char hex_first[33], hex_second[33];
    const char *pos_first, *pos_second;
    manual_ask_bench_pack_spec first = {.num = 1u, .channel = 6u, .approved = 1u,
                                        .due_utc = 1800000100, .text = "First text", .site_name = "board"};
    manual_ask_bench_pack_spec second = {.num = 2u, .channel = 6u, .approved = 1u,
                                         .due_utc = 1800000050, .text = "Second text", .site_name = "board"};
    manual_ask_bench_call call = {.tool = 8u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_EDITOR,
                                  .args = "{\"limit\":2}"};
    CHECK(test, manual_ask_bench_open(&bench));
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
    CHECK(test, manual_ask_bench_seed_pack(&first, pub_first, post_first));
    CHECK(test, manual_ask_bench_seed_pack(&second, pub_second, post_second));
    CHECK_EQ_U64(test, manual_open_count(manual_ask_bench_manual()), 2u);
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 0u);
    CHECK_EQ_U64(test, manual_open_count(manual_ask_bench_manual()), 2u);
    CHECK_EQ_U64(test, manual_ask_bench_manual()->unapplied, 0u);
    manual_ask_bench_hex(pub_first, ASSIST_ID_BYTES, hex_first);
    manual_ask_bench_hex(pub_second, ASSIST_ID_BYTES, hex_second);
    pos_first = strstr(bench.reply_text, hex_first);
    pos_second = strstr(bench.reply_text, hex_second);
    CHECK(test, pos_first != NULL && pos_second != NULL && pos_second < pos_first);
    CHECK(test, strstr(bench.reply_text, "First text") == NULL);
    CHECK(test, manual_ask_bench_records_valid(&bench));
}

static void check_the_text_and_limits(ctest_t *test, const char *reply) {
    CHECK(test, strstr(reply, "\ntext:\nUnique manual post body copy") != NULL);
    CHECK(test, strstr(reply, "\"title_max_chars\":0,\"text_max_chars\":0") != NULL);
}

static void manual_ask_actions_t_pack_shows_the_text_and_keeps_the_blob(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES], post_id[ASSIST_ID_BYTES], digest[32];
    char pub_hex[33], digest_hex[65], args[96];
    static const char body[] = "Unique manual post body copy";
    io_blob_part part;
    uint32_t part_len = 0u;
    manual_ask_bench_pack_spec spec = {.num = 3u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000200, .text = body, .site_name = "manual-site"};
    manual_ask_bench_call call = {.tool = 9u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_EDITOR};
    CHECK(test, manual_ask_bench_open(&bench));
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
    CHECK(test, manual_ask_bench_seed_pack(&spec, pub_id, post_id));
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, pub_hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"}", pub_hex);
    call.args = args;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 0u);
    CHECK_EQ_U64(test, manual_open_count(manual_ask_bench_manual()), 1u);
    CHECK_EQ_U64(test, manual_ask_bench_manual()->unapplied, 0u);
    check_the_text_and_limits(test, bench.reply_text);
    CHECK(test, strstr(bench.reply_text, "\"site\":\"manual-site\"") != NULL);
    CHECK(test, strstr(bench.reply_text, "\"checklist\":[1,3,4]") != NULL);
    CHECK(test, sha256_of(body, sizeof body - 1u, digest));
    manual_ask_bench_hex(digest, 32u, digest_hex);
    CHECK(test, strstr(bench.reply_text, digest_hex) != NULL);
    CHECK(test, manual_ask_bench_blob_part(&bench, &part, blob_buf, &part_len));
    CHECK_EQ_MEM(test, blob_buf, part_len, body, sizeof body - 1u);
    CHECK_EQ_U64(test, manual_ask_bench_count(&bench, ASSIST_IO_BLOB_CLOSE), 1u);
    CHECK(test, manual_ask_bench_records_valid(&bench));
}

static void manual_ask_actions_fold_link(ctest_t *test, const assist_manual_link_recorded *link,
                                         const char *url, uint32_t url_len) {
    ev_head head = {.kind = ASSIST_MANUAL_LINK_RECORDED, .len = (uint32_t)sizeof *link + url_len, .time_us = 5000};
    memcpy(blob_buf, link, sizeof *link);
    memcpy(blob_buf + sizeof *link, url, url_len);
    CHECK(test, manual_fold(manual_ask_bench_manual(), &head, blob_buf));
}

static void manual_ask_actions_t_posted_emits_link_and_repeat_is_noop(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES], post_id[ASSIST_ID_BYTES];
    char pub_hex[33], args[160];
    static const char url[] = "https://board.example/posts/42";
    assist_manual_link_recorded link;
    uint32_t url_len = 0u;
    manual_ask_bench_pack_spec spec = {.num = 4u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000300, .text = "Post body", .site_name = "board"};
    manual_ask_bench_call call = {.tool = 10u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_APPROVER};
    CHECK(test, manual_ask_bench_open(&bench));
    manual_ask_bench_seed_approver(MANUAL_ASK_BENCH_APPROVER, 1u);
    CHECK(test, manual_ask_bench_seed_pack(&spec, pub_id, post_id));
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, pub_hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"url\":\"%s\",\"checklist_checked\":true}", pub_hex, url);
    call.args = args;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 0u);
    CHECK(test, strstr(bench.reply_text, "\"duplicate\":false") != NULL);
    CHECK(test, manual_ask_bench_link(&bench, &link, posted_url_out, &url_len));
    CHECK_EQ_MEM(test, posted_url_out, url_len, url, sizeof url - 1u);
    manual_ask_actions_fold_link(test, &link, posted_url_out, url_len);
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 0u);
    CHECK_EQ_U64(test, manual_open_count(manual_ask_bench_manual()), 0u);
    CHECK(test, strstr(bench.reply_text, "\"duplicate\":true") != NULL);
    CHECK_EQ_U64(test, manual_ask_bench_count(&bench, ASSIST_MANUAL_LINK_RECORDED), 0u);
}

static void manual_ask_actions_t_posted_rejects_bad_url_unchecked_and_conflict(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES], post_id[ASSIST_ID_BYTES];
    char pub_hex[33], args[160];
    assist_manual_link_recorded link = {.person = MANUAL_ASK_BENCH_EDITOR, .channel = 6u};
    static const char first_url[] = "https://board.example/posts/1";
    manual_ask_bench_pack_spec spec = {.num = 5u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000300, .text = "Body", .site_name = "board"};
    manual_ask_bench_call call = {.tool = 10u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_EDITOR};
    CHECK(test, manual_ask_bench_open(&bench));
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
    CHECK(test, manual_ask_bench_seed_pack(&spec, pub_id, post_id));
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, pub_hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"url\":\"http://board.example/1\"}", pub_hex);
    call.args = args;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_STR(test, bench.reply_text, "invalid_url");
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"url\":\"%s\",\"checklist_checked\":false}",
                   pub_hex, first_url);
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_STR(test, bench.reply_text, "checklist_unchecked");
    memcpy(link.pub_id, pub_id, ASSIST_ID_BYTES);
    link.url_bytes = (uint16_t)(sizeof first_url - 1u);
    manual_ask_actions_fold_link(test, &link, first_url, (uint32_t)(sizeof first_url - 1u));
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"url\":\"https://board.example/posts/2\"}", pub_hex);
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_STR(test, bench.reply_text, "already_posted");
}

static void manual_ask_actions_t_skip_closes_and_rejects_repeat(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES], post_id[ASSIST_ID_BYTES];
    char pub_hex[33], args[96];
    assist_manual_closed closed;
    ev_head head;
    manual_ask_bench_pack_spec spec = {.num = 6u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000400, .text = "Body", .site_name = "board"};
    manual_ask_bench_call call = {.tool = 11u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_EDITOR};
    CHECK(test, manual_ask_bench_open(&bench));
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
    CHECK(test, manual_ask_bench_seed_pack(&spec, pub_id, post_id));
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, pub_hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"close_reason\":2}", pub_hex);
    call.args = args;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 0u);
    CHECK_EQ_U64(test, manual_open_count(manual_ask_bench_manual()), 1u);
    CHECK_EQ_U64(test, manual_ask_bench_manual()->unapplied, 0u);
    CHECK(test, strstr(bench.reply_text, "\"reason\":2") != NULL);
    CHECK(test, manual_ask_bench_closed(&bench, &closed));
    CHECK_EQ_U64(test, closed.reason, 2u);
    head = (ev_head){.kind = ASSIST_MANUAL_CLOSED, .len = sizeof closed, .time_us = 6000};
    CHECK(test, manual_fold(manual_ask_bench_manual(), &head, &closed));
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 1u);
    CHECK_EQ_STR(test, bench.reply_text, "already_closed");
    CHECK(test, manual_ask_bench_records_valid(&bench));
}

static void manual_ask_actions_pack_is_refused(ctest_t *test, const manual_ask_bench_pack_spec *spec, char first_letter) {
    uint8_t pub_id[ASSIST_ID_BYTES], post_id[ASSIST_ID_BYTES];
    char pub_hex[33], args[96];
    manual_ask_bench_call call = {.tool = 9u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_EDITOR};
    CHECK(test, manual_ask_bench_open(&bench));
    manual_ask_bench_seed_editor(MANUAL_ASK_BENCH_EDITOR, 2u);
    CHECK(test, manual_ask_bench_seed_pack(spec, pub_id, post_id));
    manual_ask_bench_content()->posts[0].text[0] = first_letter;
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, pub_hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"}", pub_hex);
    call.args = args;
    CHECK_EQ_I64(test, manual_ask_bench_ask(&bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, bench.reply_error, 1u);
    CHECK_EQ_STR(test, bench.reply_text, "bad_content");
}

static void manual_ask_actions_t_pack_is_only_given_for_an_approved_whole_post(ctest_t *test) {
    manual_ask_bench_pack_spec spec = {.num = 7u, .channel = 6u, .due_utc = 1800000400, .text = "Body", .site_name = "board"};
    manual_ask_actions_pack_is_refused(test, &spec, 'B');
    spec.approved = 1u;
    manual_ask_actions_pack_is_refused(test, &spec, 'C');
    spec.image_count = 1u;
    manual_ask_actions_pack_is_refused(test, &spec, 'B');
}

CTEST_SUITE("manual_ask_actions",
            {"list_oldest_first_and_small", manual_ask_actions_t_list_oldest_first_and_small},
            {"pack_shows_the_text_and_keeps_the_blob", manual_ask_actions_t_pack_shows_the_text_and_keeps_the_blob},
            {"pack_is_only_given_for_an_approved_whole_post",
             manual_ask_actions_t_pack_is_only_given_for_an_approved_whole_post},
            {"posted_emits_link_and_repeat_is_noop", manual_ask_actions_t_posted_emits_link_and_repeat_is_noop},
            {"posted_rejects_bad_url_unchecked_and_conflict",
             manual_ask_actions_t_posted_rejects_bad_url_unchecked_and_conflict},
            {"skip_closes_and_rejects_repeat", manual_ask_actions_t_skip_closes_and_rejects_repeat})
