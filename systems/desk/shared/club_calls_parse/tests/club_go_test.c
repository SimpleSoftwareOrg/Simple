#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/shared/club_calls_parse/club_go.h"

typedef struct go_test_field {
    const char *name;
    const char *value;
    const char *wrong[4];
} go_test_field;

enum { GO_TEST_FIELDS = 12, STOP_TEST_FIELDS = 7, GO_TEST_ROOM = 4096 };

static const go_test_field go_fields[GO_TEST_FIELDS] = {
    {"status", "\"go\"", {"\"GO\"", "\"ok\"", "1", "null"}},
    {"before", "\"change\"", {"\"send\"", "\"\"", "2", "true"}},
    {"job_id", "\"0102030405060708090a0b0c0d0e0f10\"", {"\"0102\"", "\"00000000000000000000000000000000\"", "7", "\"zz02030405060708090a0b0c0d0e0f10\""}},
    {"lease_seq", "7", {"0", "-7", "7.0", "\"7\""}},
    {"question", "3", {"0", "4294967296", "3e0", "\"3\""}},
    {"lease_end_utc", "1700001000", {"0", "-1", "9223372036854775808", "\"1700001000\""}},
    {"content_hash", "\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"", {"\"bb\"", "\"\"", "null", "[]"}},
    {"text_hash", "\"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc\"", {"\"cc\"", "\"\"", "null", "{}"}},
    {"site_id", "3", {"0", "65536", "-3", "\"3\""}},
    {"playbook_hash", "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"", {"\"aa\"", "\"\"", "null", "1"}},
    {"flags", "0", {"4", "-1", "false", "\"0\""}},
    {"account", "\"test_user\"", {"\"\"", "\" test_user\"", "\"test\\nuser\"", "null"}}};
static const go_test_field stop_fields[STOP_TEST_FIELDS] = {
    {"status", "\"stop\"", {"\"halt\"", "\"\"", "0", "null"}},
    {"before", "\"publish\"", {"\"Publish\"", "\"\"", "3", "null"}},
    {"job_id", "\"0102030405060708090a0b0c0d0e0f10\"", {"\"01\"", "\"\"", "0", "null"}},
    {"lease_seq", "7", {"0", "-7", "null", "\"7\""}},
    {"question", "3", {"0", "-3", "null", "\"3\""}},
    {"code", "3", {"0", "64", "null", "\"3\""}},
    {"reason", "\"changed since\"", {"3", "null", "[]", "{}"}}};

static char go_text[GO_TEST_ROOM];
static size_t go_text_len;
static unsigned char go_scratch[1024];
static club_go_answer go_answer;

static void go_add(const char *text) {
    size_t size = strlen(text);
    if (go_text_len + size >= sizeof go_text) return;
    memcpy(go_text + go_text_len, text, size + 1u);
    go_text_len += size;
}

static void go_add_field(const go_test_field *field, const char *value) {
    go_add(go_text_len == 1u ? "\"" : ",\"");
    go_add(field->name);
    go_add("\":");
    go_add(value);
}

static bool go_read(void) {
    const club_calls_inner_in input = {.text = {go_text, go_text_len}, .scratch = go_scratch, .scratch_cap = sizeof go_scratch};
    return club_go_parse(&input, &go_answer);
}

static bool go_build(const go_test_field *fields, size_t count, size_t changed, const char *value) {
    go_text_len = 0u;
    go_add("{");
    for (size_t index = 0u; index < count; index++) {
        if (index != changed) go_add_field(&fields[index], fields[index].value);
        else if (value != NULL) go_add_field(&fields[index], value);
    }
    go_add("}");
    return go_read();
}

static bool go_twice(const go_test_field *fields, size_t count, size_t again) {
    (void)go_build(fields, count, count, NULL);
    go_text_len--;
    go_add_field(&fields[again], fields[again].value);
    go_add("}");
    return go_read();
}

static void go_each_field(ctest_t *test, const go_test_field *fields, size_t count) {
    static const club_go_answer nothing;
    uint32_t judged = 0u;
    for (size_t index = 0u; index < count; index++) {
        CHECK(test, !go_build(fields, count, index, NULL));
        CHECK(test, !go_twice(fields, count, index));
        for (size_t wrong = 0u; wrong < 4u; wrong++) {
            CHECK(test, !go_build(fields, count, index, fields[index].wrong[wrong]));
            CHECK(test, memcmp(&go_answer, &nothing, sizeof nothing) == 0);
            judged++;
        }
    }
    CHECK_EQ_U64(test, judged, count * 4u);
}

static void test_go_is_read(ctest_t *test) {
    CHECK(test, go_build(go_fields, GO_TEST_FIELDS, GO_TEST_FIELDS, NULL));
    CHECK_EQ_U64(test, go_answer.verdict, CLUB_GO_VERDICT_GO);
    CHECK_EQ_U64(test, go_answer.before, CLUB_GO_BEFORE_CHANGE);
    CHECK_EQ_U64(test, go_answer.lease_seq, 7u);
    CHECK_EQ_U64(test, go_answer.question, 3u);
    CHECK_EQ_U64(test, go_answer.lease_end_utc, 1700001000u);
    CHECK_EQ_U64(test, go_answer.site_id, 3u);
    CHECK_EQ_U64(test, go_answer.flags, 0u);
    CHECK_EQ_U64(test, go_answer.content_hash[31], 0xbbu);
    CHECK_EQ_U64(test, go_answer.text_hash[0], 0xccu);
    CHECK_EQ_U64(test, go_answer.playbook_hash[0], 0xaau);
    CHECK_EQ_U64(test, go_answer.account_bytes, 9u);
    CHECK(test, memcmp(go_answer.account, "test_user", 9u) == 0);
}

static void test_stop_is_read(ctest_t *test) {
    CHECK(test, go_build(stop_fields, STOP_TEST_FIELDS, STOP_TEST_FIELDS, NULL));
    CHECK_EQ_U64(test, go_answer.verdict, CLUB_GO_VERDICT_STOP);
    CHECK_EQ_U64(test, go_answer.before, CLUB_GO_BEFORE_PUBLISH);
    CHECK_EQ_U64(test, go_answer.code, 3u);
    CHECK(test, go_build(stop_fields, STOP_TEST_FIELDS, 5u, "47"));
    CHECK_EQ_U64(test, go_answer.verdict, CLUB_GO_VERDICT_STOP);
}

static void test_go_with_a_field_missing_twice_or_wrong(ctest_t *test) { go_each_field(test, go_fields, GO_TEST_FIELDS); }

static void test_stop_with_a_field_missing_twice_or_wrong(ctest_t *test) { go_each_field(test, stop_fields, STOP_TEST_FIELDS); }

static void test_other_forms_are_no_answer(ctest_t *test) {
    static const go_test_field more = {.name = "note", .value = "1"};
    static const go_test_field code = {.name = "code", .value = "1"};
    static const char *const whole[] = {"", "{}", "[]", "null", "{\"status\":\"ok\",\"lease_end_utc\":1700001000}", "{\"status\":\"go\"}"};
    (void)go_build(go_fields, GO_TEST_FIELDS, GO_TEST_FIELDS, NULL);
    go_add("{}");
    CHECK(test, !go_read());
    for (size_t index = 0u; index < 2u; index++) {
        (void)go_build(go_fields, GO_TEST_FIELDS, GO_TEST_FIELDS, NULL);
        go_text_len--;
        go_add_field(index == 0u ? &more : &code, "1");
        go_add("}");
        CHECK(test, !go_read());
    }
    for (size_t index = 0u; index < sizeof whole / sizeof whole[0]; index++) {
        go_text_len = 0u;
        go_add(whole[index]);
        CHECK(test, !go_read());
    }
}

static void test_a_cut_answer_is_no_answer(ctest_t *test) {
    (void)go_build(go_fields, GO_TEST_FIELDS, GO_TEST_FIELDS, NULL);
    size_t whole = go_text_len;
    CHECK(test, whole > 300u);
    for (go_text_len = 0u; go_text_len < whole; go_text_len++) CHECK(test, !go_read());
    CHECK(test, go_read());
}

static void go_change(club_go_answer *answer, uint8_t what) {
    if (what == CLUB_GO_OTHER_QUESTION) answer->question++;
    if (what == CLUB_GO_OTHER_JOB) answer->job_id[15] ^= 1u;
    if (what == CLUB_GO_OTHER_CONTENT) answer->content_hash[31] ^= 1u;
    if (what == CLUB_GO_OTHER_TEXT) answer->text_hash[31] ^= 1u;
    if (what == CLUB_GO_OTHER_SITE) answer->site_id++;
    if (what == CLUB_GO_OTHER_PLAYBOOK) answer->playbook_hash[31] ^= 1u;
    if (what == CLUB_GO_OTHER_FLAGS) answer->flags ^= 2u;
    if (what == CLUB_GO_OTHER_ACCOUNT) answer->account[8] = 's';
}

static void test_each_difference_is_named(ctest_t *test) {
    static club_go_answer wanted, changed;
    CHECK(test, go_build(go_fields, GO_TEST_FIELDS, GO_TEST_FIELDS, NULL));
    wanted = go_answer;
    CHECK_EQ_U64(test, club_go_differs(&go_answer, &wanted), CLUB_GO_SAME);
    for (uint8_t what = CLUB_GO_OTHER_QUESTION; what <= CLUB_GO_OTHER_ACCOUNT; what++) {
        changed = wanted;
        go_change(&changed, what);
        CHECK_EQ_U64(test, club_go_differs(&changed, &wanted), what);
    }
    changed = wanted;
    changed.before = CLUB_GO_BEFORE_PUBLISH;
    CHECK_EQ_U64(test, club_go_differs(&changed, &wanted), CLUB_GO_OTHER_QUESTION);
    changed = wanted;
    changed.lease_seq++;
    CHECK_EQ_U64(test, club_go_differs(&changed, &wanted), CLUB_GO_OTHER_JOB);
}

static void test_no_account_named_is_a_difference(ctest_t *test) {
    static club_go_answer wanted, answer;
    CHECK(test, go_build(go_fields, GO_TEST_FIELDS, GO_TEST_FIELDS, NULL));
    wanted = go_answer;
    memset(wanted.account, 0, sizeof wanted.account);
    wanted.account_bytes = 0u;
    answer = wanted;
    CHECK_EQ_U64(test, club_go_differs(&answer, &wanted), CLUB_GO_OTHER_ACCOUNT);
}

static void test_a_stop_for_another_act_is_not_ours(ctest_t *test) {
    static club_go_answer wanted;
    CHECK(test, go_build(stop_fields, STOP_TEST_FIELDS, STOP_TEST_FIELDS, NULL));
    wanted = go_answer;
    CHECK_EQ_U64(test, club_go_differs(&go_answer, &wanted), CLUB_GO_SAME);
    wanted.question++;
    CHECK_EQ_U64(test, club_go_differs(&go_answer, &wanted), CLUB_GO_OTHER_QUESTION);
}

static void test_names_of_accounts(ctest_t *test) {
    static const char *const good[] = {"\"Club \\u0410\\u0431\"", "\"a\\\\b\"", "\"\\ud83d\\ude00 x\"", "\"O'Neil\"", "\"\\u0041\""};
    static const char *const bad[] = {"\"a  b\"", "\"a \"", "\"a\\u200bb\"", "\"a\\u202eb\"", "\"a\\u2028b\"", "\"a\\u00adb\"", "\"a\\u00a0b\"",
                                      "\"a\\u0085b\"", "\"a\\u007fb\"", "\"a\\u0000b\"", "\"\\ufeffa\"", "\"a\\\"b\"", "\"a\\ud83d\"", "\"a\x80\""};
    for (size_t index = 0u; index < sizeof good / sizeof good[0]; index++) CHECK(test, go_build(go_fields, GO_TEST_FIELDS, 11u, good[index]));
    for (size_t index = 0u; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !go_build(go_fields, GO_TEST_FIELDS, 11u, bad[index]));
    CHECK(test, go_build(go_fields, GO_TEST_FIELDS, 11u, "\"\\u0041\\u0062\""));
    CHECK_EQ_U64(test, go_answer.account_bytes, 2u);
    CHECK(test, memcmp(go_answer.account, "Ab", 2u) == 0);
}

static void test_a_longer_name_that_holds_the_right_one(ctest_t *test) {
    static club_go_answer wanted;
    CHECK(test, go_build(go_fields, GO_TEST_FIELDS, GO_TEST_FIELDS, NULL));
    wanted = go_answer;
    CHECK(test, go_build(go_fields, GO_TEST_FIELDS, 11u, "\"test_user 2\""));
    CHECK_EQ_U64(test, club_go_differs(&go_answer, &wanted), CLUB_GO_OTHER_ACCOUNT);
    CHECK_EQ_U64(test, club_go_differs(&wanted, &go_answer), CLUB_GO_OTHER_ACCOUNT);
}

static void test_the_longest_account(ctest_t *test) {
    static char name[CLUB_GO_ACCOUNT_MAX + 4u];
    memset(name, 'n', sizeof name);
    CHECK(test, club_go_account_ok((core_str_t){name, CLUB_GO_ACCOUNT_MAX}));
    CHECK(test, !club_go_account_ok((core_str_t){name, CLUB_GO_ACCOUNT_MAX + 1u}));
    CHECK(test, !club_go_account_ok((core_str_t){name, 0u}));
    CHECK(test, !club_go_account_ok((core_str_t){NULL, 0u}));
}

CTEST_SUITE("club_go",
            {"go_is_read", test_go_is_read},
            {"stop_is_read", test_stop_is_read},
            {"go_with_a_field_missing_twice_or_wrong", test_go_with_a_field_missing_twice_or_wrong},
            {"stop_with_a_field_missing_twice_or_wrong", test_stop_with_a_field_missing_twice_or_wrong},
            {"other_forms_are_no_answer", test_other_forms_are_no_answer},
            {"a_cut_answer_is_no_answer", test_a_cut_answer_is_no_answer},
            {"each_difference_is_named", test_each_difference_is_named},
            {"no_account_named_is_a_difference", test_no_account_named_is_a_difference},
            {"a_stop_for_another_act_is_not_ours", test_a_stop_for_another_act_is_not_ours},
            {"names_of_accounts", test_names_of_accounts},
            {"a_longer_name_that_holds_the_right_one", test_a_longer_name_that_holds_the_right_one},
            {"the_longest_account", test_the_longest_account})
