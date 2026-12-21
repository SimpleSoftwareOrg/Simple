#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_in/tests/hooks_in_bench.h"

static void t_no_fixture_text_name_or_id_in_any_emitted_event(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"ACCT_SECRET_9911\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"SENDER_ID_8822\"},\"recipient\":{\"id\":\"ACCT_SECRET_9911\"},"
        "\"timestamp\":1700000100000,\"message\":{\"mid\":\"MID_TOKEN_7733\","
        "\"text\":\"PRIVATE_MESSAGE_TEXT_XYZ\"}}],"
        "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"CMT_ID_6644\","
        "\"post_id\":\"POST_ID_5555\",\"from\":{\"id\":\"FROM_ID_4466\",\"name\":\"DISPLAY_NAME_FAKE\"},"
        "\"message\":\"PRIVATE_COMMENT_TEXT_ABC\"}}]}]}";
    static const char *const forbidden[] = {
        "ACCT_SECRET_9911",
        "SENDER_ID_8822",
        "MID_TOKEN_7733",
        "PRIVATE_MESSAGE_TEXT_XYZ",
        "CMT_ID_6644",
        "POST_ID_5555",
        "FROM_ID_4466",
        "DISPLAY_NAME_FAKE",
        "PRIVATE_COMMENT_TEXT_ABC",
    };
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "ACCT_SECRET_9911"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 2);
    for (size_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) {
        CHECK(test, hooks_in_bench_all_outputs_lack(forbidden[index]));
    }
    CHECK(test, hooks_in_bench_refold());
}

static void t_no_instagram_text_id_or_account_in_any_emitted_event(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"instagram\",\"entry\":[{\"id\":\"IG_ACCT_SECRET_3311\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"IG_SENDER_ID_2233\"},"
        "\"recipient\":{\"id\":\"IG_ACCT_SECRET_3311\"},"
        "\"timestamp\":1700000100000,\"message\":{\"mid\":\"IG_MID_7733\","
        "\"text\":\"IG_PRIVATE_TEXT_XYZ\"}}],\"changes\":[{\"field\":\"comments\",\"value\":{"
        "\"id\":\"IG_CMT_ID_6644\",\"media\":{\"id\":\"IG_MEDIA_5555\"},"
        "\"from\":{\"id\":\"IG_FROM_ID_4466\"},\"text\":\"IG_PUBLIC_TEXT_ABC\"}}]}]}";
    static const char *const forbidden[] = {
        "IG_ACCT_SECRET_3311",
        "IG_SENDER_ID_2233",
        "IG_MID_7733",
        "IG_PRIVATE_TEXT_XYZ",
        "IG_CMT_ID_6644",
        "IG_MEDIA_5555",
        "IG_FROM_ID_4466",
        "IG_PUBLIC_TEXT_ABC",
    };
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(2, "IG_ACCT_SECRET_3311"));
    CHECK(test, hooks_in_bench_deliver_json(2, 1700000200, body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 2);
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_RECIPIENT_BLOB_LONG), 2);
    for (size_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) {
        CHECK(test, hooks_in_bench_all_outputs_lack(forbidden[index]));
    }
    CHECK(test, hooks_in_bench_refold());
}

CTEST_SUITE("hooks_in_privacy",
            {"no_fixture_text_name_or_id_in_any_emitted_event",
             t_no_fixture_text_name_or_id_in_any_emitted_event},
            {"no_instagram_text_id_or_account_in_any_emitted_event",
             t_no_instagram_text_id_or_account_in_any_emitted_event})
