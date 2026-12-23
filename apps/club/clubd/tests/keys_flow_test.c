#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/keys_kit.h"
#include "ctest/ctest.h"

static const char own_origin[] = "https://keys.example.org";
static const char page_address[] = "https://keys.example.org/keys";
static const char ask_list[] = "\"action\":\"keys\"";

static bool in_use(const char *value) {
    core_str_t found = secrets_for_host(&clubd_kit_sim.memory.store, core_str_from_cstr("TELEGRAM_BOT_TOKEN"), core_str_from_cstr("api.telegram.org"));
    return core_str_eq(found, core_str_from_cstr(value));
}

static bool driver_holds(const char *value) {
    core_str_t memory = {(const char *)&clubd_kit_sim.memory.keys.server, sizeof clubd_kit_sim.memory.keys.server};
    return core_str_find(memory, core_str_from_cstr(value)) != CORE_NPOS;
}

static void check_values_nowhere(ctest_t *test) {
    CHECK(test, keys_kit_found("Invented concert") > 0);
    CHECK_EQ_U64(test, keys_kit_found("zz-invented-"), 0);
    CHECK_EQ_U64(test, keys_kit_found("first-token-value"), 0);
    CHECK_EQ_U64(test, keys_kit_found("second-token-value"), 0);
    CHECK_EQ_U64(test, keys_kit_found("1000000001:"), 0);
    CHECK_EQ_U64(test, keys_kit_found("1000000002:"), 0);
}

static void check_sent(ctest_t *test, uint32_t first, uint32_t second) {
    CHECK_EQ_U64(test, keys_kit_sent.first_used, first);
    CHECK_EQ_U64(test, keys_kit_sent.second_used, second);
    CHECK_EQ_U64(test, keys_kit_sent.posts, first + second);
}

static void t_a_key_from_the_page_sends_the_next_post(ctest_t *test) {
    CHECK(test, keys_kit_start() && keys_kit_channel_ready());
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200);
    CHECK(test, in_use(keys_kit_first) && !driver_holds("zz-invented-"));
    CHECK(test, keys_kit_post_due(1));
    check_sent(test, 1, 0);
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_second), 200);
    CHECK(test, keys_kit_post_due(2));
    check_sent(test, 1, 1);
    CHECK_EQ_U64(test, clubd_kit_sim.starts, 1);
    check_values_nowhere(test);
    CHECK(test, clubd_kit_stopped());
}

static void t_a_removed_key_sends_nothing(ctest_t *test) {
    CHECK(test, keys_kit_start() && keys_kit_channel_ready());
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200);
    CHECK_EQ_U64(test, keys_kit_change("POST", "/remove", ""), 200);
    CHECK(test, in_use(""));
    CHECK(test, keys_kit_post_due(1));
    check_sent(test, 0, 0);
    check_values_nowhere(test);
    CHECK(test, keys_kit_restart());
    CHECK(test, in_use(""));
    check_sent(test, 0, 0);
    CHECK(test, clubd_kit_stopped());
}

static const char *old_key_and(const char *lines) {
    static char text[1024];
    int wrote = snprintf(text, sizeof text, "%sTELEGRAM_BOT_TOKEN=%s\nTELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\n", lines, keys_kit_first);
    return wrote > 0 && (size_t)wrote < sizeof text ? text : "";
}

static void t_a_removed_key_sends_nothing_when_the_book_is_damaged(ctest_t *test) {
    CHECK(test, keys_kit_start() && keys_kit_channel_ready());
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_second), 200);
    CHECK_EQ_U64(test, keys_kit_change("POST", "/remove", ""), 200);
    CHECK(test, keys_kit_credentials(keys_kit_owner, old_key_and(keys_kit_lines)) && keys_kit_put("keys.book", "damaged"));
    CHECK(test, keys_kit_restart() && in_use(""));
    CHECK(test, keys_kit_post_due(1));
    check_sent(test, 0, 0);
    check_values_nowhere(test);
    CHECK(test, clubd_kit_stopped());
}

static bool removed_beside_an_old_value(void) {
    if (!keys_kit_start() || !keys_kit_channel_ready()) return false;
    if (keys_kit_change("PUT", "", keys_kit_second) != 200 || keys_kit_change("POST", "/remove", "") != 200) return false;
    return keys_kit_credentials(keys_kit_owner, old_key_and(keys_kit_lines));
}

static bool restarted_with_a_damaged_book_and_the_file_for_a_new_one(void) {
    return keys_kit_put("keys.book", "damaged") && keys_kit_put("keys.new", "") && keys_kit_restart();
}

static void t_a_removed_key_sends_nothing_after_a_damaged_book_is_moved_away(ctest_t *test) {
    CHECK(test, removed_beside_an_old_value());
    CHECK(test, restarted_with_a_damaged_book_and_the_file_for_a_new_one() && in_use(""));
    CHECK(test, keys_kit_drop("keys.book") && keys_kit_restart() && in_use(""));
    CHECK(test, keys_kit_post_due(1));
    check_sent(test, 0, 0);
    CHECK(test, clubd_kit_stopped());
}

static void t_without_the_lines_a_post_goes_out_with_the_credentials_files_key(ctest_t *test) {
    CHECK(test, keys_kit_start() && keys_kit_channel_ready());
    CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "a new key book was started"), 1);
    CHECK(test, keys_kit_credentials(keys_kit_owner, old_key_and("")) && keys_kit_put("keys.book", "damaged"));
    CHECK(test, keys_kit_restart() && in_use(keys_kit_first));
    CHECK(test, keys_kit_post_due(1));
    check_sent(test, 1, 0);
    CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "key book"), 1);
    CHECK(test, clubd_kit_stopped());
}

static void t_a_key_is_still_there_after_a_restart(ctest_t *test) {
    CHECK(test, keys_kit_start() && keys_kit_channel_ready());
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200);
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_second), 200);
    CHECK(test, keys_kit_restart() && in_use(keys_kit_second));
    CHECK_EQ_U64(test, keys_kit_change("POST", "/back", ""), 200);
    CHECK(test, in_use(keys_kit_first));
    CHECK(test, keys_kit_restart() && in_use(keys_kit_first));
    CHECK(test, keys_kit_post_due(1));
    check_sent(test, 1, 0);
    check_values_nowhere(test);
    CHECK(test, clubd_kit_stopped());
}

static void t_the_list_tells_the_key_and_the_address(ctest_t *test) {
    CHECK(test, keys_kit_start());
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200);
    CHECK(test, keys_kit_call("caller01", "posting", ask_list));
    CHECK(test, strstr(keys_kit_reply, page_address) != NULL);
    CHECK(test, strstr(keys_kit_reply, "zz-invented-") == NULL);
    CHECK(test, keys_kit_credentials(keys_kit_owner, "") && keys_kit_restart());
    CHECK(test, keys_kit_call("caller01", "posting", ask_list));
    CHECK(test, strstr(keys_kit_reply, page_address) == NULL);
    CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "no key page"), 0);
    CHECK(test, clubd_kit_stopped());
}

static void check_page(ctest_t *test, const char *token_name, const char *origin, uint16_t status) {
    keys_kit_ask ask = {"GET /keys/list", token_name, origin, NULL, ""};
    CHECK_EQ_U64(test, keys_kit_ask_page(&ask), status);
}

static void t_only_the_pages_own_audience_and_origin_are_let_in(ctest_t *test) {
    CHECK(test, keys_kit_start());
    check_page(test, "wrong_audience", own_origin, 200);
    check_page(test, "caller01", own_origin, 401);
    check_page(test, "caller02", own_origin, 401);
    check_page(test, "wrong_audience", "https://other.example.org", 403);
    CHECK(test, !keys_kit_call("wrong_audience", "posting", ask_list));
    CHECK(test, clubd_kit_stopped());
}

static void t_a_signed_in_person_who_is_no_owner_gets_nothing(ctest_t *test) {
    CHECK(test, keys_kit_start());
    CHECK(test, keys_kit_credentials("caller03@example.org", keys_kit_lines) && keys_kit_restart());
    check_page(test, "wrong_audience", own_origin, 403);
    CHECK(test, strstr(keys_kit_reply, "TELEGRAM") == NULL);
    CHECK(test, clubd_kit_stopped());
}

static void t_every_change_needs_its_content_type(ctest_t *test) {
    static const char *const tails[] = {"", "/back", "/remove"};
    CHECK(test, keys_kit_start());
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200);
    for (uint32_t index = 0; index < 3; index++) {
        const char *method = index == 0 ? "PUT" : "POST";
        const char *body = index == 0 ? keys_kit_second : "";
        CHECK_EQ_U64(test, keys_kit_change_typed(method, tails[index], "application/x-www-form-urlencoded", body), 415);
        CHECK(test, in_use(keys_kit_first));
    }
    CHECK(test, clubd_kit_stopped());
}

CTEST_SUITE("clubd_keys_flow",
            {"a_key_from_the_page_sends_the_next_post", t_a_key_from_the_page_sends_the_next_post},
            {"a_removed_key_sends_nothing", t_a_removed_key_sends_nothing},
            {"a_removed_key_sends_nothing_when_the_book_is_damaged", t_a_removed_key_sends_nothing_when_the_book_is_damaged},
            {"a_removed_key_sends_nothing_after_a_damaged_book_is_moved_away",
             t_a_removed_key_sends_nothing_after_a_damaged_book_is_moved_away},
            {"without_the_lines_a_post_goes_out_with_the_credentials_files_key",
             t_without_the_lines_a_post_goes_out_with_the_credentials_files_key},
            {"a_key_is_still_there_after_a_restart", t_a_key_is_still_there_after_a_restart},
            {"the_list_tells_the_key_and_the_address", t_the_list_tells_the_key_and_the_address},
            {"only_the_pages_own_audience_and_origin_are_let_in", t_only_the_pages_own_audience_and_origin_are_let_in},
            {"a_signed_in_person_who_is_no_owner_gets_nothing", t_a_signed_in_person_who_is_no_owner_gets_nothing},
            {"every_change_needs_its_content_type", t_every_change_needs_its_content_type})
