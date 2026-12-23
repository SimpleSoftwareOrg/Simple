#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_setup/tests/posting_setup_bench.h"

static posting_setup_bench setup_act_bench;

static void posting_setup_act_open(ctest_t *test) {
    const char *owners[1] = {"owner@venue-example.test"};
    CHECK(test, posting_setup_bench_open(&setup_act_bench));
    CHECK_EQ_I64(test, posting_setup_bench_add_person(&setup_act_bench, 1u, "Owner", owners[0]), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_seed_owners(&setup_act_bench, owners, 1u, 100), EVTEST_OK);
}

static evtest_rc posting_setup_act_ask(uint16_t tool, const char *args) {
    posting_setup_bench_call call = {.tool = tool, .caller = 1u, .person = 1u, .args = args};
    return posting_setup_bench_ask(&setup_act_bench, &call);
}

static void t_posting_setup_channel_and_desc_bounds(ctest_t *test) {
    posting_setup_act_open(test);
    CHECK_EQ_I64(test, posting_setup_act_ask(10u, "{\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"bot_main\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_CHANNEL_SET), 1);
    CHECK_EQ_I64(test, posting_setup_act_ask(10u, "{\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"BAD NAME\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, posting_setup_act_ask(11u, "{\"channel\":1,\"mode\":1,\"outcome_class\":1,\"service\":0,\"enabled\":true,"
                                                  "\"langs\":[\"en\"],\"name\":\"bot_main\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, posting_setup_act_ask(11u, "{\"channel\":1,\"mode\":1,\"outcome_class\":1,\"service\":1,\"enabled\":true,"
                                                  "\"langs\":[\"en\"],\"name\":\"bot_main\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_CHANNEL_DESC), 1);
}

static void t_posting_setup_route_and_hashed_route_ids(ctest_t *test) {
    const char *raw_id = "chan-dest-991";
    uint8_t expect_hash[32];
    editorial_setup_audited audit;
    posting_setup_act_open(test);
    CHECK(test, sha256_of(raw_id, strlen(raw_id), expect_hash));
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_act_bench,
                                               &(posting_setup_bench_call){
                                                   .tool = 12u, .caller = 1u, .person = 1u,
                                                   .args = "{\"route_id\":1,\"channel\":1,\"brand\":1,"
                                                           "\"kind_mask\":15,\"enabled\":true,\"lang\":\"en\"}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_ROUTE_SET), 1);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_act_bench,
                                               &(posting_setup_bench_call){
                                                   .tool = 13u, .caller = 1u, .person = 1u,
                                                   .args = "{\"route_id\":0,\"channel\":1,"
                                                           "\"destinations\":[{\"kind\":1,\"value\":\"chan-dest-991\"}]}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_ROUTE_IDS_SET), 1);
    CHECK(test, posting_setup_bench_audit(&setup_act_bench, &audit));
    CHECK_EQ_I64(test, memcmp(audit.value_hash, expect_hash, 32), 0);
    CHECK(test, strstr(setup_act_bench.reply_text, raw_id) == NULL);
}

static void t_posting_setup_image_base_hash_and_clear(ctest_t *test) {
    const char *base = "https://media.venue-example.test/img";
    uint8_t expect_hash[32];
    editorial_setup_audited audit;
    posting_setup_act_open(test);
    CHECK(test, sha256_of(base, strlen(base), expect_hash));
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_act_bench,
                                               &(posting_setup_bench_call){
                                                   .tool = 14u, .caller = 1u, .person = 1u,
                                                   .args = "{\"base_url\":\"http://insecure.test/img\"}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_act_bench,
                                               &(posting_setup_bench_call){
                                                   .tool = 14u, .caller = 1u, .person = 1u,
                                                   .args = "{\"base_url\":\"https://media.venue-example.test/img\"}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 0);
    CHECK(test, posting_setup_bench_audit(&setup_act_bench, &audit));
    CHECK_EQ_I64(test, memcmp(audit.value_hash, expect_hash, 32), 0);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_act_bench,
                                               &(posting_setup_bench_call){.tool = 14u, .caller = 1u, .person = 1u,
                                                                           .args = "{\"base_url\":\"\"}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 0);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_IMAGE_BASE_SET), 1);
}

static void t_posting_setup_limits_editors_approvers_caps(ctest_t *test) {
    posting_ask_access *access = posting_setup_bench_access();
    posting_setup_act_open(test);
    CHECK_EQ_I64(test, posting_setup_act_ask(15u, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, posting_setup_act_ask(15u, "{\"missed_limit_s\":600,\"planning_window_days\":14}"), EVTEST_OK);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_MISSED_LIMIT_SET), 1);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_PLANNING_WINDOW_SET), 1);
    for (uint32_t person = 1u; person <= 128u; person++) {
        editorial_posting_editor_set item = {.person = person, .role = 1u};
        ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof item, .seq = person};
        CHECK(test, posting_ask_fold(access, &head, &item));
    }
    CHECK_EQ_I64(test, posting_setup_act_ask(16u, "{\"person\":129,\"role\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 1);
    for (uint32_t person = 1u; person <= 64u; person++) {
        editorial_posting_approver_set item = {.person = person, .enabled = 1u};
        ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof item, .seq = 200u + person};
        CHECK(test, posting_ask_fold(access, &head, &item));
    }
    CHECK_EQ_I64(test, posting_setup_act_ask(17u, "{\"person\":65,\"enabled\":true}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 1);
}

static void t_posting_setup_show_inline_and_blob(ctest_t *test) {
    posting_content_state *content = posting_setup_bench_content();
    posting_setup_act_open(test);
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_act_bench,
                                               &(posting_setup_bench_call){.tool = 9u, .caller = 1u, .person = 1u,
                                                                           .args = "{\"section\":\"limits\"}"}),
                 EVTEST_OK);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_SETUP_SHOW_WANTED), 1);
    CHECK_EQ_I64(test, posting_setup_bench_run_show_handoff(&setup_act_bench), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.has_reply, 1);
    CHECK_EQ_U64(test, setup_act_bench.has_blob, 0);
    CHECK(test, strstr(setup_act_bench.reply_text, "image_base=unset") != NULL);
    for (uint32_t idx = 0u; idx < 64u; idx++) {
        content->places.routes[idx].used = 1u;
        content->places.routes[idx].route_id = (uint16_t)(idx + 1u);
        content->places.routes[idx].channel = 1u;
        content->places.routes[idx].lang[0] = 'e';
        content->places.routes[idx].lang[1] = 'n';
    }
    CHECK_EQ_I64(test, posting_setup_bench_ask(&setup_act_bench,
                                               &(posting_setup_bench_call){.tool = 9u, .caller = 1u, .person = 1u,
                                                                           .args = "{\"section\":\"routes\"}"}),
                 EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_run_show_handoff(&setup_act_bench), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.has_blob, 1);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_IO_BLOB_CLOSE), 1);
    CHECK(test, setup_act_bench.blob_len > 1500u);
    CHECK(test, strstr(setup_act_bench.reply_text, "setup_show_blob: ") != NULL);
}

static void t_posting_setup_show_routes_includes_story_flag(ctest_t *test) {
    posting_content_state *content = posting_setup_bench_content();
    posting_setup_act_open(test);
    content->places.routes[0].used = 1u;
    content->places.routes[0].route_id = 1u;
    content->places.routes[0].channel = 1u;
    content->places.routes[0].brand = 1u;
    content->places.routes[0].kind_mask = 1u;
    content->places.routes[0].enabled = 1u;
    content->places.routes[0].lang[0] = 'e';
    content->places.routes[0].lang[1] = 'n';
    content->places.route_story[0] = 2u;
    CHECK_EQ_I64(test, posting_setup_act_ask(9u, "{\"section\":\"routes\"}"), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_run_show_handoff(&setup_act_bench), EVTEST_OK);
    CHECK(test, strstr(setup_act_bench.reply_text, "route=1") != NULL);
    CHECK(test, strstr(setup_act_bench.reply_text, "story=1") != NULL);
}

static void staff_chat_ask(ctest_t *test, uint8_t kind, const char *value, bool goes) {
    char args[160];
    (void)snprintf(args, sizeof args, "{\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":%u,\"value\":\"%s\"}]}",
                   (unsigned)kind, value);
    CHECK_EQ_I64(test, posting_setup_act_ask(13u, args), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, goes ? 0u : 1u);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_ROUTE_IDS_SET), goes ? 1u : 0u);
    CHECK(test, strstr(setup_act_bench.reply_text, value) == NULL);
}

static void t_posting_setup_a_channel_is_never_the_staff_chat(ctest_t *test) {
    const editorial_notices_set set = {.chat_id = -1001234567890, .person = 1u, .daily_min = 600u};
    const evtest_event event = {.kind = EDITORIAL_NOTICES_SET, .len = sizeof set, .payload = &set, .time_us = 1000000};
    posting_setup_act_open(test);
    staff_chat_ask(test, EDITORIAL_ROUTE_ID_CHAT, "@winter_ball", true);
    CHECK_EQ_I64(test, evtest_kit_fold(&setup_act_bench.kit, &event), EVTEST_OK);
    staff_chat_ask(test, EDITORIAL_ROUTE_ID_CHAT, "-1001234567890", false);
    CHECK(test, strstr(setup_act_bench.reply_text, "this is the staff chat") != NULL);
    staff_chat_ask(test, EDITORIAL_ROUTE_ID_CHAT, "-01001234567890", false);
    staff_chat_ask(test, EDITORIAL_ROUTE_ID_CHAT, "@winter_ball", false);
    CHECK(test, strstr(setup_act_bench.reply_text, "must be given as its number") != NULL);
    staff_chat_ask(test, EDITORIAL_ROUTE_ID_CHAT, "-1001234567891", true);
    staff_chat_ask(test, EDITORIAL_ROUTE_ID_OTHER, "-1001234567890", true);
}

static void empty_id_ask(ctest_t *test, uint8_t kind, const char *value) {
    char args[160];
    (void)snprintf(args, sizeof args, "{\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":%u,\"value\":\"%s\"}]}",
                   (unsigned)kind, value);
    CHECK_EQ_I64(test, posting_setup_act_ask(13u, args), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 1u);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_ROUTE_IDS_SET), 0u);
}

static void t_posting_setup_an_id_that_cannot_stand_in_a_path_is_refused(ctest_t *test) {
    static const char *const bad[] = {"..", "1/2", "1?a=b", "1%2e", "1+2", "1.2", "<b>", "&"};
    static const char *const unreadable[] = {"1 2", "\\n", "1\\n2", "\\u200b", "\\u2060", "\\\"", "\\\\"};
    static const uint8_t kinds[] = {EDITORIAL_ROUTE_ID_PAGE, EDITORIAL_ROUTE_ID_ACCOUNT, EDITORIAL_ROUTE_ID_LOCATION,
                                    EDITORIAL_ROUTE_ID_USER};
    static const char *const names[] = {"the page (kind 2)", "the account (kind 3)", "the location (kind 4)", "the user (kind 7)"};
    posting_setup_act_open(test);
    for (size_t kind = 0; kind < sizeof kinds; kind++) {
        for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
            staff_chat_ask(test, kinds[kind], bad[index], false);
            CHECK(test, strstr(setup_act_bench.reply_text, names[kind]) != NULL);
        }
        for (size_t index = 0; index < sizeof unreadable / sizeof unreadable[0]; index++) {
            staff_chat_ask(test, kinds[kind], unreadable[index], false);
        }
        staff_chat_ask(test, kinds[kind], "1234567890123456789012345678901234567890123456789012345678901234", true);
        staff_chat_ask(test, kinds[kind], "12345678901234567890123456789012345678901234567890123456789012345", false);
        empty_id_ask(test, kinds[kind], "");
        empty_id_ask(test, kinds[kind], "   ");
        staff_chat_ask(test, kinds[kind], "17841400000000001", true);
        staff_chat_ask(test, kinds[kind], "ab-c_9", kinds[kind] != EDITORIAL_ROUTE_ID_PAGE);
    }
    staff_chat_ask(test, EDITORIAL_ROUTE_ID_OTHER, "https://club.example/a?b=c", true);
    CHECK_EQ_I64(test, posting_setup_act_ask(13u, "{\"route_id\":0,\"channel\":3,\"destinations\":[{\"kind\":3,\"value\":\"100001\"},"
                                                  "{\"kind\":4,\"value\":\"200/002\"}]}"), EVTEST_OK);
    CHECK(test, strstr(setup_act_bench.reply_text, "the location (kind 4)") != NULL);
    CHECK_EQ_I64(test, posting_setup_act_ask(13u, "{\"route_id\":0,\"channel\":3,\"destinations\":[{\"kind\":8,\"value\":\"https://a.example/\"},"
                                                  "{\"kind\":4,\"value\":\"200002\"}]}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 0u);
}

static void t_posting_setup_service_six_is_no_channel(ctest_t *test) {
    posting_setup_act_open(test);
    CHECK_EQ_I64(test, posting_setup_act_ask(11u, "{\"channel\":1,\"mode\":1,\"outcome_class\":1,\"service\":6,\"enabled\":true,"
                                                  "\"langs\":[\"en\"],\"name\":\"bot_main\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, setup_act_bench.reply_error, 1u);
    CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_CHANNEL_DESC), 0u);
    CHECK(test, strstr(setup_act_bench.reply_text, "service 6 is for the messages about alerts") != NULL);
}

static void t_posting_setup_the_test_bot_is_shown_and_stays_with_telegram(ctest_t *test) {
    static const char other[] = "{\"channel\":1,\"mode\":1,\"outcome_class\":1,\"service\":3,\"enabled\":true,\"langs\":[\"en\"],\"name\":\"bot_main\"}";
    static const char manual[] = "{\"channel\":1,\"mode\":2,\"outcome_class\":0,\"service\":0,\"enabled\":true,\"langs\":[\"en\"],\"name\":\"bot_main\"}";
    static const char telegram[] = "{\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,\"langs\":[\"en\"],\"name\":\"bot_main\"}";
    for (uint8_t account = 0; account <= EDITORIAL_ACCOUNT_LIVE; account++) {
        bool is_test = account == EDITORIAL_ACCOUNT_TEST;
        posting_setup_act_open(test);
        posting_setup_bench_content()->channels[0].has_set = 1u;
        posting_setup_bench_content()->places.channel_account[0] = account;
        CHECK_EQ_I64(test, posting_setup_act_ask(9u, "{\"section\":\"channels\"}"), EVTEST_OK);
        CHECK_EQ_I64(test, posting_setup_bench_run_show_handoff(&setup_act_bench), EVTEST_OK);
        CHECK(test, strstr(setup_act_bench.reply_text, "ch=1 ") != NULL);
        CHECK(test, (strstr(setup_act_bench.reply_text, " account=TEST\n") != NULL) == is_test);
        CHECK_EQ_I64(test, posting_setup_act_ask(11u, other), EVTEST_OK);
        CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_CHANNEL_DESC), is_test ? 0u : 1u);
        CHECK(test, (strstr(setup_act_bench.reply_text, "kind test_account and enabled=false") != NULL) == is_test);
        CHECK_EQ_I64(test, posting_setup_act_ask(11u, manual), EVTEST_OK);
        CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_CHANNEL_DESC), is_test ? 0u : 1u);
        CHECK_EQ_I64(test, posting_setup_act_ask(11u, telegram), EVTEST_OK);
        CHECK_EQ_U64(test, posting_setup_bench_count(&setup_act_bench, EDITORIAL_CHANNEL_DESC), 1u);
    }
}

CTEST_SUITE("posting_setup_actions",
            {"the_test_bot_is_shown_and_stays_with_telegram", t_posting_setup_the_test_bot_is_shown_and_stays_with_telegram},
            {"channel_and_desc_bounds", t_posting_setup_channel_and_desc_bounds},
            {"an_id_that_cannot_stand_in_a_path_is_refused", t_posting_setup_an_id_that_cannot_stand_in_a_path_is_refused},
            {"route_and_hashed_route_ids", t_posting_setup_route_and_hashed_route_ids},
            {"image_base_hash_and_clear", t_posting_setup_image_base_hash_and_clear},
            {"limits_editors_approvers_caps", t_posting_setup_limits_editors_approvers_caps},
            {"show_inline_and_blob", t_posting_setup_show_inline_and_blob},
            {"show_routes_includes_story_flag", t_posting_setup_show_routes_includes_story_flag},
            {"a_channel_is_never_the_staff_chat", t_posting_setup_a_channel_is_never_the_staff_chat},
            {"service_six_is_no_channel", t_posting_setup_service_six_is_no_channel})
