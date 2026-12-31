#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/rootswap/tests/swap_kit.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"
#include "lib/fmt/sha256/sha256.h"

enum { SOME_TURNS = 4, STATUS_OK = 200, STATUS_AWAY = 503, SECOND_MS = 1000, MINUTE_SECONDS = 60 };
enum { ANSWERS = 3, ANSWER_BYTES = 4096, FILE_MODE = 0600 };

static const char KEY_REST[] = "\"kty\":\"RSA\",\"alg\":\"RS256\",\"use\":\"sig\",\"e\":\"AQAB\"";
static const char SETTINGS[] = "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n";
static const char UNPROVEN[] = "keys not proven: ACCESS_MODE=log and the sign-in service gave no good answer";
static bool is_silent;
static const char *mode_line = "ACCESS_MODE=enforce\n";
static unsigned char answers[ANSWERS][ANSWER_BYTES];
static uint32_t answers_kept;

static https_outcome service(void *context, const root_asked *asked) {
    const https_exchange *call = asked->exchange;
    const core_str_t document = ksfx_one_key_doc("one", ksfx_modulus_2048(), KEY_REST);
    (void)context;
    fx_exchanges++;
    *asked->reply = (https_reply){.exchanged = 1, .status = is_silent ? STATUS_AWAY : STATUS_OK};
    if (is_silent) return HTTPS_ANSWERED;
    if (document.len > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, document.ptr, document.len);
    asked->reply->body_len = core_at_most_u32(document.len, KEYSET_DOC_MAX);
    return HTTPS_ANSWERED;
}

static bool wanted(const void *state, uint32_t row, blobs_wanted *answer) {
    *answer = (blobs_wanted){.stream = row + 1u, .bytes = ANSWER_BYTES};
    return state != NULL && row < answers_kept && sha256_of(answers[row], ANSWER_BYTES, answer->hash);
}

static bool is_stored(uint32_t row) {
    char name[SHA256_BYTES * 2];
    uint8_t digest[SHA256_BYTES];
    const ports_kfs_t files = simfs_port(&drv_root_fx_blob_fs);
    memset(answers[row], (int)row + 1, ANSWER_BYTES);
    if (!sha256_of(answers[row], ANSWER_BYTES, digest)) return false;
    core_hex_write(name, digest, sizeof digest);
    return files.ops->replace(files.ctx, (core_str_t){name, sizeof name}, (ports_bytes_t){answers[row], ANSWER_BYTES}, FILE_MODE) == PORTS_KFS_OK;
}

static bool keeps_answers(void) {
    fx_bindings[fx_config.binding_count++] = (root_binding){.system = FX_FRONT, .kind = FX_PART, .reply = FX_STORED, .driver = ROOT_DRIVER_BLOBS};
    fx_bindings[fx_config.binding_count++] = (root_binding){.system = FX_FRONT, .kind = FX_CLOSE, .reply = FX_STORED, .driver = ROOT_DRIVER_BLOBS};
    fx_config.kept = (root_kept){.selector = "desk.book", .wanted = wanted, .state_bytes = sizeof(fx_book), .rows = ANSWERS};
    for (uint32_t row = 0; row < answers_kept; row++) {
        if (!is_stored(row)) return false;
    }
    return true;
}

static bool has_settings(const char *mode) {
    static char text[ANSWER_BYTES];
    return snprintf(text, sizeof text, "%s%s", SETTINGS, mode) > 0 && fx_write_credentials(text);
}

static bool serves_with_keys(void) {
    root_fx_reset();
    if (!has_settings(mode_line)) return false;
    if (answers_kept > 0 && !keeps_answers()) return false;
    fx_keep_keys(true);
    fx_requests = 1;
    fx_config.pace_selector = "desk.keys";
    fx_world.transport = (root_exchanger){.exchange = service};
    is_silent = false;
    if (!swap_kit_starts() || swap_kit_turns(SOME_TURNS) != ROOT_GOING) return false;
    swap_kit.offered = true;
    return fx_exchanges == 1 && swap_kit_keys() == 1;
}

static bool passes(uint32_t seconds) {
    const uint64_t target_ms = rootswap_now(&rootswap_one) + (uint64_t)seconds * SECOND_MS;
    while (rootswap_now(&rootswap_one) < target_ms) {
        const uint64_t before = rootswap_now(&rootswap_one);
        if (swap_kit_turns(1) != ROOT_GOING) return false;
        if (rootswap_now(&rootswap_one) == before) simclock_advance(&fx_clock, SECOND_MS);
    }
    return true;
}

static void t_the_new_one_holds_its_keys_before_requests_are_read(ctest_t *test) {
    CHECK(test, serves_with_keys());
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
    CHECK_EQ_U64(test, swap_kit.keys_at_settle, 1);
    CHECK(test, swap_kit.outside_calls_at_begin == 2 && swap_kit.outside_calls_at_settle == 2);
    CHECK_EQ_I64(test, swap_kit_turns(SOME_TURNS), ROOT_GOING);
    CHECK_EQ_U64(test, fx_exchanges, 2);
}

static void t_on_the_way_back_the_old_one_holds_its_keys_too(ctest_t *test) {
    CHECK(test, serves_with_keys());
    swap_kit.settles_that_fail = 1;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0);
    CHECK(test, swap_kit_keys() == 1 && fx_exchanges == 2);
    CHECK_EQ_U64(test, fx_said_count("has no sign-in keys"), 0);
}

static bool waits_while_silent(void) {
    is_silent = true;
    return passes(ROOTSWAP_RETRY_FIRST_MS / SECOND_MS - 1u) && swap_kit.ends == 0 && swap_kit.begins == 0 && swap_kit_running() == 0 &&
           fx_exchanges == 2;
}

static void t_an_exchange_waits_for_the_sign_in_service(ctest_t *test) {
    CHECK(test, serves_with_keys());
    CHECK(test, waits_while_silent());
    CHECK_EQ_U64(test, fx_said_count("the sign-in service gives no good answer; the exchange waits for it"), 1);
    is_silent = false;
    CHECK(test, passes(4) && swap_kit_turns_until(1) == ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1 && swap_kit_keys() == 1);
}

static void t_a_service_is_asked_three_times_and_then_the_order_waits(ctest_t *test) {
    CHECK(test, serves_with_keys());
    is_silent = true;
    CHECK(test, passes(ROOTSWAP_RETRY_FIRST_MS / SECOND_MS + 5u) && swap_kit.ends == 0);
    CHECK_EQ_U64(test, fx_exchanges, 3);
    CHECK(test, passes(ROOTSWAP_RETRY_SECOND_MS / SECOND_MS));
    CHECK_EQ_U64(test, fx_exchanges, 4);
    CHECK(test, swap_kit.ends == 1 && swap_kit.end == ROOTSWAP_AT_START && swap_kit.begins == 0);
    CHECK_EQ_U64(test, fx_said_count("the next application waits for a start: the sign-in service gives no good answer"), 1);
}

static void t_kept_answers_are_read_once_and_only_with_the_keys_at_hand(ctest_t *test) {
    uint64_t before;
    answers_kept = ANSWERS;
    CHECK(test, serves_with_keys());
    before = simfs_bytes_read(&drv_root_fx_blob_fs);
    is_silent = true;
    CHECK(test, passes(ROOTSWAP_RETRY_FIRST_MS / SECOND_MS - 1u) && fx_exchanges == 2);
    CHECK_EQ_U64(test, simfs_bytes_read(&drv_root_fx_blob_fs) - before, 0);
    is_silent = false;
    CHECK(test, passes(4) && swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_SWITCHED);
    CHECK_EQ_U64(test, simfs_bytes_read(&drv_root_fx_blob_fs) - before, ANSWERS * ANSWER_BYTES);
    answers_kept = 0;
}

static void t_an_application_that_gets_no_keys_gives_way(ctest_t *test) {
    CHECK(test, serves_with_keys());
    fx_requests = 0;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0);
    CHECK(test, fx_said_error("the new application has no sign-in keys 1 s after its start"));
    CHECK(test, fx_said_error("the application before has no sign-in keys yet; who asks now may be refused"));
}

static bool is_at_hand(core_str_t host, core_str_t path) {
    const https_wire wire = {.method = core_str_from_cstr("GET"), .host = host, .path = path};
    const https_exchange exchange = {.wire = &wire};
    return rootswap_signin_kept(&rootswap_one, &(root_asked){.exchange = &exchange}, NULL);
}

static void t_only_the_same_request_is_answered_from_what_is_kept(ctest_t *test) {
    const rootswap_signin *signin = &rootswap_one.signin;
    const core_str_t other = core_str_from_cstr("other.example");
    CHECK(test, serves_with_keys());
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, is_at_hand(signin->wire.host, signin->path_written));
    CHECK(test, !is_at_hand(other, signin->path_written) && !is_at_hand(signin->wire.host, other));
    simclock_advance(&fx_clock, ROOTSWAP_SIGNIN_KEPT_MS);
    CHECK(test, !is_at_hand(signin->wire.host, signin->path_written));
}

static bool serves_and_falls_silent(const char *mode) {
    bool serves;
    mode_line = mode;
    serves = serves_with_keys();
    mode_line = "ACCESS_MODE=enforce\n";
    is_silent = true;
    return serves;
}

static bool is_kept_waiting(void) {
    return passes(MINUTE_SECONDS / 2) && swap_kit.ends == 0 && swap_kit.begins == 0 && fx_said_count("keys not proven") == 0 &&
           fx_said_count("the exchange waits for it") == 1;
}

static void t_where_nobody_is_checked_it_goes_on_and_says_so(ctest_t *test) {
    CHECK(test, serves_and_falls_silent("ACCESS_MODE=log\n"));
    CHECK(test, swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_SWITCHED && swap_kit_running() == 1);
    CHECK_EQ_STR(test, swap_kit.sentence, UNPROVEN);
    CHECK_EQ_U64(test, fx_said_count(UNPROVEN), 1);
    CHECK(test, fx_exchanges == 2 && swap_kit_keys() == 0);
    CHECK(test, !is_at_hand(rootswap_one.signin.wire.host, rootswap_one.signin.path_written));
}

static void t_where_nobody_is_checked_a_good_answer_is_used(ctest_t *test) {
    CHECK(test, serves_and_falls_silent("ACCESS_MODE=log\n"));
    is_silent = false;
    CHECK(test, swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_SWITCHED);
    CHECK_EQ_U64(test, swap_kit.keys_at_settle, 1);
    CHECK_EQ_STR(test, swap_kit.sentence, "");
    CHECK_EQ_U64(test, fx_exchanges, 2);
}

static void t_the_way_back_does_not_wait_for_keys_nobody_needs(ctest_t *test) {
    CHECK(test, serves_and_falls_silent("ACCESS_MODE=log\n"));
    swap_kit.settles_that_fail = 1;
    CHECK(test, swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0);
    CHECK_EQ_U64(test, fx_exchanges, 2);
}

static void t_only_the_word_log_in_both_settings_goes_on(ctest_t *test) {
    static const char *const strict[] = {"", "ACCESS_MODE=enforce\n"};
    for (size_t index = 0; index < sizeof strict / sizeof strict[0]; index++) {
        CHECK(test, serves_and_falls_silent(strict[index]) && is_kept_waiting());
        CHECK(test, serves_and_falls_silent(strict[index]) && has_settings("ACCESS_MODE=log\n") && is_kept_waiting());
        CHECK(test, serves_and_falls_silent("ACCESS_MODE=log\n") && has_settings(strict[index]) && is_kept_waiting());
    }
}

static void t_a_mode_nobody_knows_is_refused(ctest_t *test) {
    static const char *const unknown[] = {"ACCESS_MODE=\n", "ACCESS_MODE=LOG\n", "ACCESS_MODE=log2\n", "ACCESS_MODE=local\n"};
    for (size_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        CHECK(test, serves_and_falls_silent("ACCESS_MODE=log\n") && has_settings(unknown[index]));
        CHECK(test, passes(2) && swap_kit.end == ROOTSWAP_REFUSED && swap_kit.begins == 0 && swap_kit_running() == 0);
    }
}

static bool opens(root_memory *memory, uint32_t which) {
    uint16_t *const ports[] = {&memory->args.media_port, &memory->args.hooks_port, &memory->args.line_port, &memory->keys.port};
    if (which >= sizeof ports / sizeof ports[0]) return false;
    *ports[which] = 1;
    return true;
}

static void t_media_hooks_and_the_key_page_need_keys_in_every_mode(ctest_t *test) {
    for (uint32_t which = 0; which < 4; which++) {
        CHECK(test, serves_and_falls_silent("ACCESS_MODE=log\n"));
        CHECK(test, opens(rootswap_one.running.memory, which) && is_kept_waiting());
        CHECK(test, serves_and_falls_silent("ACCESS_MODE=log\n"));
        while (rootswap_one.step < ROOTSWAP_FOLDING) CHECK_EQ_I64(test, swap_kit_turns(1), ROOT_GOING);
        CHECK(test, opens(rootswap_one.other.memory, which) && is_kept_waiting());
    }
}

static bool reaches_folding(void) {
    while (rootswap_one.step < ROOTSWAP_FOLDING) {
        if (swap_kit_turns(1) != ROOT_GOING) return false;
    }
    return true;
}

static bool opens_pages(bool on_running, bool on_other) {
    if (on_running) rootswap_one.running.memory->pages.port = 1;
    if (!on_other) return true;
    if (!reaches_folding()) return false;
    rootswap_one.other.memory->pages.port = 1;
    return true;
}

static bool page_goes_on_without_keys(bool on_running, bool on_other) {
    if (!serves_and_falls_silent("ACCESS_MODE=log\n") || !opens_pages(on_running, on_other)) return false;
    if (swap_kit_turns_until(1) != ROOT_GOING || swap_kit.end != ROOTSWAP_SWITCHED || swap_kit_running() != 1) return false;
    if (strcmp(swap_kit.sentence, UNPROVEN) != 0 || fx_said_count(UNPROVEN) != 1) return false;
    if (fx_exchanges != 2 || swap_kit_keys() != 0) return false;
    return !is_at_hand(rootswap_one.signin.wire.host, rootswap_one.signin.path_written);
}

static void t_a_page_port_in_log_mode_goes_on_after_one_ask(ctest_t *test) {
    CHECK(test, page_goes_on_without_keys(true, false));
    CHECK(test, page_goes_on_without_keys(false, true));
    CHECK(test, page_goes_on_without_keys(true, true));
}

static bool strict_page_waits(const char *first_mode, const char *second_mode) {
    if (!serves_and_falls_silent(first_mode) || !has_settings(second_mode)) return false;
    return opens_pages(true, true) && is_kept_waiting();
}

static void t_a_page_port_in_strict_mode_waits_for_keys(ctest_t *test) {
    CHECK(test, strict_page_waits("", ""));
    CHECK(test, strict_page_waits("ACCESS_MODE=enforce\n", "ACCESS_MODE=enforce\n"));
    CHECK(test, strict_page_waits("ACCESS_MODE=enforce\n", "ACCESS_MODE=log\n"));
    CHECK(test, strict_page_waits("ACCESS_MODE=log\n", "ACCESS_MODE=enforce\n"));
}

static void t_a_page_port_on_the_way_back_in_log_mode_goes_on(ctest_t *test) {
    CHECK(test, serves_and_falls_silent("ACCESS_MODE=log\n") && opens_pages(true, true));
    swap_kit.settles_that_fail = 1;
    CHECK(test, swap_kit_turns_until(1) == ROOT_GOING && swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0);
    CHECK(test, fx_exchanges == 2 && swap_kit_keys() == 0);
}

static bool reaches_returning(void) {
    for (uint32_t turn = 0; turn < SWAP_KIT_TURNS && rootswap_one.step != ROOTSWAP_RETURNING; turn++) {
        if (rootswap_one.step == ROOTSWAP_OPENING) simclock_advance(&fx_clock, ROOTSWAP_READY_MS);
        if (swap_kit_turns(1) != ROOT_GOING) return false;
    }
    return rootswap_one.step == ROOTSWAP_RETURNING;
}

static bool returning_waits_until(uint64_t deadline) {
    while (rootswap_one.step == ROOTSWAP_RETURNING && swap_kit_turns(1) == ROOT_GOING) continue;
    return rootswap_now(&rootswap_one) >= deadline && rootswap_one.step == ROOTSWAP_ANSWERING;
}

static void t_a_page_port_on_the_way_back_in_strict_mode_waits_for_keys(ctest_t *test) {
    uint64_t deadline;
    CHECK(test, serves_with_keys() && opens_pages(true, true));
    fx_requests = 0;
    CHECK(test, reaches_returning() && rootswap_signin_misses(&rootswap_one));
    deadline = rootswap_one.until_ms;
    CHECK(test, deadline == rootswap_now(&rootswap_one) + ROOTSWAP_READY_MS && fx_said_count("has no sign-in keys yet") == 0);
    CHECK(test, returning_waits_until(deadline));
    CHECK(test, fx_said_error("the application before has no sign-in keys yet; who asks now may be refused"));
}

static void t_a_page_port_on_the_way_back_in_strict_mode_holds_keys(ctest_t *test) {
    CHECK(test, serves_with_keys() && opens_pages(true, true));
    swap_kit.settles_that_fail = 1;
    CHECK_EQ_I64(test, swap_kit_turns_until(1), ROOT_GOING);
    CHECK(test, swap_kit.end == ROOTSWAP_BACK && swap_kit_running() == 0);
    CHECK(test, swap_kit_keys() == 1 && fx_exchanges == 2 && fx_said_count("has no sign-in keys") == 0);
}

CTEST_SUITE("rootswap_signin",
            {"the_new_one_holds_its_keys_before_requests_are_read", t_the_new_one_holds_its_keys_before_requests_are_read},
            {"on_the_way_back_the_old_one_holds_its_keys_too", t_on_the_way_back_the_old_one_holds_its_keys_too},
            {"an_exchange_waits_for_the_sign_in_service", t_an_exchange_waits_for_the_sign_in_service},
            {"a_service_is_asked_three_times_and_then_the_order_waits", t_a_service_is_asked_three_times_and_then_the_order_waits},
            {"kept_answers_are_read_once_and_only_with_the_keys_at_hand", t_kept_answers_are_read_once_and_only_with_the_keys_at_hand},
            {"an_application_that_gets_no_keys_gives_way", t_an_application_that_gets_no_keys_gives_way},
            {"only_the_same_request_is_answered_from_what_is_kept", t_only_the_same_request_is_answered_from_what_is_kept},
            {"where_nobody_is_checked_it_goes_on_and_says_so", t_where_nobody_is_checked_it_goes_on_and_says_so},
            {"where_nobody_is_checked_a_good_answer_is_used", t_where_nobody_is_checked_a_good_answer_is_used},
            {"the_way_back_does_not_wait_for_keys_nobody_needs", t_the_way_back_does_not_wait_for_keys_nobody_needs},
            {"only_the_word_log_in_both_settings_goes_on", t_only_the_word_log_in_both_settings_goes_on},
            {"a_mode_nobody_knows_is_refused", t_a_mode_nobody_knows_is_refused},
            {"media_hooks_and_the_key_page_need_keys_in_every_mode", t_media_hooks_and_the_key_page_need_keys_in_every_mode},
            {"a_page_port_in_log_mode_goes_on_after_one_ask", t_a_page_port_in_log_mode_goes_on_after_one_ask},
            {"a_page_port_in_strict_mode_waits_for_keys", t_a_page_port_in_strict_mode_waits_for_keys},
            {"a_page_port_on_the_way_back_in_log_mode_goes_on", t_a_page_port_on_the_way_back_in_log_mode_goes_on},
            {"a_page_port_on_the_way_back_in_strict_mode_waits_for_keys", t_a_page_port_on_the_way_back_in_strict_mode_waits_for_keys},
            {"a_page_port_on_the_way_back_in_strict_mode_holds_keys", t_a_page_port_on_the_way_back_in_strict_mode_holds_keys})
