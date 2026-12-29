#include <string.h>

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { SAID_CHANNEL = 3, SAID_START = 1800000000 };

static const char SAID_DAY[] = "20833";

typedef struct said_show {
    posting_columns_waiting row;
    posting_sheets_source source;
    bool is_whole;
    uint8_t reserved[7];
} said_show;

static posting_sheets_kit_pair said_pair;
static char said_digits[ROWS_DIGITS_BYTES];
static posting_content_state said_content;
static uint8_t said_event[EDITORIAL_ID_BYTES];
static const uint8_t said_post[EDITORIAL_ID_BYTES] = {7};

static said_show said_of(const char *title, const char *text) {
    said_show show = {0};
    const core_str_t words = core_str_from_cstr(text);
    show.row.item = (posting_columns_item){.title = core_str_from_cstr(title), .channel = core_str_from_cstr("Main"), .has_item_id = 1u,
                                           .has_post_id = 1u, .state = POSTING_COLUMNS_STATE_NEEDS_YES};
    memcpy(show.row.item.post_id, said_post, sizeof said_post);
    show.source = (posting_sheets_source){.viewer = &posting_sheets_kit_viewer, .content = &said_content, .event_id = said_event, .text = words,
                                          .channel = SAID_CHANNEL, .post_state = EDITORIAL_POST_SCHEDULED_STATE};
    return show;
}

static void said_named(const char *name) {
    memset(&said_content, 0, sizeof said_content);
    memset(said_event, 0, sizeof said_event);
    said_event[0] = 6u;
    said_content.events[0].used = 1u;
    said_content.events[0].event_id[0] = 6u;
    said_content.events[0].has_name = 1u;
    said_content.events[0].name_len = (uint8_t)(strlen(name) & UINT8_MAX);
}

static void said_without_event(void) {
    said_named("");
    memset(said_event, 0, sizeof said_event);
    posting_approval_mark_no_event(said_event);
}

static void said_fill(rows *builder, const void *subject) {
    const said_show *show = subject;
    const posting_sheets_line line = {.row = &show->row, .source = &show->source, .wants_looks = !show->is_whole};
    posting_sheets_put_row(builder, &line);
    if (!show->is_whole) return;
    posting_sheets_put_service(builder, &show->row.item, &show->source);
    posting_sheets_put_next_step(builder, &show->row.item, &show->source);
    posting_sheets_put_call(builder, &show->row.item, &show->source);
    posting_sheets_put_looks(builder, &show->row.item, &show->source);
    posting_sheets_put_not_read(builder, 0u, show->source.text);
}

static core_str_t said_cell_of(const said_show *show, uint16_t shape, const char *name) {
    rows_table table = show->is_whole ? posting_sheets_whole_table : posting_sheets_list_table;
    rows_data data;
    rows_place place = {0};
    posting_sheets_kit_write(&said_pair, show, said_fill, said_fill);
    if (!rows_data_open(&data, said_pair.sheet, said_pair.sheet_bytes, show->is_whole ? &posting_sheets_whole_table : &posting_sheets_list_table)) {
        return core_str_from_cstr("not whole");
    }
    table.shape = shape;
    data.table = &table;
    if (!rows_data_next(&data, &place)) return (core_str_t){0};
    return rows_data_text(&data, place, core_str_from_cstr(name), said_digits);
}

static bool said_what(const said_show *show, uint16_t shape, const char *words) {
    const core_str_t cell = said_cell_of(show, shape, "what");
    return words == NULL ? cell.ptr == NULL : core_str_eq(cell, core_str_from_cstr(words));
}

static bool said_is(const said_show *show, const char *name, const char *words) {
    const core_str_t cell = said_cell_of(show, POSTING_SHEETS_SHAPE_POST, name);
    return words == NULL ? cell.ptr == NULL : core_str_eq(cell, core_str_from_cstr(words));
}

static bool said_name(const char *title, const char *text, const char *name, const char *event) {
    said_show show = said_of(title, text);
    bool same = said_is(&show, "name", name) && said_is(&show, "event", event);
    show.is_whole = true;
    return same && said_is(&show, "name", name) && said_is(&show, "event", event);
}

static core_str_t said_name_of(const char *text) {
    const said_show show = said_of("", text);
    return said_cell_of(&show, POSTING_SHEETS_SHAPE_POST, "name");
}

static void an_event_gives_its_name(ctest_t *test) {
    said_named("Quiz night");
    CHECK(test, said_name("Quiz night", "Bring two friends.", "Quiz night", "named"));
    CHECK(test, said_name("Quiz night", "", "Quiz night", "named"));
}

static bool said_cut(const char *name, const char *wanted) {
    said_named(name);
    return said_name(name, "Text", wanted, "named");
}

static void a_cut_name_ends_with_a_word(ctest_t *test) {
    static const char even[] = "\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434 "
                               "\u0434\u0434\u0434\u0434\u0434";
    static const char odd[] = "\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434 "
                              "\u0434\u0434\u0434\u0434\u0434\u0434";
    CHECK(test, said_cut("Slow Music and Long Letters: an evening for everybody wh", "Slow Music and Long Letters: an evening for everybody\u2026"));
    CHECK(test, said_cut("Slow Music and Long Letters: an evening for everybody w", "Slow Music and Long Letters: an evening for everybody w"));
    CHECK(test, sizeof even == 54u && said_cut(even, even));
    CHECK(test, sizeof odd == 56u && said_cut(odd, "\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434"
                                                   "\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u2026"));
    CHECK(test, said_cut("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
                         "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\u2026"));
}

static void a_post_without_event_is_called_by_its_words(ctest_t *test) {
    static const char given[] = "(written by a person)";
    said_without_event();
    CHECK(test, said_name(given, "Garden breakfast\nWith music.", "Garden breakfast", "none"));
    CHECK(test, said_name(given, " \n Garden breakfast", "Garden breakfast", "none"));
    CHECK(test, said_name(given, "Hello!\nWith music.", "Hello! With music.", "none"));
    CHECK(test, said_name(given, "", NULL, "none"));
    CHECK(test, said_name(given, "A garden breakfast with music, warm bread, three kinds of jam and a long table under the old trees",
                          "A garden breakfast with music, warm bread, three kinds of jam and a long table under\u2026", "none"));
}

static void every_long_text_is_cut_at_a_word(ctest_t *test) {
    static char text[POSTING_SHEETS_TITLE_BYTES + 20];
    core_str_t cell;
    said_without_event();
    for (size_t space = 60u; space < sizeof text - 10u; space++) {
        memset(text, 'a', sizeof text - 1u);
        text[sizeof text - 1u] = '\0';
        text[30] = ' ';
        text[space] = ' ';
        cell = said_name_of(text);
        CHECK_EQ_U64(test, cell.len, (space <= POSTING_SHEETS_TITLE_BYTES - 3u ? space : 30u) + 3u);
        CHECK(test, cell.len > 3u && memcmp(cell.ptr + cell.len - 4u, "a\u2026", 4u) == 0);
    }
    text[30] = 'a';
    text[POSTING_SHEETS_TITLE_BYTES - 3] = '\0';
    CHECK(test, said_name("", text, text, "none"));
    memset(text, 'a', sizeof text - 1u);
    CHECK_EQ_U64(test, said_name_of(text).len, POSTING_SHEETS_TITLE_BYTES);
}

static bool said_short_name(const char *title, const char *wanted) {
    const said_show show = said_of(title, "Text");
    said_named("Quiz night");
    return said_is(&show, "name_short", wanted);
}

static void a_short_name_of_sixty_letters_stays_whole(ctest_t *test) {
    static const char sixty[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
    static const char solid[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    CHECK(test, sizeof sixty == 61u && said_short_name(sixty, sixty));
    CHECK(test, sizeof solid == 62u && said_short_name(solid, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\u2026"));
}

static void a_short_name_stops_at_sixty_letters(ctest_t *test) {
    static const char over[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbbb";
    said_show show = said_of("Quiz night", "Text");
    core_str_t got;
    said_named("Quiz night");
    CHECK(test, said_is(&show, "name_short", "Quiz night"));
    show.row.item.title = core_str_from_cstr(over);
    got = said_cell_of(&show, POSTING_SHEETS_SHAPE_POST, "name_short");
    CHECK(test, got.len == 43u && memcmp(got.ptr, over, 40u) == 0 && memcmp(got.ptr + 40u, "\u2026", 3u) == 0);
}

static void an_event_that_is_gone_or_has_no_name_is_told_apart(ctest_t *test) {
    said_named("");
    CHECK(test, said_name("(no name)", "Garden breakfast", "Garden breakfast", "nameless"));
    said_event[0] = 9u;
    CHECK(test, said_name("(event removed)", "Garden breakfast", "Garden breakfast", "gone"));
    CHECK(test, said_name("(event removed)", "", NULL, "gone"));
}

static said_show said_draft(const char *title, const char *text) {
    said_show show = said_of(title, text);
    show.is_whole = true;
    show.row.item.can_approve = 1u;
    return show;
}

static bool said_step(const said_show *show, const char *step, const char *words, const char *lacks) {
    return said_is(show, "step", step) && said_is(show, "step_said", words) && said_is(show, "lacks", lacks);
}

static void only_a_post_that_needs_a_yes_is_to_be_approved(ctest_t *test) {
    said_show show = said_draft("Quiz night", "Text");
    said_named("Quiz night");
    for (uint8_t state = POSTING_COLUMNS_STATE_NONE; state <= POSTING_COLUMNS_STATE_COUNT; state++) {
        const bool needs_a_yes = state == POSTING_COLUMNS_STATE_NEEDS_YES || state == POSTING_COLUMNS_STATE_NEEDS_NEW_YES;
        show.row.item.state = state;
        show.row.item.can_approve = 1u;
        CHECK_EQ_U64(test, said_step(&show, "approve", NULL, "nothing"), needs_a_yes);
        show.row.item.can_approve = 0u;
        CHECK(test, !said_is(&show, "step", "approve"));
    }
}

static bool said_called(const said_show *show, const char *called_by, const char *name, const char *day) {
    return said_is(show, "call_by", called_by) && said_is(show, "call_name", name) && said_is(show, "call_day", day) && said_is(show, "call_channel", "Main");
}

static void a_quote_does_not_end_the_sentence_for_claude(ctest_t *test) {
    said_show show = said_draft("The \"Red\" \u201cRoom\u201d \u00abone\u00bb\n\u201etwo\u201f\u2033\uff02", "Text");
    show.row.item.channel = core_str_from_cstr("My \"own\"");
    said_named("The Room");
    CHECK(test, said_is(&show, "call_name", "The 'Red' 'Room' 'one' 'two'''") && said_is(&show, "call_channel", "My 'own'"));
}

static bool said_short(const char *text, const char *name) {
    const said_show show = said_draft("", text);
    said_without_event();
    return said_called(&show, "text", name, NULL);
}

static void a_post_without_event_has_a_short_name_for_claude(ctest_t *test) {
    CHECK(test, said_short("Quiz night: bring two friends and one good guess.", "Quiz night: bring two friends and one"));
    CHECK(test, said_short("One good guess.", "One good guess") && said_short("And so on. ...", "And so on"));
    CHECK(test, said_short("Who comes?", "Who comes?") && said_short("Dr. No is here", "Dr. No is here"));
    CHECK(test, said_short("The big \"summer\" evening", "The big summer evening"));
    CHECK(test, said_short("One, two, three \u2013\nand more", "One, two, three") && said_short("One ... two", "One ... two"));
}

static void a_title_of_dots_and_dashes_gives_way_to_the_day(ctest_t *test) {
    static const char *const titles[] = {"...", "........", "\u2026", "-", "\u2013 \u2014", "\u2018\u2019", "'", "?!", "\u201a\u2019 \u2022", "\u00b7",
                                         "\"'\""};
    static const char *const names[] = {"7", "-A-", "\u0427", "\u2026\u0427", "\U0001f384", "\u20ac"};
    for (size_t index = 0u; index < sizeof titles / sizeof *titles; index++) {
        said_show show = said_draft(titles[index], "Text");
        said_named(titles[index]);
        show.source.start_utc = SAID_START;
        CHECK(test, said_called(&show, "day", NULL, SAID_DAY));
    }
    for (size_t index = 0u; index < sizeof names / sizeof *names; index++) {
        said_show show = said_draft(names[index], "Text");
        said_named(names[index]);
        show.source.start_utc = SAID_START;
        CHECK(test, said_called(&show, "event", names[index], NULL));
    }
}

static void a_text_of_marks_alone_gives_way_to_the_day(ctest_t *test) {
    said_show show = said_draft("", "\"\" \u201c\u201d");
    said_without_event();
    CHECK(test, said_called(&show, "day", NULL, NULL));
    show.source.start_utc = SAID_START;
    CHECK(test, said_called(&show, "day", NULL, SAID_DAY));
}

static void a_name_for_claude_has_forty_signs(ctest_t *test) {
    CHECK(test, said_short("aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb", "aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb"));
    CHECK(test, said_short("aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbbb", "aaaaaaaaaaaaaaaaaaa"));
    CHECK(test, said_short("aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb c", "aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb"));
    CHECK(test, said_short("aaaaaaaaaabbbbbbbbbbaaaaaaaaaabbbbbbbbbbcc", "aaaaaaaaaabbbbbbbbbbaaaaaaaaaabbbbbbbbbb"));
    CHECK(test, said_short("\u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440"
                           " \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440",
                           "\u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440"
                           " \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440"));
}

static void said_neighbour(const char *text, uint8_t channel) {
    posting_content_post *post = &said_content.posts[1];
    memset(post, 0, sizeof *post);
    post->used = 1u;
    post->channel = channel;
    post->post_id[0] = 8u;
    posting_approval_mark_no_event(post->event_id);
    post->text_bytes = (uint16_t)(strlen(text) & UINT16_MAX);
    memcpy(post->text, text, post->text_bytes);
}

static void the_day_tells_two_posts_that_begin_the_same_apart(ctest_t *test) {
    static const char called[] = "Quiz night: bring two friends and one";
    said_show show = said_draft("", "Quiz night: bring two friends and one good guess.");
    said_without_event();
    show.source.start_utc = SAID_START;
    said_neighbour("Quiz night: bring two friends and one cake", SAID_CHANNEL);
    CHECK(test, said_called(&show, "text", called, SAID_DAY));
    said_neighbour("Quiz night: bring two friends and one cake", SAID_CHANNEL - 1u);
    CHECK(test, said_called(&show, "text", called, NULL));
    said_neighbour("Quiz night: bring three friends", SAID_CHANNEL);
    CHECK(test, said_called(&show, "text", called, NULL));
    said_neighbour("Quiz night: bring two friends and one cake", SAID_CHANNEL);
    memcpy(said_content.posts[1].post_id, said_post, sizeof said_post);
    CHECK(test, said_called(&show, "text", called, NULL));
    said_content.posts[1].post_id[0] = 8u;
    show.source.start_utc = 0;
    CHECK(test, said_called(&show, "text", called, NULL));
}

static void the_day_tells_two_events_of_one_name_apart(ctest_t *test) {
    said_show show = said_draft("Quiz night", "Text");
    said_named("Quiz night");
    memcpy(said_content.events[0].name, "Quiz night", 10u);
    said_content.events[0].has_core = 1u;
    said_content.events[0].start_utc = SAID_START;
    CHECK(test, said_called(&show, "event", "Quiz night", NULL));
    memcpy(&said_content.events[1], &said_content.events[0], sizeof said_content.events[0]);
    said_content.events[1].event_id[0] = 7u;
    CHECK(test, said_called(&show, "event", "Quiz night", SAID_DAY));
    said_content.events[1].name[0] = 'q';
    CHECK(test, said_called(&show, "event", "Quiz night", NULL));
}

static said_show said_not_sent(const char *step) {
    said_show show = said_draft("Quiz night", "Text");
    show.row.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
    show.row.item.step = core_str_from_cstr(step);
    return show;
}

static void a_post_that_was_not_sent_can_be_sent_again(ctest_t *test) {
    said_show show;
    said_named("Quiz night");
    show = said_not_sent(failed_words_next(&said_content, said_post, EDITORIAL_POST_SCHEDULED_STATE).todo);
    CHECK(test, said_step(&show, "send_again", NULL, "nothing"));
    show.source.post_state = EDITORIAL_POST_DRAFT;
    CHECK(test, said_step(&show, "said", "Look at it with show, then withdraw it, call edit, approve it and schedule it again; or only withdraw it",
                          "nothing"));
}

static void an_old_message_that_is_still_online_is_told(ctest_t *test) {
    said_show show;
    said_named("Quiz night");
    said_content.posts[0] = (posting_content_post){.used = 1u, .channel = SAID_CHANNEL, .state = EDITORIAL_POST_SCHEDULED_STATE, .is_live = 1u};
    memcpy(said_content.posts[0].post_id, said_post, sizeof said_post);
    said_content.posts[0].event_id[0] = 6u;
    show = said_not_sent("correct the text there by hand");
    CHECK(test, said_step(&show, "send_again_online", NULL, "nothing"));
}

static void a_way_the_page_does_not_know_keeps_its_words(ctest_t *test) {
    said_show show = said_not_sent("withdraw it, in other words");
    said_named("Quiz night");
    CHECK(test, said_step(&show, "said", "Withdraw it, in other words", "nothing"));
    show.row.item.step = core_str_from_cstr("");
    CHECK(test, said_step(&show, "ask", NULL, "nothing"));
    show.row.item.state = POSTING_COLUMNS_STATE_POSTED;
    CHECK(test, said_step(&show, NULL, NULL, NULL));
}

static bool said_reason(uint8_t state, const char *needs, const char *said, const char *unsaid) {
    said_show show = said_of("Quiz night", "Text");
    show.row.item.state = state;
    show.row.item.needs = core_str_from_cstr(needs);
    return said_is(&show, "said", said) && said_is(&show, "unsaid", unsaid);
}

static void a_reason_says_more_than_the_state(ctest_t *test) {
    said_named("Quiz night");
    CHECK(test, said_reason(POSTING_COLUMNS_STATE_NEEDS_YES, "a picture", "A picture", NULL));
    CHECK(test, said_reason(POSTING_COLUMNS_STATE_TEXT_OLD, "Needs a yes", "Needs a yes", NULL));
    CHECK(test, said_reason(POSTING_COLUMNS_STATE_NEEDS_YES, "", NULL, "ask") && said_reason(POSTING_COLUMNS_STATE_POSTED, "", NULL, NULL));
    for (uint8_t state = 1u; state <= POSTING_COLUMNS_STATE_COUNT; state++) {
        CHECK(test, said_reason(state, posting_columns_state_waiting(state), NULL, "usual"));
    }
}

static const char *const SAID_SECRETS[] = {"chat -1001234567890", "call 088 123 45 67 89", "ask some.one@example.org",
                                           "the key abcdefgh123456789012345678 is wrong", "see https://example.org/a?key=1234567890123"};

static void no_fact_holds_a_number_a_key_or_an_address(ctest_t *test) {
    said_named("Quiz night");
    for (size_t index = 0u; index < sizeof SAID_SECRETS / sizeof *SAID_SECRETS; index++) {
        const char *secret = SAID_SECRETS[index];
        said_show show = said_not_sent(secret);
        CHECK(test, said_reason(POSTING_COLUMNS_STATE_NEEDS_HELP, secret, NULL, "private"));
        CHECK(test, said_reason(POSTING_COLUMNS_STATE_NOT_SENT, secret, NULL, "refused"));
        CHECK(test, said_step(&show, "said", NULL, "nothing") && said_is(&show, "step_unsaid", "private"));
        CHECK(test, !posting_sheets_kit_holds(said_pair.sheet, said_pair.sheet_bytes, secret + 4));
    }
}

static bool said_looks(uint8_t state, uint8_t dropped, const char *what, uint32_t count) {
    said_show show = said_of("Quiz night", "Text");
    show.row.item.state = state;
    show.source.dropped_warnings = dropped;
    return said_what(&show, POSTING_SHEETS_SHAPE_LOOK, what) &&
           posting_sheets_kit_count(&said_pair, POSTING_SHEETS_SHAPE_LOOK) == count;
}

static void what_is_not_known_is_to_be_looked_at(ctest_t *test) {
    said_named("Quiz night");
    CHECK(test, said_looks(POSTING_COLUMNS_STATE_NOT_SURE, 0u, "post", 1u));
    CHECK(test, said_looks(POSTING_COLUMNS_STATE_NOT_SURE, POSTING_PAGE_DROPPED_DOUBT, "post", 1u));
    CHECK(test, said_looks(POSTING_COLUMNS_STATE_NOT_SURE, POSTING_PAGE_DROPPED_ONLINE, "post", 2u));
    CHECK(test, said_looks(POSTING_COLUMNS_STATE_STILL_ONLINE, POSTING_PAGE_DROPPED_ONLINE, "left", 1u));
    CHECK(test, said_looks(POSTING_COLUMNS_STATE_POSTED, POSTING_PAGE_DROPPED_ONLINE, "old_text", 1u));
    CHECK(test, said_looks(POSTING_COLUMNS_STATE_POSTED, 0u, NULL, 0u));
}

static void a_lost_answer_asks_to_look_and_never_to_post(ctest_t *test) {
    said_show show = said_draft("Quiz night", "Text");
    said_named("Quiz night");
    show.row.item.state = POSTING_COLUMNS_STATE_NOT_SURE;
    show.row.item.step = core_str_from_cstr("look, then resolve");
    CHECK(test, said_what(&show, POSTING_SHEETS_SHAPE_LOOK, "post") && said_step(&show, "look", NULL, "nothing"));
    show.row.item.step = core_str_from_cstr("type the number again");
    CHECK(test, said_step(&show, "said", "Type the number again", "nothing"));
    show.row.item.state = POSTING_COLUMNS_STATE_STILL_ONLINE;
    CHECK(test, said_step(&show, "gone", NULL, "nothing"));
}

static bool said_service(uint8_t service, const char *channel, const char *word, const char *in_name) {
    said_show show = said_draft("Quiz night", "Text");
    said_content.channels[SAID_CHANNEL - 1].has_desc = 1u;
    said_content.channels[SAID_CHANNEL - 1].desc.service = service;
    show.row.item.channel = core_str_from_cstr(channel);
    return said_is(&show, "channel", channel) && said_is(&show, "service", word) && said_is(&show, "service_in_name", in_name);
}

static void a_channel_without_a_known_service_stands_alone(ctest_t *test) {
    said_show show = said_draft("Quiz night", "Text");
    said_named("Quiz night");
    CHECK(test, said_is(&show, "service", NULL) && said_service(0u, "Main", NULL, NULL) && said_service(6u, "Main", NULL, NULL));
    show.source.channel = 0u;
    CHECK(test, said_is(&show, "service", NULL));
}

static void a_channel_stands_with_its_service(ctest_t *test) {
    said_named("Quiz night");
    CHECK(test, said_service(1u, "Tg main", "telegram", "0") && said_service(1u, "Telegram main", "telegram", "1"));
    CHECK(test, said_service(2u, "Main", "viber", "0") && said_service(3u, "Main", "google", "0"));
    CHECK(test, said_service(4u, "Main", "facebook", "0") && said_service(5u, "Main", "instagram", "0"));
}

static void what_nobody_wrote_is_not_known(ctest_t *test) {
    static const char *const names[] = {"name", "name_short", "night_day", "leaves_at", "said", "way_out", "pause_ends_at", "call_day"};
    said_show show = said_draft("", "");
    said_without_event();
    show.row.item.state = POSTING_COLUMNS_STATE_POSTED;
    for (size_t index = 0u; index < sizeof names / sizeof *names; index++) CHECK(test, said_is(&show, names[index], NULL));
    show.row.item.has_night = 1u;
    show.row.item.leaves = SAID_START;
    CHECK(test, said_is(&show, "night_day", "0") && said_is(&show, "leaves_at", "1800000000"));
    CHECK(test, said_is(&show, "to_post", "post:07000000000000000000000000000000"));
    show.row.item.has_item_id = 0u;
    CHECK(test, said_cell_of(&show, POSTING_SHEETS_SHAPE_POST, "id").ptr == NULL);
}

static bool said_signs(const char *text) {
    const said_show show = said_draft("Quiz night", text);
    return said_what(&show, POSTING_SHEETS_SHAPE_UNREAD, "signs");
}

static void signs_of_the_page_are_not_spoken_of(ctest_t *test) {
    said_named("Quiz night");
    CHECK(test, !said_signs("") && !said_signs("Plain words,\r\n\tand more: 10 % (yes)!"));
    CHECK(test, !said_signs("\u0412\u0435\u0447\u0435\u0440 \u201equiz\u201c \u2013 10 \u20ac \u2116 5 \u2026 caf\u00e9 \u2122 \u2212"));
    CHECK(test, !said_signs("\u0385 \u03c9 \u0401 \u04ff \u20b4 \u20bd \u017f \u2010 \u2027 \u2030 \u203a"));
}

static void a_strange_sign_is_spoken_of(ctest_t *test) {
    static const char *const strange[] = {"Garden \U0001F95E breakfast", "\u2764", "one\u200btwo", "\u0531", "\u0500",
                                          "\u0180", "\u036f", "\u2028", "\u203b", "e\u0301", "ends \xf0\x9f", "bad \xff"};
    said_named("Quiz night");
    for (uint32_t index = 0u; index < sizeof strange / sizeof strange[0]; index++) CHECK(test, said_signs(strange[index]));
}

CTEST_SUITE("posting_sheets_row",
            {"an_event_gives_its_name", an_event_gives_its_name},
            {"a_cut_name_ends_with_a_word", a_cut_name_ends_with_a_word},
            {"a_post_without_event_is_called_by_its_words", a_post_without_event_is_called_by_its_words},
            {"every_long_text_is_cut_at_a_word", every_long_text_is_cut_at_a_word},
            {"a_short_name_of_sixty_letters_stays_whole", a_short_name_of_sixty_letters_stays_whole},
            {"a_short_name_stops_at_sixty_letters", a_short_name_stops_at_sixty_letters},
            {"an_event_that_is_gone_or_has_no_name_is_told_apart", an_event_that_is_gone_or_has_no_name_is_told_apart},
            {"only_a_post_that_needs_a_yes_is_to_be_approved", only_a_post_that_needs_a_yes_is_to_be_approved},
            {"a_quote_does_not_end_the_sentence_for_claude", a_quote_does_not_end_the_sentence_for_claude},
            {"a_post_without_event_has_a_short_name_for_claude", a_post_without_event_has_a_short_name_for_claude},
            {"a_title_of_dots_and_dashes_gives_way_to_the_day", a_title_of_dots_and_dashes_gives_way_to_the_day},
            {"a_text_of_marks_alone_gives_way_to_the_day", a_text_of_marks_alone_gives_way_to_the_day},
            {"a_name_for_claude_has_forty_signs", a_name_for_claude_has_forty_signs},
            {"the_day_tells_two_posts_that_begin_the_same_apart", the_day_tells_two_posts_that_begin_the_same_apart},
            {"the_day_tells_two_events_of_one_name_apart", the_day_tells_two_events_of_one_name_apart},
            {"a_post_that_was_not_sent_can_be_sent_again", a_post_that_was_not_sent_can_be_sent_again},
            {"an_old_message_that_is_still_online_is_told", an_old_message_that_is_still_online_is_told},
            {"a_way_the_page_does_not_know_keeps_its_words", a_way_the_page_does_not_know_keeps_its_words},
            {"a_reason_says_more_than_the_state", a_reason_says_more_than_the_state},
            {"no_fact_holds_a_number_a_key_or_an_address", no_fact_holds_a_number_a_key_or_an_address},
            {"what_is_not_known_is_to_be_looked_at", what_is_not_known_is_to_be_looked_at},
            {"a_lost_answer_asks_to_look_and_never_to_post", a_lost_answer_asks_to_look_and_never_to_post},
            {"a_channel_without_a_known_service_stands_alone", a_channel_without_a_known_service_stands_alone},
            {"a_channel_stands_with_its_service", a_channel_stands_with_its_service},
            {"what_nobody_wrote_is_not_known", what_nobody_wrote_is_not_known},
            {"signs_of_the_page_are_not_spoken_of", signs_of_the_page_are_not_spoken_of},
            {"a_strange_sign_is_spoken_of", a_strange_sign_is_spoken_of})
