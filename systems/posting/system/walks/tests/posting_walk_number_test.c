#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { NUMBER_LOOKS = 60 };

static const char NUMBER_UNKNOWN[] = "Simple cannot change the post that is online, because its number is not known.";
static char number_pub[WALK_HEX];

static void number_acts(ctest_t *test, const char *acts) {
    for (const char *act = acts; *act != '\0'; act++) CHECK(test, walk_act(test, *act));
}

static bool number_resolve(ctest_t *test, const char *more) {
    char args[160];
    bool is_done = false;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", number_pub, more);
    for (uint32_t look = 0; look < NUMBER_LOOKS; look++) {
        is_done = approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
        if (is_done || !approval_kit_says("still looking")) return is_done;
        walk_pass(WALK_LOOK_S);
    }
    return is_done;
}

static void number_lose_the_edit(ctest_t *test, bool is_long) {
    walk_call *lost;
    if (is_long) walk_open_with_long_numbers(test);
    else walk_open(test, WALK_FACEBOOK, 0, false);
    number_acts(test, "leay");
    lost = walk_open_loss(NULL);
    CHECK(test, lost != NULL);
    if (lost == NULL) return;
    (void)snprintf(number_pub, sizeof number_pub, "%s", lost->pub_id);
    lost->is_open = 0;
}

static const publications_record *number_row(void) {
    const publications_book *book = posting_bench_pubs(approval_kit_bench());
    char name[WALK_HEX];
    for (uint32_t index = 0; index < PUBLICATIONS_CAP; index++) {
        const publications_record *record = publications_at(book, index);
        if (record == NULL) continue;
        walk_hex(record->pub_id, name);
        if (strcmp(name, number_pub) == 0) return record;
    }
    return NULL;
}

static void number_noted_without_it(ctest_t *test) {
    const publications_record *record = number_row();
    editorial_pub_live_report report = {.live_utc = walk_clock(), .person = APPROVAL_KIT_PERSON, .channel = WALK_FACEBOOK,
                                        .actor = EDITORIAL_PUB_ACTOR_PERSON, .sender = EDITORIAL_PUB_ACTOR_PERSON};
    CHECK(test, record != NULL && number_resolve(test, ""));
    if (record == NULL) return;
    memcpy(report.pub_id, record->pub_id, sizeof report.pub_id);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_PUB_LIVE_REPORT, &report, sizeof report), EVSTEP_DONE);
    walk_pass(WALK_LOOK_S);
}

static void number_the_next_text_arrives(ctest_t *test) {
    number_acts(test, "eal");
    CHECK_EQ_U64(test, walk_now()->message_count, 1u);
    CHECK_EQ_U64(test, walk_now()->messages[0].text, 2u);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0u);
}

static void number_corrected_after_a_loss(ctest_t *test, bool is_long, const char *number) {
    number_lose_the_edit(test, is_long);
    CHECK(test, number_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, approval_kit_says(number) && approval_kit_says("Simple can change and delete that message."));
    CHECK(test, number_row() != NULL && number_row()->remote_id_bytes == strlen(number));
    number_the_next_text_arrives(test);
}

static void t_number_long_lives_through_a_lost_answer(ctest_t *test) {
    number_corrected_after_a_loss(test, true, "100000000000001_100000000000000042");
}

static void t_number_short_lives_through_a_lost_answer(ctest_t *test) {
    number_corrected_after_a_loss(test, false, "100000000001_42");
}

static void t_number_an_older_log_replays_to_the_same_state(ctest_t *test) {
    publications_record before = {0};
    number_lose_the_edit(test, true);
    number_noted_without_it(test);
    CHECK(test, number_row() != NULL);
    if (number_row() != NULL) before = *number_row();
    CHECK_EQ_U64(test, before.state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, before.remote_id_bytes, 0u);
    approval_kit_restart(test);
    CHECK(test, number_row() != NULL && memcmp(number_row(), &before, sizeof before) == 0);
}

static bool number_post_is_a_draft(void) {
    const publications_record *record = number_row();
    const posts_entry *post = record == NULL ? NULL : posts_find(posting_bench_posts(approval_kit_bench()), record->post_id);
    return post != NULL && post->state == EDITORIAL_POST_DRAFT;
}

static bool number_names_the_way(void) {
    return approval_kit_says(NUMBER_UNKNOWN) && approval_kit_says("call resolve with pub_id=") && approval_kit_says(number_pub);
}

static void number_is_not_approved(ctest_t *test) {
    CHECK(test, !walk_act(test, 'a') && number_names_the_way());
    CHECK(test, number_post_is_a_draft());
}

static bool number_alert_leads_to_resolve(ctest_t *test) {
    return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" action=resolve pub_id=") && approval_kit_says(number_pub);
}

static void t_number_a_correction_waits_until_it_is_known(ctest_t *test) {
    number_lose_the_edit(test, true);
    number_noted_without_it(test);
    number_acts(test, "e");
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(NUMBER_UNKNOWN));
    number_is_not_approved(test);
    approval_kit_restart(test);
    number_is_not_approved(test);
    CHECK(test, number_alert_leads_to_resolve(test));
    CHECK(test, number_resolve(test, ",\"outcome\":\"online\""));
    number_acts(test, "al");
    CHECK_EQ_U64(test, walk_now()->messages[0].text, 2u);
}

static bool number_take_the_named_one(void) {
    static const char label[] = "pub_id=";
    const char *found = strstr(approval_kit_reply(), label);
    if (found == NULL) return false;
    (void)snprintf(number_pub, sizeof number_pub, "%s", found + strlen(label));
    return true;
}

static void t_number_after_one_correction_the_next_one_is_sent_or_refused(ctest_t *test) {
    walk_open_with_long_numbers(test);
    number_acts(test, "leale");
    if (!walk_act(test, 'a')) {
        CHECK(test, number_take_the_named_one() && number_names_the_way() && number_resolve(test, ",\"outcome\":\"online\""));
        number_acts(test, "a");
    }
    number_acts(test, "l");
    CHECK_EQ_U64(test, walk_now()->messages[0].text, 2u);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0u);
}

static const char NUMBER_LONG[] = "100000000000001_100000000000000042";
static const char NUMBER_LONG_NEXT[] = "100000000000001_100000000000000043";
static const char NUMBER_SHORT[] = "100000000001_42";

static const publications_record *number_latest_live(uint8_t channel) {
    const publications_book *book = posting_bench_pubs(approval_kit_bench());
    const publications_record *best = NULL;
    for (uint32_t index = 0; index < PUBLICATIONS_CAP; index++) {
        const publications_record *record = publications_at(book, index);
        if (record == NULL || record->channel != channel || record->state != EDITORIAL_PUB_LIVE_STATE) continue;
        if (best == NULL || record->revision > best->revision) best = record;
    }
    return best;
}

static bool number_record_has(const publications_record *record, const char *number) {
    const core_str_t stored = record == NULL ? (core_str_t){NULL, 0} : publications_remote_id(posting_bench_pubs(approval_kit_bench()), record);
    return stored.len == strlen(number) && memcmp(stored.ptr, number, stored.len) == 0;
}

static void number_edit_keeps_same_number(ctest_t *test, bool is_long, const char *number) {
    const publications_record *record;
    if (is_long) walk_open_with_long_numbers(test);
    else walk_open(test, WALK_FACEBOOK, 0, false);
    number_acts(test, "lealeal");
    record = number_latest_live(WALK_FACEBOOK);
    CHECK(test, number_record_has(record, number));
    CHECK_EQ_U64(test, walk_now()->messages[0].text, 2u);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0u);
}

static void t_number_long_edit_keeps_its_number_for_a_second_edit(ctest_t *test) {
    number_edit_keeps_same_number(test, true, NUMBER_LONG);
}

static void t_number_short_edit_keeps_its_number_for_a_second_edit(ctest_t *test) {
    number_edit_keeps_same_number(test, false, NUMBER_SHORT);
}

static void t_number_withdrawn_and_sent_again_keeps_new_number(ctest_t *test) {
    const publications_record *record;
    walk_open_with_long_numbers(test);
    number_acts(test, "lwleapl");
    record = number_latest_live(WALK_FACEBOOK);
    CHECK(test, number_record_has(record, NUMBER_LONG_NEXT));
    number_acts(test, "ealeal");
    record = number_latest_live(WALK_FACEBOOK);
    CHECK(test, number_record_has(record, NUMBER_LONG_NEXT));
    CHECK_EQ_U64(test, walk_now()->message_count, 2u);
    CHECK_EQ_U64(test, walk_now()->messages[1].text, 3u);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0u);
}

static void t_number_the_message_can_still_be_taken_down(ctest_t *test) {
    number_lose_the_edit(test, true);
    number_noted_without_it(test);
    number_acts(test, "wl");
    CHECK_EQ_U64(test, walk_now()->messages[0].is_online, 0u);
}

CTEST_SUITE("posting_walk_number",
            {"long_lives_through_a_lost_answer", t_number_long_lives_through_a_lost_answer},
            {"short_lives_through_a_lost_answer", t_number_short_lives_through_a_lost_answer},
            {"an_older_log_replays_to_the_same_state", t_number_an_older_log_replays_to_the_same_state},
            {"a_correction_waits_until_it_is_known", t_number_a_correction_waits_until_it_is_known},
            {"after_one_correction_the_next_one_is_sent_or_refused", t_number_after_one_correction_the_next_one_is_sent_or_refused},
            {"long_edit_keeps_its_number_for_a_second_edit", t_number_long_edit_keeps_its_number_for_a_second_edit},
            {"short_edit_keeps_its_number_for_a_second_edit", t_number_short_edit_keeps_its_number_for_a_second_edit},
            {"withdrawn_and_sent_again_keeps_new_number", t_number_withdrawn_and_sent_again_keeps_new_number},
            {"the_message_can_still_be_taken_down", t_number_the_message_can_still_be_taken_down})
