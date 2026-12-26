#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/edge/doorsign/doortalk.h"

static doortalk_result result;
static const passkeys_used used = {.key = 11, .person = 3, .purpose = 1};

static bool nothing_said(void) {
    return result.status == DOORTALK_NOT_NOW && result.event_count == 0u && result.answer_bytes == 2u &&
           result.token[0] == '\0';
}

static void events_stand_one_behind_the_other(ctest_t *test) {
    doortalk_start(&result);
    CHECK(test, nothing_said());
    doortalk_say(&result, &passkeys_used_entry, &used);
    doortalk_say_more(&result, core_str_from_cstr("abc"));
    doortalk_say(&result, &passkeys_used_entry, &used);
    CHECK_EQ_U64(test, result.event_count, 2);
    CHECK_EQ_U64(test, result.events[0].bytes, sizeof used + 3u);
    CHECK(test, result.events[1].payload == result.payload + sizeof used + 8u);
}

static void an_event_without_room_takes_all_back(ctest_t *test) {
    static const uint8_t large[DOORTALK_PAYLOAD_ROOM];
    doortalk_start(&result);
    for (size_t index = 0; index < DOORTALK_EVENTS_MOST; index++) {
        doortalk_say(&result, &passkeys_used_entry, &used);
    }
    CHECK_EQ_U64(test, result.event_count, DOORTALK_EVENTS_MOST);
    doortalk_say(&result, &passkeys_used_entry, &used);
    CHECK(test, nothing_said());
    doortalk_start(&result);
    doortalk_say(&result, &passkeys_used_entry, &used);
    doortalk_answer(&result, DOORTALK_GOOD);
    doortalk_say_more(&result, (core_str_t){(const char *)large, sizeof large - sizeof used + 1u});
    CHECK(test, nothing_said());
    doortalk_say(&result, &passkeys_used_entry, &used);
    CHECK(test, nothing_said());
}

static void a_session_without_room_has_no_token(ctest_t *test) {
    static const passkeys_sessions sessions;
    static const uint8_t random[DOORTALK_RANDOM_BYTES] = {1};
    doortalk_numbers numbers = {0};
    doortalk_session session = {.numbers = &numbers, .sessions = &sessions, .random = random, .person = 3, .key = 11};
    doortalk_start(&result);
    for (size_t index = 0; index < DOORTALK_EVENTS_MOST; index++) {
        doortalk_say(&result, &passkeys_used_entry, &used);
    }
    doortalk_session_open(&session, &result);
    CHECK(test, nothing_said());
}

CTEST_SUITE("doortalk_result", {"events_stand_one_behind_the_other", events_stand_one_behind_the_other},
    {"an_event_without_room_takes_all_back", an_event_without_room_takes_all_back},
    {"a_session_without_room_has_no_token", a_session_without_room_has_no_token})
