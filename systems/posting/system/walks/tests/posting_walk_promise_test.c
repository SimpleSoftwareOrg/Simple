#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static const char *const PROMISE_CORRECTIONS[] = {"lea", "lma", "leDa", "leFa", "leSa", "leaC", "leaD",
                                                  "leaF", "leaS", "leaV", "leea", "leva", "levb"};

typedef bool (*promise_turn)(ctest_t *test);

static void promise_key_is_there(ctest_t *test) {
    channels_key_changed event = {.at_utc = POSTING_BENCH_START_UTC + 1, .change = 1u, .key = POSTING_KEYS_TELEGRAM_BOT_LIVE,
                                  .action = CHANNELS_KEY_SET, .is_set = 1u, .person = 1u};
    event.fingerprint[0] = 0x42u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static bool promise_turn_key_gone(ctest_t *test) {
    const channels_key_changed event = {.at_utc = POSTING_BENCH_START_UTC + 2, .change = 2u, .key = POSTING_KEYS_TELEGRAM_BOT_LIVE,
                                        .action = CHANNELS_KEY_REMOVED, .person = 1u};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
    return true;
}

static bool promise_turn_nothing(ctest_t *test) {
    (void)test;
    return true;
}

static bool promise_turn_disabled(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + 4u];
    const editorial_channel_set item = {.channel = walk_now()->channel, .mode = EDITORIAL_MODE_API, .lang_count = 1u, .name_bytes = 4u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE);
    return true;
}

static bool promise_a_call_leaves(void) {
    const uint32_t before = approval_kit_calls();
    for (uint32_t round = 0; round < 32u && approval_kit_calls() == before; round++) walk_pass(5u);
    return approval_kit_calls() != before;
}

static void promise_is_kept(ctest_t *test, const char *story) {
    static char said[WALK_REPLY];
    bool goes;
    (void)snprintf(said, sizeof said, "%s", approval_kit_reply());
    goes = strstr(said, " goes out now on ") != NULL;
    if (!goes) CHECK(test, strstr(said, "as things stand it will not go out: ") != NULL);
    if (goes == promise_a_call_leaves()) return;
    (void)fprintf(stderr, "%s: %s\n", story, said);
    CHECK(test, false);
}

static uint32_t promise_check(ctest_t *test, const char *story, promise_turn turn) {
    CHECK(test, walk_play(test, story));
    promise_key_is_there(test);
    CHECK(test, turn(test));
    if (turn != promise_turn_nothing) walk_pass(5u);
    if (walk_now()->call.is_open != 0) return 0u;
    if (!walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"")) {
        CHECK(test, strstr(approval_kit_reply(), "Not planned: ") != NULL);
        return 0u;
    }
    promise_is_kept(test, story);
    return 1u;
}

static void promise_check_all(ctest_t *test, promise_turn turn, uint32_t expected) {
    uint32_t asked = 0u;
    for (size_t index = 0; index < sizeof PROMISE_CORRECTIONS / sizeof PROMISE_CORRECTIONS[0]; index++) {
        asked += promise_check(test, PROMISE_CORRECTIONS[index], turn);
    }
    CHECK_EQ_U64(test, asked, expected);
}

static void promise_says_what_holds_it(ctest_t *test, const char *lead) {
    static const char HELD[] = "nothing goes out while publishing is switched off; when it is switched on in time, the change goes out by itself at once";
    CHECK(test, strstr(approval_kit_reply(), lead) != NULL);
    CHECK(test, strstr(approval_kit_reply(), HELD) != NULL);
}

static void t_correction_approved_while_off_says_what_holds_it(ctest_t *test) {
    CHECK(test, walk_play(test, "le"));
    promise_key_is_there(test);
    CHECK(test, walk_switch_publishing(test));
    CHECK(test, walk_act(test, 'a'));
    promise_says_what_holds_it(test, "; as things stand, ");
    walk_pass(5u);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    promise_says_what_holds_it(test, "\nas things stand: ");
    CHECK(test, walk_switch_publishing(test));
    CHECK(test, promise_a_call_leaves());
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, strstr(approval_kit_reply(), "as things stand") == NULL);
}

static void t_correction_too_long_says_what_to_do(ctest_t *test) {
    CHECK(test, walk_play(test, "nle"));
    promise_key_is_there(test);
    CHECK(test, walk_shorter_text_limit(test));
    walk_pass(5u);
    CHECK(test, !walk_act(test, 'a'));
    CHECK(test, strstr(approval_kit_reply(), "Refused: its text is longer than the channel takes (") != NULL);
    CHECK(test, strstr(approval_kit_reply(), "). Call edit with a shorter text.") != NULL);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, strstr(approval_kit_reply(), "action=edit reason=its text is longer than the channel takes") != NULL);
}

static void t_correction_for_a_person_is_not_planned(ctest_t *test) {
    static const char *const STORIES[] = {"leaI", "leaV", "nleaI"};
    static const char *const REASONS[] = {"this channel is worked by hand now", "it is not certain that the message online is where",
                                          "this channel is worked by hand now"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK(test, !walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        CHECK(test, strstr(approval_kit_reply(), "Not planned: Simple changes nothing online, a person has to change the post there: ") != NULL);
        CHECK(test, strstr(approval_kit_reply(), REASONS[index]) != NULL);
        CHECK(test, strstr(approval_kit_reply(), ". Change the message there by hand, then do what `alerts` says.") != NULL);
        walk_pass(5u);
        walk_pass(5u);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && strstr(approval_kit_reply(), " by hand") != NULL);
    }
}

static void promise_does_not_contradict(ctest_t *test, const char *story, size_t turn) {
    static const char *const PERSON[] = {"cannot change", "a person changes", "worked by hand"};
    const char *said = approval_kit_reply();
    if (strstr(said, "goes out by itself") == NULL) return;
    for (size_t index = 0; index < sizeof PERSON / sizeof PERSON[0]; index++) {
        if (strstr(said, PERSON[index]) == NULL) continue;
        (void)fprintf(stderr, "%s, turn %zu: %s\n", story, turn, said);
        CHECK(test, false);
    }
}

static uint32_t promise_approve_and_look(ctest_t *test, const char *story, size_t turn) {
    if (!walk_act(test, 'a')) return 0u;
    promise_does_not_contradict(test, story, turn);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    promise_does_not_contradict(test, story, turn);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    promise_does_not_contradict(test, story, turn);
    return 1u;
}

static void t_correction_for_a_person_never_goes_by_itself(ctest_t *test) {
    static const char *const STORIES[] = {"leI", "leV", "nleI"};
    static const promise_turn TURNS[] = {promise_turn_nothing, walk_switch_publishing, promise_turn_key_gone, promise_turn_disabled};
    uint32_t approved = 0u;
    for (size_t index = 0; index < 12u; index++) {
        const char *story = STORIES[index / 4u];
        CHECK(test, walk_play(test, story));
        promise_key_is_there(test);
        CHECK(test, TURNS[index % 4u](test));
        walk_pass(5u);
        approved += promise_approve_and_look(test, story, index % 4u);
    }
    CHECK_EQ_U64(test, approved, 9u);
}

static const posts_entry *promise_entry(void) {
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    char wanted[WALK_HEX];
    char words[WALK_HEX];
    walk_name_post(wanted);
    for (uint32_t slot = 0; slot < posts->count; slot++) {
        walk_hex(posts->entries[slot].post_id, words);
        if (strcmp(words, wanted) == 0) return &posts->entries[slot];
    }
    return NULL;
}

static goes_out_say promise_of_the_page(void) {
    const posts_entry *entry = promise_entry();
    const posting_bench *bench = approval_kit_bench();
    const goes_out_facts facts = {.content = posting_bench_content(bench), .held = {.alerts = posting_bench_alerts(bench),
        .channels = posting_bench_pubs(bench)->channels, .now_utc = walk_clock()}, .rules = posting_bench_rules(bench), .refuses = rules_refuse_text};
    if (entry == NULL) return GOES_OUT_SAY_UNCHECKED;
    return goes_out_promise(&facts, &(goes_out_plan){.post_id = entry->post_id, .channel = entry->channel});
}

static void t_correction_for_a_person_is_no_promise_of_a_page(ctest_t *test) {
    static const char *const STORIES[] = {"leaI", "leaV", "nleaI", "nleaV"};
    CHECK(test, walk_play(test, "lea"));
    promise_key_is_there(test);
    CHECK_EQ_U64(test, promise_of_the_page(), GOES_OUT_SAY_GOES);
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        promise_key_is_there(test);
        CHECK_EQ_U64(test, promise_of_the_page(), GOES_OUT_SAY_NOT);
    }
}

static bool promise_lists(ctest_t *test, const char *words) {
    return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && strstr(approval_kit_reply(), words) != NULL;
}

static void promise_person_is_held(ctest_t *test, const char *story, promise_turn turn) {
    CHECK(test, walk_play(test, story));
    promise_key_is_there(test);
    CHECK(test, turn(test));
    walk_pass(5u);
    CHECK(test, !walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, strstr(approval_kit_reply(), "To end it now, call withdraw.") != NULL);
    CHECK(test, promise_lists(test, " approved correction has to be made by hand in the channel"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && strstr(approval_kit_reply(), "goes out by itself") == NULL);
}

static void promise_person_comes_to_an_end(ctest_t *test, const char *story, promise_turn turn, bool runs_again) {
    promise_person_is_held(test, story, turn);
    CHECK(test, runs_again ? walk_switch_publishing(test) : walk_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    walk_pass(5u);
    walk_pass(5u);
    CHECK(test, promise_lists(test, " by hand"));
}

static void t_correction_for_a_person_ends_while_held(ctest_t *test) {
    promise_person_comes_to_an_end(test, "leaV", walk_switch_publishing, true);
    promise_person_comes_to_an_end(test, "leaV", walk_switch_publishing, false);
    promise_person_comes_to_an_end(test, "leaV", promise_turn_disabled, false);
}

static void t_correction_as_things_stand(ctest_t *test) { promise_check_all(test, promise_turn_nothing, 12u); }
static void t_correction_switched_off(ctest_t *test) { promise_check_all(test, walk_switch_publishing, 12u); }
static void t_correction_channel_disabled(ctest_t *test) { promise_check_all(test, promise_turn_disabled, 12u); }

static void promise_ends_as_stale(ctest_t *test) {
    CHECK(test, !promise_a_call_leaves());
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, strstr(approval_kit_reply(), "kind=approval_lost") != NULL);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, strstr(approval_kit_reply(), "state=stale") != NULL);
}

static void promise_forbidden_word_is_said(ctest_t *test, const char *story) {
    static const char WHY[] = "the club's rules do not allow a word or a price in this text now";
    CHECK(test, walk_play(test, story));
    promise_key_is_there(test);
    CHECK_EQ_U64(test, promise_of_the_page(), GOES_OUT_SAY_NOT);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, strstr(approval_kit_reply(), "as things stand it will not go out: ") != NULL);
    CHECK(test, strstr(approval_kit_reply(), WHY) != NULL);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, strstr(approval_kit_reply(), WHY) != NULL);
    promise_ends_as_stale(test);
}

static void t_a_word_forbidden_after_the_yes_is_said_at_once(ctest_t *test) {
    static const char *const STORIES[] = {"Zq", "Qq", "Wq", "WqX"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) promise_forbidden_word_is_said(test, STORIES[index]);
}

static void t_a_correction_forbidden_after_the_yes_is_said_at_once(ctest_t *test) {
    CHECK(test, walk_play(test, "le"));
    promise_key_is_there(test);
    CHECK(test, promise_turn_key_gone(test));
    CHECK(test, walk_act(test, 'a'));
    CHECK(test, walk_act(test, 'q'));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, strstr(approval_kit_reply(), "nothing changes online: the club's rules do not allow a word or a price in the new text now") != NULL);
}

static void promise_is_not_made(ctest_t *test, const char *words) {
    CHECK(test, strstr(approval_kit_reply(), words) != NULL);
    CHECK(test, strstr(approval_kit_reply(), "goes out") == NULL && strstr(approval_kit_reply(), "as_things_stand") == NULL);
    CHECK(test, strstr(approval_kit_reply(), "as things stand") == NULL);
}

static void promise_nowhere(ctest_t *test, const char *story, const char *follow) {
    CHECK(test, walk_play(test, story));
    promise_key_is_there(test);
    CHECK_EQ_U64(test, promise_of_the_page(), GOES_OUT_SAY_NOT);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    promise_is_not_made(test, follow);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WHERE, "{\"event_id\":\"20000000000000000000000000000029\"}"));
    promise_is_not_made(test, follow);
}

static void t_correction_that_has_left_is_not_promised(ctest_t *test) {
    static const char *const STORIES[] = {"leac", "leacS"};
    static const char *const FOLLOWS[] = {"follow=edit_in_flight", "follow=edit_unknown"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        promise_nowhere(test, STORIES[index], FOLLOWS[index]);
        CHECK(test, !walk_act(test, 'a'));
        promise_is_not_made(test, "Nothing was changed: this post is approved already.");
    }
}

static void t_correction_that_has_left_while_off_is_not_promised(ctest_t *test) {
    promise_nowhere(test, "leacs", "follow=edit_in_flight");
    promise_nowhere(test, "leacSs", "follow=edit_unknown");
}

static void t_correction_closed_unsent_is_not_promised(ctest_t *test) {
    promise_nowhere(test, "leaRST", "follow=edit_failed");
    promise_nowhere(test, "leaOsS", "follow=edit_failed");
}

CTEST_SUITE("posting_walk_promise",
            {"a_word_forbidden_after_the_yes_is_said_at_once", t_a_word_forbidden_after_the_yes_is_said_at_once},
            {"a_correction_forbidden_after_the_yes_is_said_at_once", t_a_correction_forbidden_after_the_yes_is_said_at_once},
            {"a_correction_that_has_left_is_not_promised", t_correction_that_has_left_is_not_promised},
            {"a_correction_that_has_left_while_off_is_not_promised", t_correction_that_has_left_while_off_is_not_promised},
            {"a_correction_closed_unsent_is_not_promised", t_correction_closed_unsent_is_not_promised},
            {"a_correction_approved_while_off_says_what_holds_it", t_correction_approved_while_off_says_what_holds_it},
            {"a_correction_too_long_says_what_to_do", t_correction_too_long_says_what_to_do},
            {"a_correction_for_a_person_is_not_planned", t_correction_for_a_person_is_not_planned},
            {"a_correction_for_a_person_never_goes_by_itself", t_correction_for_a_person_never_goes_by_itself},
            {"a_correction_for_a_person_ends_while_held", t_correction_for_a_person_ends_while_held},
            {"a_correction_for_a_person_is_no_promise_of_a_page", t_correction_for_a_person_is_no_promise_of_a_page},
            {"a_correction_as_things_stand", t_correction_as_things_stand},
            {"a_correction_switched_off", t_correction_switched_off},
            {"a_correction_channel_disabled", t_correction_channel_disabled})
