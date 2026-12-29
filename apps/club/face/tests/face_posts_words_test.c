#include <stdio.h>
#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/say_kit.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"

enum { WORDS_BYTES = 256, WORDS_BLOCKS = 5, WORDS_DOCUMENT_BYTES = 32768, WORDS_DATA_BYTES = 4096 };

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
    static const char title[] = "{\"none\":\"Post without an event\",\"gone\":\"(event removed)\"},\"otherwise\":\"\"}},\"otherwise\":\"(no name)\"";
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

typedef struct words_frame {
    const char *head;
    const char *tail;
} words_frame;

static const words_frame words_list_frame = {
    "{'posts':{'none':[],'rows':[{'name_short':'Quiz night','event':'named','channel':'Tg main','many_channels':false,'night_day':null,"
    "'other_year':null,'leaves_at':'2027-01-17T10:29','leaves_other_year':false,'pause_ends_at':'2027-01-18T09:00','looks':[]",
    "}]}}"};

static const words_frame words_post_frame = {
    "{'post':{'none':[],'rows':[{'name':'Quiz night','name_short':'Quiz night','event':'named','channel':'Tg main','leaves':null,"
    "'leaves_said':null,'leaves_at':null,'leaves_other_year':null,'pause_ends_at':null,'service':null,'service_in_name':null,'says':null,"
    "'says_unsaid':null,'left_there':null,'starts_at':null,'starts_other_year':null,'ends_at':null,'ends_other_year':null,'event_at':null,"
    "'button':null,'test':false,'step':null,'step_said':null,'lacks':null,'call_by':null,'call_name':null,'call_day':null,'call_channel':null,"
    "'text':null,'looks':[],'pictures':[],'places':[],'firsts':[],'notes':[],'finds':[],'unread':[]",
    ",'prices':[{'name':'Early','place_number':1,'price_cents':1500,'for_two':false},{'name':'Couple','place_number':2,'price_cents':0,'for_two':true},"
    "{'name':null,'place_number':3,'price_cents':2505,'for_two':false}]}]}}"};

typedef struct words_row {
    const char *state;
    const char *way_out;
    const char *said;
    const char *unsaid;
} words_row;

typedef struct words_way {
    words_row row;
    const char *wanted;
} words_way;

static const char *words_drawn(const char *block, words_row row) {
    static char data[WORDS_DATA_BYTES];
    const words_frame *frame = block == words_post ? &words_post_frame : &words_list_frame;
    int bytes = snprintf(data, sizeof data, "%s,'state':%s,'way_out':%s,'said':%s,'unsaid':%s%s", frame->head, row.state, row.way_out, row.said,
                         row.unsaid, frame->tail);
    if (bytes < 0 || (size_t)bytes >= sizeof data) return "no room";
    for (char *sign = strchr(data, '\''); sign != NULL; sign = strchr(sign, '\'')) *sign = '"';
    return say_kit_said(words_document(block), data);
}

static void t_the_prices_have_the_letters_they_always_had(ctest_t *test) {
    static const char wanted[] = "Prices|Early 15.00\xC2\xA0\xE2\x82\xAC|Couple 0.00\xC2\xA0\xE2\x82\xAC for two|Ticket 3 25.05\xC2\xA0\xE2\x82\xAC";
    const char *said = words_drawn(words_post, (words_row){"'posted'", "null", "null", "null"});
    CHECK_EQ_STR(test, strstr(said, wanted) == NULL ? said : wanted, wanted);
    CHECK_EQ_U64(test, words_count(words_post, "formatMinorUnits"), 0);
    CHECK_EQ_U64(test, words_count(words_post, "${juiMoney(value: price_cents, currency: 'EUR')}"), 1);
}

static void words_planned_as(ctest_t *test, const char *lead, const words_way *ways, size_t count) {
    for (size_t index = 0; index < count; index++) {
        char wanted[WORDS_BYTES];
        (void)snprintf(wanted, sizeof wanted, "%s%s%s", lead, ways[index].wanted[0] == '\0' ? "" : "|", ways[index].wanted);
        CHECK_EQ_STR(test, words_drawn(words_planned, ways[index].row), wanted);
    }
}

static void t_a_planned_post_without_a_state_says_what_holds_it(ctest_t *test) {
    static const words_way ways[] = {
        {{"null", "'off'", "null", "null"}, "Does not go out: Tg main is switched off."},
        {{"null", "'disabled'", "null", "null"}, "Does not go out: Tg main is disabled."},
        {{"null", "'stopped'", "null", "null"}, "Does not go out: Tg main is stopped."},
        {{"null", "'no_place'", "null", "null"}, "Does not go out: Tg main has no address to post to."},
        {{"null", "'paused'", "null", "null"}, "Does not go out: Tg main asked for a pause that ends too late for it."},
        {{"null", "'handed_over'", "null", "null"}, "Does not go out: Tg main was set to be worked by hand before it left."},
        {{"null", "'no_key'", "null", "null"}, "Does not go out: the key of Tg main's bot is missing."},
        {{"null", "'later'", "null", "null"}, "Goes out later than planned: Tg main asked for a pause until Mon 18 Jan, 09:00."},
        {{"null", "'by_hand'", "null", "null"}, "Goes out by hand: somebody has to post it."},
        {{"null", "'desk'", "null", "null"}, "Goes out at the desk: somebody has to post it."},
        {{"null", "'quiet_day'", "null", "null"}, "Does not go out: its day was made a quiet day."},
        {{"null", "'no_yes'", "null", "null"}, "Does not go out: it needs a new yes."},
        {{"null", "'too_long'", "null", "null"}, "Does not go out: its text is longer than Tg main takes."},
        {{"null", "'old_online'", "null", "null"}, "Does not go out: an older message of this post may still be online."},
        {{"null", "'not_allowed'", "null", "null"}, "Does not go out: the club's rules do not allow its text now."},
        {{"null", "'unchecked'", "null", "null"}, "It is not known here whether the key for Tg main is there."},
        {{"null", "'change'", "null", "null"}, "Goes out by itself: it changes the message that is online."}};
    words_planned_as(test, "Quiz night|Sun 17 Jan, 10:29", ways, sizeof ways / sizeof ways[0]);
}

static void t_a_planned_post_that_nothing_holds_says_no_more(ctest_t *test) {
    static const words_way ways[] = {
        {{"null", "'itself'", "null", "null"}, ""},          {{"null", "null", "null", "null"}, ""},
        {{"'planned'", "'itself'", "null", "null"}, ""},     {{"'not_sure'", "'off'", "null", "null"}, ""},
        {{"'planned'", "'off'", "null", "null"}, "Does not go out: Tg main is switched off."},
        {{"'being_sent'", "'itself'", "null", "null"}, "It is being sent now. The channel has not answered yet, so it is not known whether it is online."},
        {{"'being_sent'", "null", "null", "null"}, "It is being sent now. The channel has not answered yet, so it is not known whether it is online."}};
    words_planned_as(test, "Quiz night|Sun 17 Jan, 10:29", ways, sizeof ways / sizeof ways[0]);
}

static void t_a_reason_is_said_without_a_state_too(ctest_t *test) {
    static const words_way ways[] = {
        {{"null", "'off'", "'It has no picture.'", "null"}, "Quiz night|It has no picture."},
        {{"null", "null", "null", "'private'"},
         "Quiz night|A long number, a key or an address stands here, which this page does not show. Ask Claude for these words."},
        {{"null", "null", "null", "null"}, "Quiz night"},
        {{"'not_sure'", "'off'", "'It has no picture.'", "null"}, "Quiz night|Not sure"},
        {{"'stopped'", "null", "null", "null"}, "Quiz night|Stopped"},
        {{"'stopped'", "null", "null", "'usual'"}, "Quiz night|Stopped|The channel is stopped"},
        {{"'planned'", "'off'", "null", "'usual'"}, "Quiz night|Planned|Does not go out: Tg main is switched off."}};
    for (size_t index = 0; index < sizeof ways / sizeof ways[0]; index++) {
        CHECK_EQ_STR(test, words_drawn(words_waiting, ways[index].row), ways[index].wanted);
    }
    CHECK_EQ_STR(test, words_drawn(words_not_sent, (words_row){"null", "null", "'It has no picture.'", "null"}), "Quiz night|Not sent|It has no picture.");
}

static void t_one_post_without_a_state_names_what_is_missing(ctest_t *test) {
    static const char missing[] = "Tg main|What is missing|It has no picture.|Prices|";
    static const char held[] = "Planned|Tg main|What holds it|Does not go out: Tg main is switched off.|Prices|";
    const char *said = words_drawn(words_post, (words_row){"null", "'off'", "'It has no picture.'", "null"});
    CHECK_EQ_STR(test, strncmp(said, missing, sizeof missing - 1u) == 0 ? missing : said, missing);
    said = words_drawn(words_post, (words_row){"'planned'", "'off'", "null", "null"});
    CHECK_EQ_STR(test, strncmp(said, held, sizeof held - 1u) == 0 ? held : said, held);
}

CTEST_SUITE("face_posts_words", {"every_state_has_its_words_and_one_tone", t_every_state_has_its_words_and_one_tone},
            {"a_doubt_has_the_same_words_on_the_lists_and_on_the_post", t_a_doubt_has_the_same_words_on_the_lists_and_on_the_post},
            {"what_holds_a_post_is_said_and_never_that_it_goes", t_what_holds_a_post_is_said_and_never_that_it_goes},
            {"only_the_step_approve_asks_for_an_approval", t_only_the_step_approve_asks_for_an_approval},
            {"every_step_has_its_words", t_every_step_has_its_words},
            {"words_that_were_taken_away_are_named", t_words_that_were_taken_away_are_named},
            {"an_approval_says_whether_it_counts_and_why_not", t_an_approval_says_whether_it_counts_and_why_not},
            {"a_post_without_an_event_and_its_channel_are_named", t_a_post_without_an_event_and_its_channel_are_named},
            {"the_only_press_opens_a_post", t_the_only_press_opens_a_post},
            {"the_prices_have_the_letters_they_always_had", t_the_prices_have_the_letters_they_always_had},
            {"a_planned_post_without_a_state_says_what_holds_it", t_a_planned_post_without_a_state_says_what_holds_it},
            {"a_planned_post_that_nothing_holds_says_no_more", t_a_planned_post_that_nothing_holds_says_no_more},
            {"a_reason_is_said_without_a_state_too", t_a_reason_is_said_without_a_state_too},
            {"one_post_without_a_state_names_what_is_missing", t_one_post_without_a_state_names_what_is_missing})
