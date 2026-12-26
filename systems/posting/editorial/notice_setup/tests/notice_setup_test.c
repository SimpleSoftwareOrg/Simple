#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notice_setup/tests/notice_setup_bench.h"

static notice_setup_bench setup_bench;

static bool says(const char *words) { return strstr(setup_bench.reply, words) != NULL; }

static void t_notice_setup_shows_the_settings(ctest_t *test) {
    setup_bench_open(&setup_bench);
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK_EQ_STR(test, setup_bench.reply,
                 "Messages about alerts are off: nothing is sent to a chat.\n"
                 "No chat is set.\n"
                 "Daily message at 10:00. Quiet from 23:00 until 09:00: nothing goes out then, urgent alerts wait too.\n"
                 "No message was written yet.\n"
                 "First goes one message without any alert: \"Simple will write here from now on. "
                 "If this is not your staff group, switch it off.\" Alerts follow only after the service confirms that it is in this "
                 "chat and that the chat is a private group.\n"
                 "Nothing new to tell now.\n");
    CHECK_EQ_U64(test, setup_bench.sets, 0u);
    CHECK_EQ_U64(test, setup_bench.audits, 1u);
    CHECK_EQ_U64(test, setup_bench.is_error, 0u);
}

static void t_notice_setup_shows_the_next_message(ctest_t *test) {
    const posting_view_facts facts = notice_bench_facts();
    static char wanted[NOTICE_WORDS_TEXT_MAX + 1];
    posting_view_buf text = {.data = wanted, .cap = NOTICE_WORDS_TEXT_MAX};
    setup_bench_open(&setup_bench);
    (void)notice_bench_event(1u, "Winter ball");
    (void)notices_bench_alert(&setup_bench.notices, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON);
    notice_words_write(&text, &facts, &setup_bench.notices.words.list, &setup_bench.notices.words.room);
    wanted[text.used] = '\0';
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("The next message about alerts would say:\n") && says("Winter ball") && says(wanted));
}

static void t_notice_setup_previews_what_alerts_shows(ctest_t *test) {
    posting_content_event *event;
    setup_bench_open(&setup_bench);
    event = notice_bench_event(1u, "Winter ball");
    event->start_utc = NOTICES_BENCH_NOON - 7200;
    event->end_utc = NOTICES_BENCH_NOON - 3600;
    (void)notices_bench_alert(&setup_bench.notices, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON - 60);
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("Nothing new to tell now.\n"));
}

static void t_notice_setup_sets_the_times(ctest_t *test) {
    setup_bench_open(&setup_bench);
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"daily\":\"08:30\",\"quiet_to\":\"07:00\"}", 1u);
    CHECK_EQ_U64(test, setup_bench.sets, 1u);
    CHECK_EQ_U64(test, setup_bench.set.daily_min, 510u);
    CHECK_EQ_U64(test, setup_bench.set.quiet_from_min, 1380u);
    CHECK_EQ_U64(test, setup_bench.set.quiet_to_min, 420u);
    CHECK_EQ_U64(test, setup_bench.set.enabled, 0u);
    CHECK_EQ_U64(test, setup_bench.set.person, 1u);
    CHECK_EQ_I64(test, setup_bench.set.chat_id, 0);
    CHECK(test, says("Daily message at 08:30. Quiet from 23:00 until 07:00"));
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"quiet_from\":\"00:00\",\"quiet_to\":\"00:00\"}", 1u);
    CHECK(test, says("No quiet hours."));
}

static void t_notice_setup_refuses_wrong_words(ctest_t *test) {
    static const char *const wrong[] = {
        "{\"kind\":\"notices\",\"daily\":\"8:30\"}", "{\"kind\":\"notices\",\"daily\":\"24:00\"}",
        "{\"kind\":\"notices\",\"daily\":\"08:60\"}", "{\"kind\":\"notices\",\"daily\":830}",
        "{\"kind\":\"notices\",\"daily\":\"02:00\"}", "{\"kind\":\"notices\",\"quiet_to\":\"11:00\"}",
        "{\"kind\":\"notices\",\"chat_id\":-1001}", "{\"kind\":\"notices\",\"enabled\":true}",
    };
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        setup_bench_open(&setup_bench);
        setup_bench_ask(&setup_bench, wrong[index], 1u);
        CHECK_EQ_U64(test, setup_bench.sets, 0u);
        CHECK_EQ_U64(test, setup_bench.audits, 1u);
        CHECK_EQ_U64(test, setup_bench.is_error, 1u);
        CHECK_EQ_U64(test, setup_bench.outcome, EDITORIAL_SETUP_OUTCOME_INVALID);
        CHECK(test, says("Refused: "));
    }
}

static void t_notice_setup_is_for_owners(ctest_t *test) {
    setup_bench_open(&setup_bench);
    (void)notices_bench_alert(&setup_bench.notices, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON);
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"daily\":\"08:30\"}", 2u);
    CHECK_EQ_U64(test, setup_bench.sets, 0u);
    CHECK_EQ_U64(test, setup_bench.outcome, EDITORIAL_SETUP_OUTCOME_REFUSED);
    CHECK_EQ_STR(test, setup_bench.reply, "Refused: only an active owner may use posting setup actions.\n");
}

static void t_notice_setup_leaves_other_kinds_alone(ctest_t *test) {
    setup_bench_open(&setup_bench);
    setup_bench_ask(&setup_bench, "{\"kind\":\"zone\"}", 1u);
    CHECK_EQ_U64(test, setup_bench.replies + setup_bench.audits + setup_bench.sets, 0u);
    setup_bench_ask(&setup_bench, "{}", 1u);
    CHECK_EQ_U64(test, setup_bench.replies + setup_bench.audits + setup_bench.sets, 0u);
}

static void t_notice_setup_says_what_is_missing(ctest_t *test) {
    setup_bench_open(&setup_bench);
    posting_view_bench_rules()->zone_set = 0u;
    notices_bench_access()->approvers[0].enabled = 0u;
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("The time zone is not set (kind zone)") && says("Nobody may approve posts yet"));
}

static void setup_refused(ctest_t *test, const char *args, const char *words) {
    setup_bench_ask(&setup_bench, args, 1u);
    CHECK_EQ_U64(test, setup_bench.sets, 0u);
    CHECK_EQ_U64(test, setup_bench.is_error, 1u);
    CHECK_EQ_STR(test, says(words) ? words : setup_bench.reply, words);
}

static void t_notice_setup_sets_a_chat_and_the_switch(ctest_t *test) {
    setup_bench_open(&setup_bench);
    setup_refused(test, "{\"kind\":\"notices\",\"enabled\":true}", "need a chat first");
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"chat\":\"-1001234567890\"}", 1u);
    CHECK_EQ_U64(test, setup_bench.sets, 1u);
    CHECK_EQ_I64(test, setup_bench.set.chat_id, NOTICES_BENCH_CHAT);
    CHECK_EQ_U64(test, setup_bench.set.enabled, 0u);
    CHECK(test, says("ends in 7890") && !says("1001234567890") && says("only staff"));
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"chat\":\"-1001234567890\",\"enabled\":true}", 1u);
    CHECK_EQ_U64(test, setup_bench.set.enabled, 1u);
    CHECK(test, says("Messages about alerts are on.\n"));
    notices_bench_edit()->settings = setup_bench.set;
    notices_bench_edit()->has_settings = 1u;
    setup_refused(test, "{\"kind\":\"notices\",\"chat\":\"\"}", "first switch the messages off");
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"chat\":\"\",\"enabled\":false}", 1u);
    CHECK_EQ_U64(test, setup_bench.sets, 1u);
    CHECK_EQ_I64(test, setup_bench.set.chat_id, 0);
}

static void t_notice_setup_says_why_it_stopped(ctest_t *test) {
    notices_state *state;
    setup_bench_open(&setup_bench);
    state = notices_bench_edit();
    state->settings = (editorial_notices_set){.chat_id = NOTICES_BENCH_CHAT, .daily_min = 600u};
    state->has_settings = 1u;
    state->number = 1u;
    state->last_us = NOTICES_BENCH_NOON * INT64_C(1000000);
    state->last_result = CHANNELS_NOTICE_NOT_SENT;
    state->last_why = CHANNELS_NOTICE_WHY_MOVED;
    state->stop_why = CHANNELS_NOTICE_WHY_MOVED;
    state->new_chat_id = -1009876543210;
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("Simple switched the messages off") && says("the group has a new number"));
    CHECK(test, says("names the new number -1009876543210. Simple does not follow it"));
    state->new_chat_id = 0;
    state->last_why = CHANNELS_NOTICE_WHY_NOT_A_GROUP;
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("no private group") && !says("new number") && !says("tries again"));
}

static const char SETUP_FIRST[] = "First goes one message without any alert";
static const char SETUP_STOPPED[] = "Simple switched the messages off";

static void t_notice_setup_says_that_the_harmless_message_goes_first(ctest_t *test) {
    notices_state *state;
    setup_bench_open(&setup_bench);
    state = notices_bench_edit();
    state->settings = (editorial_notices_set){.chat_id = NOTICES_BENCH_CHAT, .daily_min = 600u, .enabled = 1u};
    state->has_settings = 1u;
    state->is_started = 1u;
    state->told_count = 1u;
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"daily\":\"10:30\"}", 1u);
    CHECK(test, says("10:30") && !says(SETUP_FIRST));
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"chat\":\"-1009876543210\"}", 1u);
    CHECK(test, says(SETUP_FIRST) && says("The new chat was told nothing yet"));
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"enabled\":false}", 1u);
    CHECK(test, says(SETUP_FIRST) && !says(SETUP_STOPPED));
}

static void t_notice_setup_on_again_after_a_stop_says_what_comes(ctest_t *test) {
    notices_state *state;
    setup_bench_open(&setup_bench);
    state = notices_bench_edit();
    state->settings = (editorial_notices_set){.chat_id = NOTICES_BENCH_CHAT, .daily_min = 600u};
    state->has_settings = 1u;
    state->is_started = 1u;
    state->stop_why = CHANNELS_NOTICE_WHY_NO_ANSWER;
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says(SETUP_FIRST) && says(SETUP_STOPPED));
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"enabled\":true}", 1u);
    CHECK(test, says(SETUP_FIRST) && !says(SETUP_STOPPED) && says("Messages about alerts are on."));
}

static void t_notice_setup_refuses_a_wrong_chat(ctest_t *test) {
    static const char *const wrong[] = {
        "{\"kind\":\"notices\",\"chat\":\"@winter_ball\"}", "{\"kind\":\"notices\",\"chat\":\"t.me/c/1234567890/4\"}",
        "{\"kind\":\"notices\",\"chat\":\"-10012345678901\"}", "{\"kind\":\"notices\",\"chat\":\"-1001234567%2e\"}",
        "{\"kind\":\"notices\",\"chat\":\"-100123456789\\u0000\"}", "{\"kind\":\"notices\",\"chat\":\"-100123456789\\n\"}",
        "{\"kind\":\"notices\",\"chat\":\"1234567890\"}", "{\"kind\":\"notices\",\"chat\":-1001234567890}",
    };
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        setup_bench_open(&setup_bench);
        setup_refused(test, wrong[index], "Refused: ");
        CHECK_EQ_U64(test, setup_bench.outcome, EDITORIAL_SETUP_OUTCOME_INVALID);
    }
    setup_refused(test, "{\"kind\":\"notices\",\"enabled\":\"yes\"}", "true or false");
}

static void setup_place(const char *value) {
    posting_route_ids *ids = &posting_view_bench_content()->places.channel_route_ids[2];
    size_t len = strlen(value);
    *ids = (posting_route_ids){.present = 1u, .count = 1u, .channel = 3u};
    ids->items[0].kind = EDITORIAL_ROUTE_ID_CHAT;
    memcpy(&ids->items[0].len, &len, sizeof ids->items[0].len);
    memcpy(ids->items[0].value, value, len);
}

static void t_notice_setup_the_staff_chat_is_no_channel(ctest_t *test) {
    setup_bench_open(&setup_bench);
    setup_place("-1001234567890");
    setup_refused(test, "{\"kind\":\"notices\",\"chat\":\"-1001234567890\"}", "posts go out in this chat");
    setup_place("@winter_ball");
    setup_refused(test, "{\"kind\":\"notices\",\"chat\":\"-1001234567890\"}", "written as a name");
    setup_place("-1001234567891");
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"chat\":\"-1001234567890\"}", 1u);
    CHECK_EQ_U64(test, setup_bench.sets, 1u);
}

static void t_notice_setup_needs_a_zone_and_an_approver_to_go_on(ctest_t *test) {
    static const char switch_on[] = "{\"kind\":\"notices\",\"chat\":\"-1001234567890\",\"enabled\":true}";
    setup_bench_open(&setup_bench);
    posting_view_bench_rules()->zone_set = 0u;
    setup_refused(test, switch_on, "time zone first");
    posting_view_bench_rules()->zone_set = 1u;
    notices_bench_access()->approvers[0].enabled = 0u;
    setup_refused(test, switch_on, "nobody may approve");
}

static void t_notice_setup_says_how_the_last_message_ended(ctest_t *test) {
    static const uint8_t unsure[] = {CHANNELS_NOTICE_WHY_CHAT, CHANNELS_NOTICE_WHY_NO_ANSWER, CHANNELS_NOTICE_WHY_UNREADABLE,
                                     CHANNELS_NOTICE_WHY_OTHER_CHAT};
    notices_state *state;
    setup_bench_open(&setup_bench);
    state = notices_bench_edit();
    state->number = 1u;
    state->last_us = NOTICES_BENCH_NOON * INT64_C(1000000);
    state->last_alerts = 2u;
    for (uint8_t why = 0u; why <= CHANNELS_NOTICE_WHY_MAX; why++) {
        state->last_why = why;
        state->last_result = why == 0u ? CHANNELS_NOTICE_ARRIVED : CHANNELS_NOTICE_NOT_SENT;
        setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
        CHECK(test, says("alerts: 2.\nIt ") && says("arrived.") == (why == 0u));
        CHECK(test, says("may") == (memchr(unsure, why, sizeof unsure) != NULL));
    }
}

static void t_notice_setup_says_that_a_message_is_on_its_way(ctest_t *test) {
    notices_state *state;
    setup_bench_open(&setup_bench);
    state = notices_bench_edit();
    state->number = 1u;
    state->last_us = NOTICES_BENCH_NOON * INT64_C(1000000);
    state->last_alerts = 2u;
    state->is_waiting = 1u;
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("It is on its way.\n") && says("Nothing new to tell now."));
    state->last_us -= NOTICES_FLIGHT_S * INT64_C(1000000);
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("It may not have arrived: no answer came.") && says("An earlier message (alerts: 2)"));
}

static void t_notice_setup_leaves_a_worker_alone(ctest_t *test) {
    setup_bench_open(&setup_bench);
    for (uint8_t caller = 4; caller <= 5; caller++) {
        setup_bench_ask_as(&setup_bench, caller, "{\"kind\":\"notices\",\"daily\":\"08:30\"}", 1u);
        CHECK_EQ_U64(test, setup_bench.replies + setup_bench.audits + setup_bench.sets, 0u);
    }
}

CTEST_SUITE("notice_setup",
            {"shows_the_settings", t_notice_setup_shows_the_settings},
            {"shows_the_next_message", t_notice_setup_shows_the_next_message},
            {"previews_what_alerts_shows", t_notice_setup_previews_what_alerts_shows},
            {"sets_the_times", t_notice_setup_sets_the_times},
            {"refuses_wrong_words", t_notice_setup_refuses_wrong_words},
            {"is_for_owners", t_notice_setup_is_for_owners},
            {"leaves_other_kinds_alone", t_notice_setup_leaves_other_kinds_alone},
            {"says_what_is_missing", t_notice_setup_says_what_is_missing},
            {"sets_a_chat_and_the_switch", t_notice_setup_sets_a_chat_and_the_switch},
            {"says_why_it_stopped", t_notice_setup_says_why_it_stopped},
            {"says_that_the_harmless_message_goes_first", t_notice_setup_says_that_the_harmless_message_goes_first},
            {"on_again_after_a_stop_says_what_comes", t_notice_setup_on_again_after_a_stop_says_what_comes},
            {"refuses_a_wrong_chat", t_notice_setup_refuses_a_wrong_chat},
            {"the_staff_chat_is_no_channel", t_notice_setup_the_staff_chat_is_no_channel},
            {"needs_a_zone_and_an_approver_to_go_on", t_notice_setup_needs_a_zone_and_an_approver_to_go_on},
            {"says_how_the_last_message_ended", t_notice_setup_says_how_the_last_message_ended},
            {"says_that_a_message_is_on_its_way", t_notice_setup_says_that_a_message_is_on_its_way},
            {"leaves_a_worker_alone", t_notice_setup_leaves_a_worker_alone})
