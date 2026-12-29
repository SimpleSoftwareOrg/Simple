#include <stdio.h>
#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"

enum { WORDS_BYTES = 256, WORDS_BLOCKS = 5, WORDS_DOCUMENT_BYTES = 32768 };

static const char words_waiting[] = "posts_waiting";
static const char words_planned[] = "posts_planned";
static const char words_not_sent[] = "posts_not_sent";
static const char words_post[] = "post";
static const char words_approval[] = "post_approval";

typedef struct words_line {
    const char *block;
    const char *part;
    const char *words;
} words_line;

typedef struct words_state {
    const char *state;
    const char *words;
    const char *tone;
} words_state;

static const char *const words_blocks[WORDS_BLOCKS] = {words_waiting, words_planned, words_not_sent, words_post, words_approval};
static char words_kept[WORDS_BLOCKS][WORDS_DOCUMENT_BYTES + 1];

static const char *words_document(const char *block) {
    uint32_t index = 0;
    while (index + 1u < WORDS_BLOCKS && words_blocks[index] != block) index++;
    if (words_kept[index][0] == '\0') {
        (void)snprintf(words_kept[index], sizeof words_kept[index], "%s", face_day_kit_read(words_blocks[index], SCREENFILE_WIDE)->drawn.document);
    }
    return words_kept[index];
}

static bool words_in(const words_line *line) {
    char mark[WORDS_BYTES];
    (void)snprintf(mark, sizeof mark, "{\"id\":\"%s\",", line->part);
    const char *part = strstr(words_document(line->block), mark);
    if (part == NULL) return false;
    const char *next = strstr(part + 1, "{\"id\":\"");
    const char *place = strstr(part, line->words);
    return place != NULL && (next == NULL || place < next);
}

static void words_all(ctest_t *test, const words_line *lines, size_t count) {
    for (size_t index = 0; index < count; index++) ctest_check(test, words_in(&lines[index]), lines[index].block, (int)index, lines[index].words);
}

static const words_state words_states[] = {{"not_sure", "Not sure", "error"},
                                           {"not_sent", "Not sent", "error"},
                                           {"stopped", "Stopped", "error"},
                                           {"too_late", "Too late", "error"},
                                           {"needs_help", "Needs help", "error"},
                                           {"still_online", "Taken back, but still online", "error"},
                                           {"needs_a_yes", "Needs a yes", "warning"},
                                           {"by_hand", "By hand", "warning"},
                                           {"no_address", "No address", "warning"},
                                           {"needs_a_new_yes", "Needs a new yes", "warning"},
                                           {"no_text", "No text", "warning"},
                                           {"too_long", "Too long", "warning"},
                                           {"no_key", "No key", "warning"},
                                           {"text_is_old", "Text is old", NULL},
                                           {"waits_for_the_others", "Waits for the others", NULL},
                                           {"planned", "Planned", NULL},
                                           {"being_sent", "Being sent", NULL},
                                           {"posted", "Posted", NULL},
                                           {"taken_back", "Taken back", NULL},
                                           {"no_time_yet", "No time yet", NULL},
                                           {"has_begun", "Has begun", NULL},
                                           {"out_of_date", "Out of date", NULL},
                                           {"waits", "Waits", NULL},
                                           {"switched_off", "Switched off", NULL},
                                           {"quiet_day", "Quiet day", NULL},
                                           {"gone", "Gone", NULL}};

static bool words_pair(const char *block, const char *part, const char *state, const char *value) {
    char pair[WORDS_BYTES];
    (void)snprintf(pair, sizeof pair, "\"%s\":\"%s\"", state, value);
    return words_in(&(words_line){block, part, pair});
}

static const words_state *words_state_of(const char *state) {
    for (size_t index = 0; index < sizeof words_states / sizeof *words_states; index++) {
        if (strcmp(words_states[index].state, state) == 0) return &words_states[index];
    }
    return NULL;
}

static void words_check_state(ctest_t *test, const char *block, const char *part, const words_state *state) {
    static const char *const tones[] = {"error", "warning"};
    CHECK(test, words_pair(block, part, state->state, state->words));
    for (size_t tone = 0; tone < sizeof tones / sizeof *tones; tone++) {
        const bool wanted = state->tone != NULL && strcmp(state->tone, tones[tone]) == 0;
        CHECK_EQ_U64(test, words_pair(block, part, state->state, tones[tone]), wanted);
    }
}

static void t_every_state_has_its_words_and_one_tone(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof words_states / sizeof *words_states, POSTING_COLUMNS_STATE_COUNT);
    for (uint8_t number = 1; number <= POSTING_COLUMNS_STATE_COUNT; number++) {
        const words_state *state = words_state_of(posting_columns_state_word(number));
        CHECK(test, state != NULL);
        if (state == NULL) return;
        words_check_state(test, words_waiting, "post_state", state);
        words_check_state(test, words_post, "gw", state);
    }
    CHECK(test, words_in(&(words_line){words_waiting, "post_state", "\"otherwise\":\"quiet\""}));
    CHECK(test, words_in(&(words_line){words_post, "gw", "\"otherwise\":\"quiet\""}));
}

static const char *const words_looks[] = {
    "\"post\":\"Not known whether it is online. Look at the channel first.\"",
    "\"change\":\"Not known whether the new text is online. Look at the channel first.\"",
    "\"deletion\":\"Taken back, but not known whether it is gone. Look at the channel first.\"",
    "\"older\":\"The old text was to be deleted, but it is not known whether it is gone. Look first.\"",
    "\"old_text\":\"The old text is still online.\"",
    "\"left\":\"Taken back, but still online. Somebody has to delete it on the channel.\""};

static void t_a_doubt_has_the_same_words_on_the_lists_and_on_the_post(ctest_t *test) {
    static const words_line places[] = {{words_waiting, "warning_words", ""}, {words_planned, "warning_words", ""},
                                        {words_not_sent, "warning_words", ""}, {words_post, "tw", ""}};
    for (size_t place = 0; place < sizeof places / sizeof *places; place++) {
        for (size_t look = 0; look < sizeof words_looks / sizeof *words_looks; look++) {
            words_all(test, &(words_line){places[place].block, places[place].part, words_looks[look]}, 1);
        }
        CHECK(test, words_in(&(words_line){places[place].block, places[place].part, "\"juiTone\":\"error\""}));
    }
}

static const char *const words_ways[] = {
    "\"being_sent\":\"It is being sent now. The channel has not answered yet, so it is not known whether it is online.\"",
    "\"unchecked\":{\"@call\":\"formatString\",\"args\":{\"value\":\"It is not known here whether the key for ",
    "\"change\":\"Goes out by itself: it changes the message that is online.\"",
    "\"itself\":\"Goes out by itself.\"",
    "\"by_hand\":\"Goes out by hand: somebody has to post it.\"",
    "\"desk\":\"Goes out at the desk: somebody has to post it.\"",
    "\"later\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Goes out later than planned: ",
    "\"old_online\":\"Does not go out: an older message of this post may still be online.\"",
    "\"quiet_day\":\"Does not go out: its day was made a quiet day.\"",
    "\"no_yes\":\"Does not go out: it needs a new yes.\"",
    "\"too_long\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Does not go out: its text is longer than ",
    "\"no_key\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Does not go out: the key of ",
    "\"not_allowed\":\"Does not go out: the club's rules do not allow its text now.\"",
    "\"otherwise\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Does not go out: ${juiKnown(value: channel, otherwise: 'the channel')}${juiChoose(",
    "way_out, b: 'disabled'), then: ' is disabled'",
    "way_out, b: 'off'), then: ' is switched off'",
    "way_out, b: 'stopped'), then: ' is stopped'",
    "way_out, b: 'no_place'), then: ' has no address to post to'",
    "way_out, b: 'paused'), then: ' asked for a pause that ends too late for it', else: ' was set to be worked by hand before it left'"};

static void t_what_holds_a_post_is_said_and_never_that_it_goes(ctest_t *test) {
    static const words_line places[] = {{words_waiting, "held", ""}, {words_planned, "hold", ""}, {words_post, "faw", ""}};
    for (size_t place = 0; place < sizeof places / sizeof *places; place++) {
        for (size_t way = 0; way < sizeof words_ways / sizeof *words_ways; way++) {
            words_all(test, &(words_line){places[place].block, places[place].part, words_ways[way]}, 1);
        }
    }
}

static uint32_t words_count(const char *block, const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(words_document(block), words); place != NULL; place = strstr(place + strlen(words), words)) count++;
    return count;
}

static void t_only_the_step_approve_asks_for_an_approval(ctest_t *test) {
    static const words_line lines[] = {
        {words_post, "fja", "\"juiShown\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"lacks\"},\"b\":\"nothing\"}},\"children\":[\"fjw\"]"},
        {words_post, "fjb", "{\"a\":{\"@path\":\"lacks\"},\"b\":\"nothing\"}},\"then\":false,\"else\":true}},\"children\":[\"fjx\"]"},
        {words_post, "fjw", "step, b: 'approve'), then: 'Read the text. If it is right, tell Claude: \\\"Show me the post'"},
        {words_post, "fjw", "step, b: 'approve'), then: ', I want to approve it.\\\"'"},
        {words_post, "fjx", "\"look_only\":\"This login only looks.\""},
        {words_post, "fjx", "\"approve\":\"Read the text. You may read posts, but not approve them yet. To get that right, tell Claude: "}};
    words_all(test, lines, sizeof lines / sizeof *lines);
    CHECK_EQ_U64(test, words_count(words_post, "I want to approve it"), 1);
    CHECK_EQ_U64(test, words_count(words_waiting, "approve it") + words_count(words_planned, "approve it") + words_count(words_not_sent, "approve it"), 0);
}

static void t_every_step_has_its_words(ctest_t *test) {
    static const words_line lines[] = {
        {words_post, "fjw", "\"ask\":\"Ask Claude what to do with this post.\""},
        {words_post, "fjw", "step, b: 'send_again'), then: 'To send it after all, tell Claude: \\\"Send the post'"},
        {words_post, "fjw", "step, b: 'send_again_online'), then: 'To send the new text after all, tell Claude: \\\"Send the new text of the post'"},
        {words_post, "fjw", "step, b: 'look'), then: 'Open the channel and look. Then tell Claude: \\\"The post'"},
        {words_post, "fjw", "step, b: 'look'), then: ' is online.\\\" Or: \\\"It is not online.\\\"'"},
        {words_post, "fjw", "step, b: 'look_new'), then: 'Open the channel and look. Then tell Claude: \\\"The new text of the post'"},
        {words_post, "fjw", "step, b: 'gone'), then: 'Open the channel. If the post is still there, delete it. Then tell Claude: \\\"The post'"},
        {words_post, "fjw", "step, b: 'gone'), then: ' is gone.\\\"'"},
        {words_post, "hw", "\"look\":\"Do not post it by hand before that: it would be there twice.\""},
        {words_post, "hw", "\"send_again\":\"Claude takes it back, shows you the text again and asks for your yes.\""},
        {words_post, "hw", "\"send_again_online\":\"The old post is still online. "},
        {words_post, "hw", "\"said\":\"These are words for Claude.\""},
        {words_post, "fjx", "lacks, b: 'role'), then: 'the role of an editor'"},
        {words_post, "fjx", "lacks, b: 'approver'), then: 'the approver right', else: 'the role of an editor and the approver right'"}};
    words_all(test, lines, sizeof lines / sizeof *lines);
}

static void t_words_that_were_taken_away_are_named(ctest_t *test) {
    static const char refused[] = "\"refused\":\"Refused by the channel. Ask Claude what the channel answered.\"";
    static const char hidden[] = "\"private\":\"A long number, a key or an address stands here, which this page does not show. Ask Claude for these words.\"";
    static const words_line lines[] = {{words_waiting, "reason", refused}, {words_waiting, "reason", hidden},
                                       {words_not_sent, "reason", refused}, {words_not_sent, "reason", hidden},
                                       {words_post, "fcw", refused}, {words_post, "fcw", hidden},
                                       {words_post, "fdw", refused}, {words_post, "fdw", hidden}};
    words_all(test, lines, sizeof lines / sizeof *lines);
}

static void t_an_approval_says_whether_it_counts_and_why_not(ctest_t *test) {
    static const words_line lines[] = {
        {words_approval, "words", "\"counts\":\"Approved\""},
        {words_approval, "words", "\"ended\":\"That approval no longer counts.\""},
        {words_approval, "words", "\"none\":\"Nobody has approved this text yet.\""},
        {words_approval, "who", "\"juiShown\":{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"yes_at\"}}}"},
        {words_approval, "who_text", "if: person_gone, then: 'a person who is no longer in the team list'"},
        {words_approval, "why", "\"juiShown\":{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"why\"}}}"},
        {words_approval, "why_text", "\"event_changed\":\"the event changed after it\""},
        {words_approval, "why_text", "\"rejected\":\"the post was rejected after it\""},
        {words_approval, "why_text", "\"taken_back\":\"the post was taken back after it\""},
        {words_approval, "why_text", "\"setting_changed\":\"a setting of the post or its week changed after it\""},
        {words_approval, "why_text", "\"earlier_online\":\"an earlier text of it may be online\""}};
    words_all(test, lines, sizeof lines / sizeof *lines);
}

static void t_a_post_without_an_event_and_its_channel_are_named(ctest_t *test) {
    static const char title[] = "{\"none\":\"Post without an event\",\"gone\":\"(event removed)\",\"nameless\":\"(no name)\"}";
    static const words_line lines[] = {
        {words_waiting, "post_title", title}, {words_planned, "post_title", title}, {words_not_sent, "post_title", title},
        {words_post, "dw", "{\"none\":\"Without an event\",\"gone\":\"(event removed)\",\"nameless\":\"(no name)\"}"},
        {words_post, "s", "{\"if\":{\"@path\":\"service_in_name\"},\"then\":{\"@path\":\"channel\"}"},
        {words_post, "s", "\"value\":\"Telegram, ${channel}\""}, {words_post, "s", "\"value\":\"Viber, ${channel}\""},
        {words_post, "s", "\"value\":\"Google, ${channel}\""}, {words_post, "s", "\"value\":\"Facebook, ${channel}\""},
        {words_post, "s", "\"value\":\"Instagram, ${channel}\""}, {words_post, "s", "\"unknown\":{\"@path\":\"channel\"}"},
        {words_post, "uw", "\"signs\":\"A sign that this device cannot draw is an empty box or nothing here. The post itself is not changed.\""}};
    words_all(test, lines, sizeof lines / sizeof *lines);
}

static void t_the_only_press_opens_a_post(ctest_t *test) {
    static const char opens[] = "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to_post\"}}}}";
    for (uint32_t index = 0; index < WORDS_BLOCKS; index++) {
        const char *block = words_blocks[index];
        const uint32_t wanted = block == words_post || block == words_approval ? 0 : 1;
        CHECK(test, strlen(words_document(block)) > 0);
        CHECK_EQ_U64(test, words_count(block, opens), wanted);
        CHECK_EQ_U64(test, words_count(block, "\"action\":"), wanted);
        CHECK_EQ_U64(test, words_count(block, "\"component\":\"Button\""), wanted);
    }
}

CTEST_SUITE("face_posts_words", {"every_state_has_its_words_and_one_tone", t_every_state_has_its_words_and_one_tone},
            {"a_doubt_has_the_same_words_on_the_lists_and_on_the_post", t_a_doubt_has_the_same_words_on_the_lists_and_on_the_post},
            {"what_holds_a_post_is_said_and_never_that_it_goes", t_what_holds_a_post_is_said_and_never_that_it_goes},
            {"only_the_step_approve_asks_for_an_approval", t_only_the_step_approve_asks_for_an_approval},
            {"every_step_has_its_words", t_every_step_has_its_words},
            {"words_that_were_taken_away_are_named", t_words_that_were_taken_away_are_named},
            {"an_approval_says_whether_it_counts_and_why_not", t_an_approval_says_whether_it_counts_and_why_not},
            {"a_post_without_an_event_and_its_channel_are_named", t_a_post_without_an_event_and_its_channel_are_named},
            {"the_only_press_opens_a_post", t_the_only_press_opens_a_post})
