#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

static const int64_t day_us = (int64_t)86400 * 1000000;

static passkeys_keys keys;
static passkeys_sessions sessions;

static void t_nobody_without_a_passkey_touches(ctest_t *test) {
    passkeys_holder nobody = {.person = 1, .owner = true};
    memset(&keys, 0, sizeof keys);
    CHECK_EQ_I64(test, passkeys_may_touch(&keys, nobody, PASSKEYS_TOUCH_ADDS), PASSKEYS_HAS_NONE);
    CHECK_EQ_I64(test, passkeys_may_touch(&keys, nobody, PASSKEYS_TOUCH_OTHER), PASSKEYS_HAS_NONE);
}

static void t_an_id_of_a_wrong_length_is_refused(ctest_t *test) {
    static const uint8_t bytes[PASSKEYS_ID_MOST + 1];
    memset(&keys, 0, sizeof keys);
    CHECK_EQ_I64(test, passkeys_may_add(&keys, 1, (passkeys_id){bytes, PASSKEYS_ID_LEAST - 1}), PASSKEYS_ID_UNREADABLE);
    CHECK_EQ_I64(test, passkeys_may_add(&keys, 1, (passkeys_id){bytes, PASSKEYS_ID_LEAST}), PASSKEYS_ALLOWED);
    CHECK_EQ_I64(test, passkeys_may_add(&keys, 1, (passkeys_id){bytes, PASSKEYS_ID_MOST}), PASSKEYS_ALLOWED);
    CHECK_EQ_I64(test, passkeys_may_add(&keys, 1, (passkeys_id){bytes, PASSKEYS_ID_MOST + 1}), PASSKEYS_ID_UNREADABLE);
}

static void t_an_id_that_begins_like_another_is_its_own(ctest_t *test) {
    static const uint8_t bytes[PASSKEYS_ID_LEAST + 1];
    memset(&keys, 0, sizeof keys);
    keys.count = 1;
    keys.rows[0].key = 1;
    keys.rows[0].id_bytes = PASSKEYS_ID_LEAST;
    CHECK_EQ_I64(test, passkeys_may_add(&keys, 1, (passkeys_id){bytes, PASSKEYS_ID_LEAST}), PASSKEYS_ID_KNOWN);
    CHECK_EQ_I64(test, passkeys_may_add(&keys, 1, (passkeys_id){bytes, PASSKEYS_ID_LEAST + 1}), PASSKEYS_ALLOWED);
}

static void t_a_count_past_the_table_is_read_as_the_table(ctest_t *test) {
    memset(&keys, 0, sizeof keys);
    memset(&sessions, 0, sizeof sessions);
    keys.count = UINT32_MAX;
    sessions.count = UINT32_MAX;
    CHECK_EQ_U64(test, passkeys_count_of(&keys, 0), PASSKEYS_KEYS_MOST);
    CHECK_EQ_U64(test, passkeys_sessions_of(&sessions, 0), PASSKEYS_SESSIONS_MOST);
    CHECK(test, passkeys_key_of(&keys, 5) == NULL && passkeys_session_of(&sessions, 5) == NULL);
    CHECK_EQ_I64(test, passkeys_may_open(&sessions, 5), PASSKEYS_ALL_FULL);
}

static void t_number_zero_is_nobody(ctest_t *test) {
    memset(&keys, 0, sizeof keys);
    memset(&sessions, 0, sizeof sessions);
    keys.count = 1;
    sessions.count = 1;
    CHECK(test, passkeys_key_of(&keys, 0) == NULL);
    CHECK(test, passkeys_session_of(&sessions, 0) == NULL);
}

static void t_a_session_is_good_until_its_end_and_never_without_a_time(ctest_t *test) {
    passkeys_session session = {.until_us = 100, .session = 1};
    CHECK(test, passkeys_session_good(&session, 99));
    CHECK(test, !passkeys_session_good(&session, 100));
    CHECK(test, !passkeys_session_good(&session, INT64_MIN));
    CHECK_EQ_I64(test, passkeys_session_end(5), 30 * day_us + 5);
    CHECK_EQ_I64(test, passkeys_session_end(INT64_MAX - 1), INT64_MAX);
}

static void t_a_day_begins_at_midnight(ctest_t *test) {
    CHECK_EQ_U64(test, passkeys_day_of(INT64_MIN), 0);
    CHECK_EQ_U64(test, passkeys_day_of(20 * day_us - 1), 19);
    CHECK_EQ_U64(test, passkeys_day_of(20 * day_us), 20);
    CHECK_EQ_U64(test, passkeys_day_of(INT64_MAX), UINT16_MAX);
}

CTEST_SUITE("passkeys_rules", {"nobody_without_a_passkey_touches", t_nobody_without_a_passkey_touches},
            {"an_id_of_a_wrong_length_is_refused", t_an_id_of_a_wrong_length_is_refused},
            {"an_id_that_begins_like_another_is_its_own", t_an_id_that_begins_like_another_is_its_own},
            {"a_count_past_the_table_is_read_as_the_table", t_a_count_past_the_table_is_read_as_the_table},
            {"number_zero_is_nobody", t_number_zero_is_nobody},
            {"a_session_is_good_until_its_end_and_never_without_a_time",
             t_a_session_is_good_until_its_end_and_never_without_a_time},
            {"a_day_begins_at_midnight", t_a_day_begins_at_midnight})
