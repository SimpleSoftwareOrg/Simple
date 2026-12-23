#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

static posting_ask_bench ask_act_bench;
static char ask_act_json[16384];
static char ask_act_long_note[520];

static void posting_ask_act_setup(ctest_t *test) {
    CHECK(test, posting_ask_bench_open(&ask_act_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_act_bench, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_act_bench, 5, 1), EVTEST_OK);
}

static void posting_ask_act_ask(ctest_t *test, uint16_t tool, const char *args, editorial_posting_answered *ans) {
    posting_ask_bench_call call = {.tool = tool, .caller = 1, .person = 5, .args = args};
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_act_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_act_bench, ans));
}

static void posting_ask_act_seed(uint32_t num, int64_t offset_s, const char *text, uint8_t out_hash[32]) {
    posting_ask_bench_post_spec spec = {.num = num, .channel = 1,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + offset_s, .text = text};
    (void)posting_ask_bench_seed_post(&spec, out_hash);
}

static void posting_ask_act_post_hex(uint8_t tag, uint32_t num, char out[33]) {
    uint8_t item[16];
    posting_ask_bench_id(item, tag, num);
    posting_ask_bench_hex(item, 16, out);
}

static void posting_ask_act_approve_num(ctest_t *test, uint32_t num, const uint8_t hash[32],
                                        editorial_posting_answered *ans) {
    char hex_post[33];
    char hex_hash[65];
    posting_ask_act_post_hex(0x10u, num, hex_post);
    posting_ask_bench_hex(hash, 32, hex_hash);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                   hex_post, hex_hash);
    posting_ask_act_ask(test, 3, ask_act_json, ans);
}

static void t_posting_ask_waiting_and_show(ctest_t *test) {
    editorial_posting_answered ans;
    char hex_post[33];
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Hello show", NULL);
    posting_ask_act_post_hex(0x10u, 1u, hex_post);
    posting_ask_act_ask(test, 0, "{\"offset\":2,\"limit\":16}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.revision, 2);
    CHECK_EQ_U64(test, ans.count, 16);
    posting_ask_act_ask(test, 0, "{\"limit\":17}", &ans);
    CHECK_EQ_U64(test, ans.reason, 35);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\"}", hex_post);
    posting_ask_act_ask(test, 1, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.has_blob, 1);
    posting_ask_act_ask(test, 1, "{\"post_id\":\"10000000000000000000000000000099\"}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 3);
    CHECK_EQ_U64(test, ans.reason, 36);
}

static void t_posting_ask_where_action(ctest_t *test) {
    editorial_posting_answered ans;
    char hex_event[33];
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Hello where", NULL);
    posting_ask_act_post_hex(0x20u, 1u, hex_event);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"event_id\":\"%s\"}", hex_event);
    posting_ask_act_ask(test, 8, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.count, 1);
    posting_ask_act_ask(test, 8, "{\"event_id\":\"20000000000000000000000000000099\"}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 3);
    CHECK_EQ_U64(test, ans.reason, 37);
}

static void posting_ask_act_edit_sources(ctest_t *test, const char *hex_post) {
    editorial_posting_answered ans;
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"text\":\"inline\",\"text_blob\":{}}",
                   hex_post);
    posting_ask_act_ask(test, 2, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 35);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\"}", hex_post);
    posting_ask_act_ask(test, 2, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 39);
}

static void t_posting_ask_edit_blob_checks(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t blob_hash[32];
    char hex_post[33];
    char hex_blob[65];
    const unsigned char *body = (const unsigned char *)"Updated text body";
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Original", NULL);
    posting_ask_act_post_hex(0x10u, 1u, hex_post);
    posting_ask_act_edit_sources(test, hex_post);
    posting_ask_bench_put_blob(&ask_act_bench, body, 17u, blob_hash);
    posting_ask_bench_hex(blob_hash, 32, hex_blob);
    (void)snprintf(ask_act_json, sizeof ask_act_json,
                   "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":17}}", hex_post, hex_blob);
    ask_act_bench.hide_blobs = true;
    posting_ask_act_ask(test, 2, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 41);
    ask_act_bench.hide_blobs = false;
    posting_ask_bench_corrupt_blob(&ask_act_bench, 0, 'X');
    posting_ask_act_ask(test, 2, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 42);
    posting_ask_bench_corrupt_blob(&ask_act_bench, 0, 'U');
    posting_ask_act_ask(test, 2, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.revision, 2);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_EDIT_WANTED), 1);
}

static void t_posting_ask_approve_checks(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t event_id[16];
    uint8_t good_hash[32];
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Valid draft", good_hash);
    posting_ask_bench_id(event_id, 0x20u, 1u);
    posting_ask_act_approve_num(test, 1, good_hash, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_APPROVE_WANTED), 1);
    good_hash[0] ^= 0xFFu;
    posting_ask_act_approve_num(test, 1, good_hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 38);
    CHECK(test, posting_ask_bench_seed_event_cut(event_id, 1u));
    good_hash[0] ^= 0xFFu;
    posting_ask_act_approve_num(test, 1, good_hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 5);
}

static void t_posting_ask_approve_rules_refusals(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t hash[32];
    rules_cadence_set cadence = {.channel = 1, .forbid_prices = 1};
    posting_ask_act_setup(test);
    CHECK_EQ_U64(test, rules_apply_term_add(posting_ask_bench_rules(), (const uint8_t *)"banned", 6), 0);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_ask_bench_rules(), &cadence), 0);
    posting_ask_act_seed(1, 100, "has banned word", hash);
    posting_ask_act_approve_num(test, 1, hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 45);
    posting_ask_act_seed(2, 100, "entry 25 EUR", hash);
    posting_ask_act_approve_num(test, 2, hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 46);
    posting_ask_act_seed(3, 100, "bad \xFF byte", hash);
    posting_ask_act_approve_num(test, 3, hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 47);
}

static size_t posting_ask_act_add_pair(size_t used, uint32_t num, const uint8_t hash[32], bool comma) {
    char hex_post[33];
    char hex_hash[65];
    posting_ask_act_post_hex(0x10u, num, hex_post);
    posting_ask_bench_hex(hash, 32, hex_hash);
    return used + (size_t)snprintf(ask_act_json + used, sizeof ask_act_json - used,
                                   "%s{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                                   comma ? "," : "", hex_post, hex_hash);
}

static void t_posting_ask_approve_period_mixed_and_unlisted(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t hash_one[32];
    uint8_t hash_two[32];
    uint8_t hash_out[32];
    size_t used;
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "In one", hash_one);
    posting_ask_act_seed(2, 200, "In two", hash_two);
    posting_ask_act_seed(3, 250, "Unlisted", NULL);
    posting_ask_act_seed(4, 9000, "Outside", hash_out);
    hash_two[0] ^= 0x55u;
    used = (size_t)snprintf(ask_act_json, sizeof ask_act_json, "{\"from_utc\":%d,\"to_utc\":%d,\"items\":[",
                            POSTING_ASK_BENCH_START_UTC, POSTING_ASK_BENCH_START_UTC + 1000);
    used = posting_ask_act_add_pair(used, 1, hash_one, false);
    used = posting_ask_act_add_pair(used, 2, hash_two, true);
    used = posting_ask_act_add_pair(used, 4, hash_out, true);
    (void)snprintf(ask_act_json + used, sizeof ask_act_json - used, "]}");
    posting_ask_act_ask(test, 4, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.count, 1);
    CHECK_EQ_U64(test, ans.refused_count, 2);
    CHECK_EQ_U64(test, ans.revision, 1);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_APPROVE_WANTED), 1);
}

static void t_posting_ask_approve_period_cap_65_and_dup(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t fake_hash[32];
    size_t used;
    memset(fake_hash, 0xAA, sizeof fake_hash);
    posting_ask_act_setup(test);
    used = (size_t)snprintf(ask_act_json, sizeof ask_act_json, "{\"from_utc\":1,\"to_utc\":2,\"items\":[");
    for (uint32_t num = 1; num <= 65u; num++) {
        used = posting_ask_act_add_pair(used, num, fake_hash, num > 1u);
    }
    (void)snprintf(ask_act_json + used, sizeof ask_act_json - used, "]}");
    posting_ask_act_ask(test, 4, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 44);
    posting_ask_act_ask(test, 4, "{\"from_utc\":10,\"to_utc\":5,\"items\":[]}", &ans);
    CHECK_EQ_U64(test, ans.reason, 43);
    used = (size_t)snprintf(ask_act_json, sizeof ask_act_json, "{\"from_utc\":1,\"to_utc\":2,\"items\":[");
    used = posting_ask_act_add_pair(used, 1, fake_hash, false);
    used = posting_ask_act_add_pair(used, 1, fake_hash, true);
    (void)snprintf(ask_act_json + used, sizeof ask_act_json - used, "]}");
    posting_ask_act_ask(test, 4, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 35);
}

static void t_posting_ask_reject_withdraw_and_schedule(ctest_t *test) {
    editorial_posting_answered ans;
    char hex_post[33];
    posts_entry *slot;
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Sched body", NULL);
    posting_ask_act_post_hex(0x10u, 1u, hex_post);
    memset(ask_act_long_note, 'a', 513);
    ask_act_long_note[513] = '\0';
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"note\":\"%s\"}",
                   hex_post, ask_act_long_note);
    posting_ask_act_ask(test, 5, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 3);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"due_utc\":%d}",
                   hex_post, POSTING_ASK_BENCH_START_UTC + 50);
    posting_ask_act_ask(test, 7, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.reason, 6);
    slot = &posting_ask_bench_posts()->entries[0];
    CHECK(test, posting_ask_bench_mark_approved(0u));
    slot->approver = 5u;
    posting_ask_act_ask(test, 7, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_SCHEDULE_WANTED), 1);
    (void)snprintf(ask_act_json, sizeof ask_act_json, "{\"post_id\":\"%s\",\"reason_code\":2,\"note\":\"stop\"}", hex_post);
    posting_ask_act_ask(test, 6, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_WITHDRAW_WANTED), 1);
}

static void t_posting_ask_cut_checks_used_fields_only(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t event_id[16];
    uint8_t hash[32];
    drafting_event *ev_slot;
    posting_ask_act_setup(test);
    posting_ask_act_seed(1, 100, "Uses desc only", hash);
    posting_ask_bench_id(event_id, 0x20u, 1u);
    CHECK(test, posting_ask_bench_seed_event_cut(event_id, 0x0020u));
    ev_slot = &posting_ask_bench_drafting()->events[0];
    ev_slot->description_en_bytes = 14u;
    posting_ask_act_approve_num(test, 1, hash, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    posting_ask_act_seed(2, 100, "Used field cut", hash);
    posting_ask_bench_id(event_id, 0x20u, 2u);
    CHECK(test, posting_ask_bench_seed_event_cut(event_id, 0x0002u));
    ev_slot = &posting_ask_bench_drafting()->events[1];
    ev_slot->description_en_bytes = 14u;
    posting_ask_act_approve_num(test, 2, hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 5);
}

static char ask_act_long_body[8180];

static void posting_ask_act_set_channel(uint8_t channel, uint8_t mode) {
    publications_book *pubs = posting_ask_bench_pubs();
    pubs->channels[channel - 1u] = (publications_channel){.channel = channel, .mode = mode, .enabled = 1u};
}

static void posting_ask_act_seed_ch(uint32_t num, uint8_t channel, const char *text, uint8_t out_hash[32]) {
    posting_ask_bench_post_spec spec = {.num = num, .channel = channel,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + 100, .text = text};
    (void)posting_ask_bench_seed_post(&spec, out_hash);
}

static void posting_ask_act_check_desk_tail(ctest_t *test, const char *want_field, uint32_t want_count,
                                            const char *secret) {
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_posting_audited audit;
    CHECK(test, evtest_output(&ask_act_bench.kit.bench, 0u, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EDITORIAL_POSTING_ANSWERED);
    CHECK_EQ_U64(test, head.len, (uint32_t)sizeof(editorial_posting_answered) + strlen(want_field));
    CHECK_EQ_MEM(test, payload + sizeof(editorial_posting_answered), strlen(want_field),
                 want_field, strlen(want_field));
    CHECK(test, posting_ask_bench_audit(&ask_act_bench, &audit));
    CHECK_EQ_U64(test, audit.reason, 50u);
    CHECK(test, strstr((const char *)payload + sizeof(editorial_posting_answered), secret) == NULL);
    (void)want_count;
}

static void t_posting_ask_desk_channel_refusals_and_api_ok(ctest_t *test) {
    editorial_posting_answered ans;
    editorial_posting_audited audit;
    uint8_t hash[32];
    drafting_event *ev_slot;
    posting_ask_act_setup(test);
    posting_ask_act_set_channel(1u, 1u);
    posting_ask_act_set_channel(7u, 3u);
    posting_ask_act_seed_ch(1u, 7u, "HiddenBody \xE2\x80\xAE", hash);
    posting_ask_act_approve_num(test, 1u, hash, &ans);
    CHECK_EQ_U64(test, ans.outcome, 2u);
    CHECK_EQ_U64(test, ans.reason, 50u);
    CHECK_EQ_U64(test, ans.revision, 1u);
    posting_ask_act_check_desk_tail(test, "body_text", 1u, "HiddenBody");
    posting_ask_act_seed_ch(2u, 7u, "Clean body", hash);
    CHECK(test, posting_ask_bench_seed_event_cut(posting_ask_bench_posts()->entries[1].event_id, 0u));
    ev_slot = &posting_ask_bench_drafting()->events[0];
    memcpy(ev_slot->name, "Fact\xE2\x80\xAE", 7u);
    ev_slot->name_len = 7u;
    posting_ask_act_approve_num(test, 2u, hash, &ans);
    CHECK_EQ_U64(test, ans.reason, 50u);
    CHECK_EQ_U64(test, ans.revision, 1u);
    posting_ask_act_check_desk_tail(test, "title", 1u, "Fact");
    posting_ask_act_seed_ch(3u, 1u, "HiddenBody \xE2\x80\xAE", hash);
    posting_ask_act_approve_num(test, 3u, hash, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1u);
    CHECK(test, posting_ask_bench_audit(&ask_act_bench, &audit) && audit.reason == 0u);
}

static void t_posting_ask_desk_too_long_and_typeable(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t hash_bad[32];
    uint8_t hash_ok[32];
    posting_ask_act_setup(test);
    posting_ask_act_set_channel(7u, 3u);
    memset(ask_act_long_body, 'a', 8177u);
    ask_act_long_body[8177] = '\0';
    posting_ask_act_seed_ch(1u, 7u, ask_act_long_body, hash_bad);
    posting_ask_act_approve_num(test, 1u, hash_bad, &ans);
    CHECK_EQ_U64(test, ans.outcome, 2u);
    CHECK_EQ_U64(test, ans.reason, 51u);
    posting_ask_act_seed_ch(2u, 7u, "Typeable desk post", hash_ok);
    posting_ask_act_approve_num(test, 2u, hash_ok, &ans);
    CHECK_EQ_U64(test, ans.outcome, 1u);
}

static const char *const ask_act_texts[] = {"a\rb", "a\xC2\x85" "b", "a\xE2\x80\xAE" "b", "a\xE2\x81\xA9" "b",
                                            "\" \\ <b> &", "\xD0\x92\xD1\x80\xD0\xB0\n\xF0\x9F\x8E\x89"};

static void t_posting_ask_desk_texts_taken_and_refused(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t hash[32];
    posting_ask_act_setup(test);
    posting_ask_act_set_channel(7u, 3u);
    for (uint32_t row = 0u; row < 6u; row++) {
        posting_ask_act_seed_ch(row + 1u, 7u, ask_act_texts[row], hash);
        posting_ask_act_approve_num(test, row + 1u, hash, &ans);
        CHECK_EQ_U64(test, ans.outcome, row < 4u ? 2u : 1u);
        if (row >= 4u) continue;
        CHECK_EQ_U64(test, ans.reason, 50u);
        posting_ask_act_check_desk_tail(test, "body_text", 1u, "a");
    }
}

static void t_posting_ask_desk_period_refusal_keeps_api(ctest_t *test) {
    editorial_posting_answered ans;
    uint8_t hash_bad[32];
    uint8_t hash_ok[32];
    ev_head head;
    const unsigned char *payload = NULL;
    size_t used;
    posting_ask_act_setup(test);
    posting_ask_act_set_channel(1u, 1u);
    posting_ask_act_set_channel(7u, 3u);
    posting_ask_act_seed_ch(3u, 7u, "PeriodSecret \xE2\x80\xAE", hash_bad);
    posting_ask_act_seed_ch(4u, 1u, "PeriodSecret \xE2\x80\xAE", hash_ok);
    used = (size_t)snprintf(ask_act_json, sizeof ask_act_json, "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[",
                            (long long)POSTING_ASK_BENCH_START_UTC, (long long)(POSTING_ASK_BENCH_START_UTC + 200));
    used = posting_ask_act_add_pair(used, 3u, hash_bad, false);
    used = posting_ask_act_add_pair(used, 4u, hash_ok, true);
    (void)snprintf(ask_act_json + used, sizeof ask_act_json - used, "]}");
    posting_ask_act_ask(test, 4u, ask_act_json, &ans);
    CHECK_EQ_U64(test, ans.count, 1u);
    CHECK_EQ_U64(test, ans.refused_count, 1u);
    CHECK_EQ_U64(test, ans.reason, 50u);
    CHECK(test, evtest_output(&ask_act_bench.kit.bench, 1u, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EDITORIAL_POSTING_ANSWERED);
    CHECK(test, strstr((const char *)payload + sizeof(editorial_posting_answered), "0 50 1 body_text\n") != NULL);
    CHECK(test, strstr((const char *)payload + sizeof(editorial_posting_answered), "PeriodSecret") == NULL);
}


static void t_posting_ask_alerts_action(ctest_t *test) {
    editorial_posting_answered ans;
    posting_ask_act_setup(test);
    posting_ask_act_ask(test, 19, "{\"offset\":3,\"limit\":7}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.action, 19);
    CHECK_EQ_U64(test, ans.revision, 3);
    CHECK_EQ_U64(test, ans.count, 7);
    posting_ask_act_ask(test, 19, "{\"limit\":17}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 4);
    CHECK_EQ_U64(test, ans.reason, 35);
}

static void t_posting_ask_clear_action(ctest_t *test) {
    editorial_posting_answered ans;
    editorial_posting_audited audit;
    editorial_desk_cleared cleared;
    posting_ask_bench_call call = {.tool = 21, .caller = 1, .person = 6, .args = "{\"site_id\":23,\"reason\":4}"};
    posting_ask_act_setup(test);
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_act_bench, 6, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_act_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_act_bench, &ans));
    CHECK_EQ_U64(test, ans.outcome, 2);
    CHECK_EQ_U64(test, ans.reason, 32);
    call.person = 5;
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_act_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_act_bench, &ans));
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.action, 21);
    CHECK_EQ_U64(test, ans.revision, 23);
    CHECK_EQ_U64(test, ans.count, 4);
    CHECK(test, posting_ask_bench_cleared(&ask_act_bench, &cleared));
    CHECK_EQ_U64(test, cleared.person, 5);
    CHECK_EQ_U64(test, cleared.site_id, 23);
    CHECK_EQ_U64(test, cleared.reason, 4);
    CHECK(test, posting_ask_bench_audit(&ask_act_bench, &audit));
    CHECK_EQ_U64(test, audit.action, 21);
}

static void t_posting_ask_clear_aliases_and_bounds(ctest_t *test) {
    editorial_posting_answered ans;
    posting_ask_bench_call call = {.tool = 21, .caller = 1, .person = 5,
                                   .args = "{\"site\":23,\"stop_reason\":4}"};
    posting_ask_act_setup(test);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_act_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_act_bench, &ans));
    CHECK_EQ_U64(test, ans.outcome, 1);
    call.args = "{\"site_id\":0,\"reason\":4}";
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_act_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_act_bench, &ans));
    CHECK_EQ_U64(test, ans.outcome, 4);
    CHECK_EQ_U64(test, ans.reason, 35);
}

static void t_posting_ask_unknown_tool_runs_no_clear(ctest_t *test) {
    editorial_posting_answered answered;
    editorial_posting_audited audited;
    posting_ask_bench_call call = {.tool = 24, .caller = 1, .person = 5,
                                   .args = "{\"site_id\":23,\"reason\":4}"};
    posting_ask_act_setup(test);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_act_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_act_bench, &answered));
    CHECK_EQ_U64(test, answered.outcome, 2);
    CHECK_EQ_U64(test, answered.reason, 33);
    CHECK_EQ_U64(test, answered.action, 22);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_act_bench, EDITORIAL_DESK_CLEARED), 0);
    CHECK(test, posting_ask_bench_audit(&ask_act_bench, &audited));
    CHECK_EQ_U64(test, audited.action, 22);
    CHECK_EQ_U64(test, audited.reason, 33);
}

static void t_posting_ask_waiting_all_action_and_roles(ctest_t *test) {
    editorial_posting_answered ans;
    posting_ask_bench_call call = {.tool = 20, .caller = 1, .person = 6, .args = "{}"};
    posting_ask_act_setup(test);
    posting_ask_act_ask(test, 20, "{}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_U64(test, ans.action, 20);
    posting_ask_act_ask(test, 20, "{\"offset\":1}", &ans);
    CHECK_EQ_U64(test, ans.outcome, 4);
    CHECK_EQ_U64(test, ans.reason, 35);
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_act_bench, 6, 1), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_act_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_act_bench, &ans));
    CHECK_EQ_U64(test, ans.outcome, 1);
    call.person = 7;
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_act_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_act_bench, &ans));
    CHECK_EQ_U64(test, ans.outcome, 2);
    CHECK_EQ_U64(test, ans.reason, 31);
}

CTEST_SUITE("posting_ask_actions",
            {"desk_texts_taken_and_refused", t_posting_ask_desk_texts_taken_and_refused},
            {"waiting_and_show", t_posting_ask_waiting_and_show},
            {"where_action", t_posting_ask_where_action},
            {"edit_blob_checks", t_posting_ask_edit_blob_checks},
            {"approve_checks", t_posting_ask_approve_checks},
            {"approve_rules_refusals", t_posting_ask_approve_rules_refusals},
            {"approve_period_mixed_and_unlisted", t_posting_ask_approve_period_mixed_and_unlisted},
            {"approve_period_cap_65_and_dup", t_posting_ask_approve_period_cap_65_and_dup},
            {"reject_withdraw_and_schedule", t_posting_ask_reject_withdraw_and_schedule},
            {"cut_checks_used_fields_only", t_posting_ask_cut_checks_used_fields_only},
            {"desk_channel_refusals_and_api_ok", t_posting_ask_desk_channel_refusals_and_api_ok},
            {"desk_too_long_and_typeable", t_posting_ask_desk_too_long_and_typeable},
            {"desk_period_refusal_keeps_api", t_posting_ask_desk_period_refusal_keeps_api},
            {"alerts_action", t_posting_ask_alerts_action},
            {"clear_action", t_posting_ask_clear_action},
            {"clear_aliases_and_bounds", t_posting_ask_clear_aliases_and_bounds},
            {"unknown_tool_runs_no_clear", t_posting_ask_unknown_tool_runs_no_clear},
            {"waiting_all_action_and_roles", t_posting_ask_waiting_all_action_and_roles})
