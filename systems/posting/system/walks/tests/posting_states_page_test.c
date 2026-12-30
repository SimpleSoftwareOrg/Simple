#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/walks/tests/posting_claims_page.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { STATES_WAIT_ROUNDS = 12, STATES_WAIT_S = 600 };

typedef struct states_story {
    const char *start;
    const char *holds;
    const char *steps;
    bool at_once;
} states_story;

static claims_page states_page;

static void states_key(ctest_t *test, uint32_t change, bool is_set) {
    channels_key_changed event = {.at_utc = walk_clock(), .change = change, .key = POSTING_KEYS_TELEGRAM_BOT_LIVE, .person = 1u,
                                  .action = is_set ? CHANNELS_KEY_SET : CHANNELS_KEY_REMOVED, .is_set = is_set ? 1u : 0u};
    event.fingerprint[0] = is_set ? 0x42u : 0u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static void states_disabled(ctest_t *test) {
    unsigned char room[sizeof(editorial_channel_set) + 4u] = {0};
    const editorial_channel_set item = {.channel = walk_now()->channel, .mode = EDITORIAL_MODE_API, .lang_count = 1u, .name_bytes = 4u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE);
    walk_now()->is_off = 1u;
}

static void states_hold(ctest_t *test, const char *holds) {
    states_key(test, 1u, true);
    if (strchr(holds, 'd') != NULL) states_disabled(test);
    if (strchr(holds, 'k') != NULL) states_key(test, 2u, false);
    if (strchr(holds, 'o') != NULL && walk_now()->is_off == 0) (void)walk_act(test, 's');
}

static void states_wait(void) {
    for (uint32_t round = 1u; round <= STATES_WAIT_ROUNDS; round++) {
        walk_pass(round == STATES_WAIT_ROUNDS ? 60u : 5u);
    }
    walk_pass(STATES_WAIT_S);
    walk_pass(5u);
}

static bool states_play(ctest_t *test, const states_story *story) {
    if (!walk_play(test, story->start)) return false;
    states_hold(test, story->holds);
    for (const char *step = story->steps; *step != '\0'; step++) {
        if (!walk_act(test, *step)) return false;
    }
    if (strchr(story->holds, 'd') != NULL && story->steps[0] != '\0' && !walk_act(test, 's')) return false;
    if (!story->at_once) states_wait();
    return claims_read(&states_page);
}

static void states_check_reason(ctest_t *test, const states_story *story, const char *reason) {
    CHECK(test, states_play(test, story));
    CHECK_EQ_STR(test, states_page.needs, reason);
}

static void states_check_places(ctest_t *test, const states_story *story, const char *places) {
    CHECK(test, states_play(test, story));
    CHECK_EQ_STR(test, states_page.place, places);
}

static void states_check_both(ctest_t *test, const states_story *story, const char *state) {
    CHECK(test, states_play(test, story));
    CHECK_EQ_STR(test, states_page.state, state);
    CHECK_EQ_STR(test, states_page.row, state);
}

static void t_a_freed_post_says_why_it_waits(ctest_t *test) {
    static const char freed[] = "It was held back, and nothing is in the way any more";
    static const states_story stories[] = {{"hlweal", "d", "", false}, {"hlweal", "o", "", false}, {"hlweal", "k", "", false},
                                           {"hlweal", "", "", false}};
    for (size_t index = 0; index < sizeof stories / sizeof stories[0]; index++) {
        states_check_reason(test, &stories[index], freed);
        CHECK(test, strcmp(states_page.reason, freed) == 0);
        CHECK_EQ_STR(test, states_page.state, "waits");
    }
}

static void t_a_post_too_long_says_why_it_was_not_sent(ctest_t *test) {
    static const states_story story = {"nss", "d", "<", false};
    CHECK(test, states_play(test, &story));
    CHECK_EQ_STR(test, states_page.state, "not_sent");
    CHECK(test, strstr(states_page.needs, "ts text is longer than the channel takes") != NULL);
}

static void t_a_change_that_did_not_arrive_says_why(ctest_t *test) {
    static const states_story story = {"lss", "d", "ea<", false};
    states_check_reason(test, &story, "The change did not arrive; the post is online with its old text");
}

static void t_the_list_says_not_sent_like_the_page(ctest_t *test) {
    static const states_story stories[] = {{"lss", "d", "ea<", false}, {"leaC", "d", "D", false}, {"leaC", "k", "", false}};
    for (size_t index = 0; index < sizeof stories / sizeof stories[0]; index++) {
        states_check_both(test, &stories[index], "not_sent");
        CHECK(test, states_page.reason[0] != '\0' && states_page.needs[0] != '\0');
    }
}

static void t_a_place_of_a_switched_off_channel_says_so(ctest_t *test) {
    static const states_story only = {"nss", "o", "", false};
    static const states_story change = {"l", "o", "ea", false};
    states_check_places(test, &only, "switched_off / ");
    states_check_places(test, &change, "posted / switched_off / ");
}

static void t_a_place_without_a_key_says_so(ctest_t *test) {
    static const states_story only = {"nss", "k", "^", true};
    static const states_story change = {"l", "k", "ea^", true};
    states_check_places(test, &only, "no_key / ");
    states_check_places(test, &change, "posted / no_key / ");
}

static void t_a_place_behind_a_pause_says_planned(ctest_t *test) {
    static const states_story story = {"nss", "", "^", true};
    states_check_places(test, &story, "planned / ");
    CHECK_EQ_STR(test, states_page.state, "planned");
}

CTEST_SUITE("posting_states_page", {"a_freed_post_says_why_it_waits", t_a_freed_post_says_why_it_waits},
            {"a_post_too_long_says_why_it_was_not_sent", t_a_post_too_long_says_why_it_was_not_sent},
            {"a_change_that_did_not_arrive_says_why", t_a_change_that_did_not_arrive_says_why},
            {"the_list_says_not_sent_like_the_page", t_the_list_says_not_sent_like_the_page},
            {"a_place_of_a_switched_off_channel_says_so", t_a_place_of_a_switched_off_channel_says_so},
            {"a_place_without_a_key_says_so", t_a_place_without_a_key_says_so},
            {"a_place_behind_a_pause_says_planned", t_a_place_behind_a_pause_says_planned})
