#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

enum { NUMBERS_TOOL_SETTINGS = 2, NUMBERS_TOOL_SET = 3, NUMBERS_INVALID = 4 };

static sources_setup_bench numbers_bench;
static char numbers_reply[1024];

static void numbers_call(ctest_t *test, uint16_t tool, const char *args) {
    call_reply fixed;
    CHECK(test, sources_setup_audit_call(&numbers_bench, tool, args));
    CHECK(test, sources_setup_audit_last_reply(&numbers_bench, &fixed, numbers_reply, sizeof numbers_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0U);
}

static void numbers_are(ctest_t *test, const char *account, const char *location) {
    reviews_shared_target target;
    CHECK(test, reviews_in_target(sources_setup_bench_reviews(), &target));
    CHECK(test, core_str_eq(target.account, core_str_from_cstr(account)));
    CHECK(test, core_str_eq(target.location, core_str_from_cstr(location)));
}

static void numbers_refused(ctest_t *test, const char *args, const char *reply) {
    sources_setup_audit_case spec = {.tool = NUMBERS_TOOL_SET, .outcome = NUMBERS_INVALID, .args = args,
                                     .reply = reply};
    CHECK(test, sources_setup_audit_refuse(test, &numbers_bench, &spec));
}

static void t_the_two_numbers_are_taken_together(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&numbers_bench));
    numbers_call(test, NUMBERS_TOOL_SET, "{\"source\":\"reviews\",\"account_id\":\"100001\",\"location_id\":\"200002\"}");
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&numbers_bench, SOURCES_REVIEWS_TARGET), 1U);
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&numbers_bench, SOURCES_CLOCK_WAKE), 1U);
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&numbers_bench, SOURCES_SOURCE_ENABLED_SET), 0U);
    numbers_are(test, "100001", "200002");
}

static void t_one_number_alone_changes_only_itself(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&numbers_bench));
    numbers_call(test, NUMBERS_TOOL_SET, "{\"source\":\"reviews\",\"account_id\":\"100001\",\"location_id\":\"200002\"}");
    numbers_call(test, NUMBERS_TOOL_SET, "{\"source\":\"reviews\",\"location_id\":\"7\"}");
    numbers_are(test, "100001", "7");
    numbers_call(test, NUMBERS_TOOL_SET, "{\"source\":\"reviews\",\"account_id\":\"12345678901234567890123456789012\"}");
    numbers_are(test, "12345678901234567890123456789012", "7");
}

static void t_the_first_number_alone_is_refused(ctest_t *test) {
    static const char together[] = "Refused: account_id and location_id are needed together.\n";
    CHECK(test, sources_setup_audit_open(&numbers_bench));
    numbers_refused(test, "{\"source\":\"reviews\",\"account_id\":\"100001\"}", together);
    numbers_refused(test, "{\"source\":\"reviews\",\"location_id\":\"200002\",\"enabled\":true}", together);
}

static void t_what_is_no_number_is_refused(ctest_t *test) {
    static const char digits[] = "Refused: account_id and location_id are 1 to 32 digits.\n";
    static const char *const rows[] = {
        "{\"source\":\"reviews\",\"account_id\":\"\",\"location_id\":\"200002\"}",
        "{\"source\":\"reviews\",\"account_id\":\"accounts/100001\",\"location_id\":\"200002\"}",
        "{\"source\":\"reviews\",\"account_id\":\"100001\",\"location_id\":\"2 2\"}",
        "{\"source\":\"reviews\",\"account_id\":100001,\"location_id\":\"200002\"}",
        "{\"source\":\"reviews\",\"account_id\":\"100001\",\"location_id\":\"123456789012345678901234567890123\"}"};
    CHECK(test, sources_setup_audit_open(&numbers_bench));
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) numbers_refused(test, rows[index], digits);
}

static void t_the_numbers_belong_to_the_reviews(ctest_t *test) {
    static const char other[] = "Refused: account_id and location_id belong to the source reviews.\n";
    CHECK(test, sources_setup_audit_open(&numbers_bench));
    numbers_refused(test, "{\"source\":\"telegram\",\"account_id\":\"100001\",\"location_id\":\"200002\"}", other);
    numbers_refused(test, "{\"source\":\"hooks\",\"account_id\":\"100001\"}", other);
    numbers_refused(test, "{\"source\":\"submit\",\"location_id\":\"200002\"}", other);
}

static void t_the_settings_say_whether_the_numbers_are_set(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&numbers_bench));
    numbers_call(test, NUMBERS_TOOL_SETTINGS, "{}");
    CHECK(test, strstr(numbers_reply, "\"numbers_set\":0}") != NULL);
    numbers_call(test, NUMBERS_TOOL_SET, "{\"source\":\"reviews\",\"account_id\":\"100001\",\"location_id\":\"200002\"}");
    CHECK(test, strstr(numbers_reply, "100001") == NULL);
    numbers_call(test, NUMBERS_TOOL_SETTINGS, "{}");
    CHECK(test, strstr(numbers_reply, "\"numbers_set\":1}") != NULL);
    CHECK(test, strstr(numbers_reply, "100001") == NULL && strstr(numbers_reply, "200002") == NULL);
}

CTEST_SUITE("sources_setup_numbers",
            {"the_two_numbers_are_taken_together", t_the_two_numbers_are_taken_together},
            {"one_number_alone_changes_only_itself", t_one_number_alone_changes_only_itself},
            {"the_first_number_alone_is_refused", t_the_first_number_alone_is_refused},
            {"what_is_no_number_is_refused", t_what_is_no_number_is_refused},
            {"the_numbers_belong_to_the_reviews", t_the_numbers_belong_to_the_reviews},
            {"the_settings_say_whether_the_numbers_are_set", t_the_settings_say_whether_the_numbers_are_set})
