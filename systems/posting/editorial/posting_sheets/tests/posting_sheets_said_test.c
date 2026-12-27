#include <stdio.h>
#include <string.h>

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { SAID_CHANNEL = 3 };

typedef struct said_show {
    posting_columns_waiting row;
    posting_sheets_source source;
    uint16_t shape;
    uint8_t reserved[6];
} said_show;

static posting_sheets_kit_pair said_pair;
static posting_content_state said_content;
static uint8_t said_event[EDITORIAL_ID_BYTES];
static const uint8_t said_post[EDITORIAL_ID_BYTES] = {7};

static said_show said_of(uint16_t shape, const char *title, const char *text) {
    said_show show = {.shape = shape};
    const core_str_t words = core_str_from_cstr(text);
    show.row.item = (posting_columns_item){.title = core_str_from_cstr(title), .channel = core_str_from_cstr("Main"), .has_item_id = 1u,
                                           .has_post_id = 1u, .state = POSTING_COLUMNS_STATE_NEEDS_YES};
    memcpy(show.row.item.post_id, said_post, sizeof said_post);
    show.row.beginning = words;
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
    posting_columns_show post = {.item = show->row.item, .text = show->source.text};
    switch (show->shape) {
    case POSTING_SHEETS_SHAPE_WAITING: posting_sheets_put_waiting(builder, &show->row); break;
    case POSTING_SHEETS_SHAPE_NOT_SENT: posting_sheets_put_not_sent(builder, &show->row); break;
    case POSTING_SHEETS_SHAPE_PLANNED: posting_sheets_put_planned(builder, &show->row); break;
    default:
        posting_sheets_put_post(builder, &post);
        posting_sheets_put_where(builder, &show->row.item, &show->source);
        posting_sheets_say_row(builder, show->shape, &show->row, &show->source);
        posting_sheets_put_step(builder, &show->row.item, &show->source);
        posting_sheets_put_signs(builder, show->source.text);
        return;
    }
    posting_sheets_say_row(builder, show->shape, &show->row, &show->source);
}

static const rows_table *said_table(uint16_t shape) {
    if (shape == POSTING_SHEETS_SHAPE_WAITING) return &posting_sheets_waiting_table;
    if (shape == POSTING_SHEETS_SHAPE_NOT_SENT) return &posting_sheets_not_sent_table;
    return shape == POSTING_SHEETS_SHAPE_PLANNED ? &posting_sheets_planned_table : &posting_sheets_post_table;
}

static core_str_t said_cell(const said_show *show, uint16_t shape, const char *name) {
    rows_table table = *said_table(show->shape);
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    posting_sheets_kit_write(&said_pair, show, said_fill, said_fill);
    if (!rows_data_open(&data, said_pair.sheet, said_pair.sheet_bytes, said_table(show->shape))) return core_str_from_cstr("not whole");
    table.shape = shape;
    data.table = &table;
    if (!rows_data_next(&data, &place)) return (core_str_t){0};
    return rows_data_text(&data, place, core_str_from_cstr(name), digits);
}

static bool said_is(const said_show *show, uint16_t shape, const char *name, const char *words) {
    const core_str_t cell = said_cell(show, shape, name);
    return cell.len == strlen(words) && (cell.len == 0u || memcmp(cell.ptr, words, cell.len) == 0);
}

static bool said_title(const char *title, const char *text, const char *heading, const char *about) {
    static const uint16_t shapes[] = {POSTING_SHEETS_SHAPE_WAITING, POSTING_SHEETS_SHAPE_PLANNED, POSTING_SHEETS_SHAPE_NOT_SENT, POSTING_SHEETS_SHAPE_POST};
    bool same = true;
    for (uint32_t index = 0u; index < sizeof shapes / sizeof shapes[0]; index++) {
        const said_show show = said_of(shapes[index], title, text);
        same = same && said_is(&show, shapes[index], "heading", heading) && said_is(&show, POSTING_SHEETS_SHAPE_ABOUT, "text", about);
    }
    return same;
}

static core_str_t said_heading(const char *text) {
    const said_show show = said_of(POSTING_SHEETS_SHAPE_PLANNED, "", text);
    return said_cell(&show, POSTING_SHEETS_SHAPE_PLANNED, "heading");
}

static void an_event_gives_its_name(ctest_t *test) {
    said_named("Quiz night");
    CHECK(test, said_title("Quiz night", "Bring two friends.", "Quiz night", "Bring two friends."));
    CHECK(test, said_title("Quiz night", "Quiz night", "Quiz night", ""));
    CHECK(test, said_title("Quiz night", "", "Quiz night", ""));
}

static bool said_name(const char *name, const char *heading) {
    said_named(name);
    return said_title(name, "Text", heading, "Text");
}

static void a_cut_name_ends_with_a_word(ctest_t *test) {
    static const char even[] = "\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434 "
                               "\u0434\u0434\u0434\u0434\u0434";
    static const char odd[] = "\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434 "
                              "\u0434\u0434\u0434\u0434\u0434\u0434";
    CHECK(test, said_name("Slow Music and Long Letters: an evening for everybody wh", "Slow Music and Long Letters: an evening for everybody\u2026"));
    CHECK(test, said_name("Slow Music and Long Letters: an evening for everybody w", "Slow Music and Long Letters: an evening for everybody w"));
    CHECK(test, sizeof even == 54u && said_name(even, even));
    CHECK(test, sizeof odd == 56u && said_name(odd, "\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434"
                                                    "\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u0434\u2026"));
    CHECK(test, said_name("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
                          "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\u2026"));
}

static void a_post_without_event_is_called_by_its_words(ctest_t *test) {
    static const char given[] = "(written by a person)";
    said_without_event();
    CHECK(test, said_title(given, "Garden breakfast\nWith music.", "Garden breakfast", "Without an event"));
    CHECK(test, said_title(given, " \n Garden breakfast", "Garden breakfast", "Without an event"));
    CHECK(test, said_title(given, "Hello!\nWith music.", "Hello! With music.", "Without an event"));
    CHECK(test, said_title(given, "", "Post without an event", ""));
    CHECK(test, said_title(given, "A garden breakfast with music, warm bread, three kinds of jam and a long table under the old trees",
                           "A garden breakfast with music, warm bread, three kinds of jam and a long table under\u2026", "Without an event"));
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
        cell = said_heading(text);
        CHECK_EQ_U64(test, cell.len, (space <= POSTING_SHEETS_TITLE_BYTES - 3u ? space : 30u) + 3u);
        CHECK(test, cell.len > 3u && memcmp(cell.ptr + cell.len - 4u, "a\u2026", 4u) == 0);
    }
    text[30] = 'a';
    text[POSTING_SHEETS_TITLE_BYTES - 3] = '\0';
    CHECK(test, said_title("", text, text, "Without an event"));
    memset(text, 'a', sizeof text - 1u);
    CHECK_EQ_U64(test, said_heading(text).len, POSTING_SHEETS_TITLE_BYTES);
}

static void an_event_that_is_gone_is_said_below(ctest_t *test) {
    said_named("");
    CHECK(test, said_title("(no name)", "Garden breakfast", "Garden breakfast", "(no name)"));
    said_event[0] = 9u;
    CHECK(test, said_title("(event removed)", "Garden breakfast", "Garden breakfast", "(event removed)"));
    CHECK(test, said_title("(event removed)", "", "(event removed)", ""));
}

static bool said_step(const said_show *show, const char *words, const char *hint) {
    return said_is(show, POSTING_SHEETS_SHAPE_FACT, "words", words) && said_is(show, POSTING_SHEETS_SHAPE_MORE, "text", hint);
}

static void only_a_post_that_needs_a_yes_says_how_to_approve(ctest_t *test) {
    said_show show = said_of(POSTING_SHEETS_SHAPE_POST, "Quiz night", "Text");
    said_named("Quiz night");
    for (uint8_t state = POSTING_COLUMNS_STATE_NONE; state <= POSTING_COLUMNS_STATE_COUNT; state++) {
        const bool needs_a_yes = state == POSTING_COLUMNS_STATE_NEEDS_YES || state == POSTING_COLUMNS_STATE_NEEDS_NEW_YES;
        show.row.item.state = state;
        show.row.item.can_approve = 1u;
        CHECK(test, said_step(&show, "Read the text. If it is right, tell Claude: \"Show me the post for Quiz night on Main, I want to approve it.\"", "") ==
                        needs_a_yes);
        show.row.item.can_approve = 0u;
        (void)said_cell(&show, POSTING_SHEETS_SHAPE_FACT, "words");
        CHECK(test, !posting_sheets_kit_holds(said_pair.sheet, said_pair.sheet_bytes, "approve it"));
    }
}

static void a_title_does_not_end_the_sentence(ctest_t *test) {
    said_show show = said_of(POSTING_SHEETS_SHAPE_POST, "The \"Red\" \u201cRoom\u201d \u00abone\u00bb\n\u201etwo\u201f\u2033\uff02", "Text");
    show.row.item.can_approve = 1u;
    show.row.item.channel = core_str_from_cstr("My \"own\"");
    said_named("The Room");
    CHECK(test, said_step(&show, "Read the text. If it is right, tell Claude: \"Show me the post for The 'Red' 'Room' 'one' 'two''' on My 'own',"
                                 " I want to approve it.\"", ""));
}

static bool said_yes(const said_show *show, const char *called) {
    static char wanted[200];
    (void)snprintf(wanted, sizeof wanted, "Read the text. If it is right, tell Claude: \"Show me the post %s, I want to approve it.\"", called);
    return said_step(show, wanted, "");
}

static said_show said_draft(const char *title, const char *text) {
    said_show show = said_of(POSTING_SHEETS_SHAPE_POST, title, text);
    show.row.item.can_approve = 1u;
    return show;
}

static bool said_called(const char *text, const char *called) {
    const said_show show = said_draft("", text);
    said_without_event();
    return said_yes(&show, called);
}

static void a_post_without_event_has_a_short_name_for_claude(ctest_t *test) {
    CHECK(test, said_called("Quiz night: bring two friends and one good guess.", "'Quiz night: bring two friends and one' on Main"));
    CHECK(test, said_called("One good guess.", "'One good guess' on Main") && said_called("And so on. ...", "'And so on' on Main"));
    CHECK(test, said_called("Who comes?", "'Who comes?' on Main") && said_called("Dr. No is here", "'Dr. No is here' on Main"));
    CHECK(test, said_called("The big \"summer\" evening", "'The big summer evening' on Main"));
    CHECK(test, said_called("One, two, three \u2013\nand more", "'One, two, three' on Main") && said_called("One ... two", "'One ... two' on Main"));
}

static void a_title_of_dots_and_dashes_gives_way_to_the_day(ctest_t *test) {
    static const char *const titles[] = {"...", "........", "\u2026", "-", "\u2013 \u2014", "\u2018\u2019", "'", "?!", "\u201a\u2019 \u2022", "\u00b7"};
    static const char *const names[] = {"7", "-A-", "\u0427", "\u2026\u0427", "\U0001f384", "\u20ac"};
    for (size_t index = 0u; index < sizeof titles / sizeof *titles; index++) {
        said_show show = said_draft(titles[index], "Text");
        said_named(titles[index]);
        show.source.start_utc = 1800000000;
        CHECK(test, said_yes(&show, "of Fri 15 Jan on Main"));
    }
    for (size_t index = 0u; index < sizeof names / sizeof *names; index++) {
        said_show show = said_draft(names[index], "Text");
        said_named(names[index]);
        show.source.start_utc = 1800000000;
        CHECK(test, !said_yes(&show, "of Fri 15 Jan on Main"));
    }
}

static void a_title_of_marks_alone_gives_way_to_the_day(ctest_t *test) {
    said_show show = said_draft("", "\"\" \u201c\u201d");
    said_without_event();
    CHECK(test, said_yes(&show, "on Main"));
    show.source.start_utc = 1800000000;
    CHECK(test, said_yes(&show, "of Fri 15 Jan on Main"));
    show = said_draft("\"'\"", "Text");
    said_named("\"'\"");
    show.source.start_utc = 1800000000;
    CHECK(test, said_yes(&show, "of Fri 15 Jan on Main"));
}

static void a_short_name_has_forty_signs(ctest_t *test) {
    CHECK(test, said_called("aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb", "'aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb' on Main"));
    CHECK(test, said_called("aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbbb", "'aaaaaaaaaaaaaaaaaaa' on Main"));
    CHECK(test, said_called("aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb c", "'aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb' on Main"));
    CHECK(test, said_called("aaaaaaaaaabbbbbbbbbbaaaaaaaaaabbbbbbbbbbcc", "'aaaaaaaaaabbbbbbbbbbaaaaaaaaaabbbbbbbbbb' on Main"));
    CHECK(test, said_called("\u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440"
                            " \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440",
                            "'\u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440"
                            " \u0432\u0435\u0447\u0435\u0440 \u0432\u0435\u0447\u0435\u0440' on Main"));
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
    said_show show = said_draft("", "Quiz night: bring two friends and one good guess.");
    said_without_event();
    show.source.start_utc = 1800000000;
    said_neighbour("Quiz night: bring two friends and one cake", SAID_CHANNEL);
    CHECK(test, said_yes(&show, "'Quiz night: bring two friends and one' of Fri 15 Jan on Main"));
    said_neighbour("Quiz night: bring two friends and one cake", SAID_CHANNEL - 1u);
    CHECK(test, said_yes(&show, "'Quiz night: bring two friends and one' on Main"));
    said_neighbour("Quiz night: bring three friends", SAID_CHANNEL);
    CHECK(test, said_yes(&show, "'Quiz night: bring two friends and one' on Main"));
    said_neighbour("Quiz night: bring two friends and one cake", SAID_CHANNEL);
    memcpy(said_content.posts[1].post_id, said_post, sizeof said_post);
    CHECK(test, said_yes(&show, "'Quiz night: bring two friends and one' on Main"));
    said_content.posts[1].post_id[0] = 8u;
    show.source.start_utc = 0;
    CHECK(test, said_yes(&show, "'Quiz night: bring two friends and one' on Main"));
}

static void the_day_tells_two_events_of_one_name_apart(ctest_t *test) {
    said_show show = said_draft("Quiz night", "Text");
    said_named("Quiz night");
    memcpy(said_content.events[0].name, "Quiz night", 10u);
    said_content.events[0].has_core = 1u;
    said_content.events[0].start_utc = 1800000000;
    CHECK(test, said_yes(&show, "for Quiz night on Main"));
    memcpy(&said_content.events[1], &said_content.events[0], sizeof said_content.events[0]);
    said_content.events[1].event_id[0] = 7u;
    CHECK(test, said_yes(&show, "for Quiz night of Fri 15 Jan on Main"));
    said_content.events[1].name[0] = 'q';
    CHECK(test, said_yes(&show, "for Quiz night on Main"));
}

static said_show said_not_sent(uint16_t shape, const char *step) {
    said_show show = said_of(shape, "Quiz night", "Text");
    show.row.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
    show.row.item.step = core_str_from_cstr(step);
    return show;
}

static void a_post_that_was_not_sent_says_the_way_in_plain_words(ctest_t *test) {
    static const char way[] = "To send it after all, tell Claude: \"Send the post for Quiz night on Main after all.\"";
    static const char then[] = "Claude takes it back, shows you the text again and asks for your yes.";
    said_show show;
    said_named("Quiz night");
    show = said_not_sent(POSTING_SHEETS_SHAPE_POST, failed_words_next(&said_content, said_post, EDITORIAL_POST_SCHEDULED_STATE).todo);
    CHECK(test, said_step(&show, way, then));
    show.shape = POSTING_SHEETS_SHAPE_NOT_SENT;
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_NOT_SENT, "way", way) && said_is(&show, POSTING_SHEETS_SHAPE_MORE, "text", then));
    show.source.post_state = EDITORIAL_POST_DRAFT;
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_NOT_SENT, "way",
                        "Look at it with show, then withdraw it, call edit, approve it and schedule it again; or only withdraw it"));
}

static void an_old_message_that_is_still_online_is_told(ctest_t *test) {
    said_show show;
    said_named("Quiz night");
    said_content.posts[0] = (posting_content_post){.used = 1u, .channel = SAID_CHANNEL, .state = EDITORIAL_POST_SCHEDULED_STATE, .is_live = 1u};
    memcpy(said_content.posts[0].post_id, said_post, sizeof said_post);
    said_content.posts[0].event_id[0] = 6u;
    show = said_not_sent(POSTING_SHEETS_SHAPE_NOT_SENT, "correct the text there by hand");
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_NOT_SENT, "way",
                        "To send the new text after all, tell Claude: \""
                        "Send the new text of the post for Quiz night on Main after all.\""));
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_MORE, "text",
                        "The old post is still online. Claude tells you what is possible, shows you the text again and asks for your yes."));
}

static void a_way_the_page_does_not_know_keeps_its_words(ctest_t *test) {
    said_show show = said_not_sent(POSTING_SHEETS_SHAPE_NOT_SENT, "withdraw it, in other words");
    said_named("Quiz night");
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_NOT_SENT, "way", "Withdraw it, in other words"));
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_MORE, "text", "These are words for Claude."));
    show.shape = POSTING_SHEETS_SHAPE_POST;
    CHECK(test, said_step(&show, "Withdraw it, in other words", "These are words for Claude."));
    show.row.item.step = core_str_from_cstr("");
    CHECK(test, said_step(&show, "Ask Claude what to do with this post.", ""));
    show.row.item.step = core_str_from_cstr("chat -1001234567890");
    (void)said_cell(&show, POSTING_SHEETS_SHAPE_FACT, "words");
    CHECK(test, !posting_sheets_kit_holds(said_pair.sheet, said_pair.sheet_bytes, "Ask Claude what to do"));
}

static bool said_reason(uint8_t state, const char *needs, const char *reason) {
    said_show show = said_of(POSTING_SHEETS_SHAPE_WAITING, "Quiz night", "Text");
    show.row.item.state = state;
    show.row.item.needs = core_str_from_cstr(needs);
    return said_is(&show, POSTING_SHEETS_SHAPE_MORE, "text", reason);
}

static void a_reason_says_more_than_the_state(ctest_t *test) {
    said_named("Quiz night");
    CHECK(test, said_reason(POSTING_COLUMNS_STATE_NEEDS_YES, "Needs a look", "") && said_reason(POSTING_COLUMNS_STATE_BY_HAND, "To be posted by hand", ""));
    CHECK(test, said_reason(POSTING_COLUMNS_STATE_NEEDS_YES, "a picture", "A picture"));
    CHECK(test, said_reason(POSTING_COLUMNS_STATE_TEXT_OLD, "The event has changed, the text is old", "The event has changed, the text is old"));
    CHECK(test, said_reason(POSTING_COLUMNS_STATE_TEXT_OLD, "Waits for a yes", "Waits for a yes"));
    CHECK(test, said_reason(POSTING_COLUMNS_STATE_NEEDS_YES, "", "Ask Claude what to do with this post."));
}

static void the_words_of_a_state_are_no_reason_only_where_it_is_shown(ctest_t *test) {
    static const uint8_t speaks[] = {POSTING_COLUMNS_STATE_TEXT_OLD, POSTING_COLUMNS_STATE_WAITS_OTHERS, POSTING_COLUMNS_STATE_NEEDS_HELP,
                                     POSTING_COLUMNS_STATE_SENDING,
                                     POSTING_COLUMNS_STATE_STOPPED, POSTING_COLUMNS_STATE_NO_ADDRESS, POSTING_COLUMNS_STATE_NEEDS_NEW_YES,
                                     POSTING_COLUMNS_STATE_NO_TIME_YET, POSTING_COLUMNS_STATE_HAS_BEGUN, POSTING_COLUMNS_STATE_OUT_OF_DATE,
                                     POSTING_COLUMNS_STATE_WAITS, POSTING_COLUMNS_STATE_SWITCHED_OFF, POSTING_COLUMNS_STATE_GONE,
                                     POSTING_COLUMNS_STATE_TOO_LONG,
                                     POSTING_COLUMNS_STATE_NO_KEY};
    said_named("Quiz night");
    for (uint8_t state = 1u; state <= POSTING_COLUMNS_STATE_COUNT; state++) {
        const char *words = posting_columns_state_waiting(state);
        CHECK(test, words != NULL);
        if (words == NULL) return;
        if (state == POSTING_COLUMNS_STATE_SENDING) words = "It is being sent now. The channel has not answered yet, so it is not known whether it is online.";
        CHECK_EQ_U64(test, said_reason(state, words, memchr(speaks, state, sizeof speaks) != NULL ? words : ""), 1u);
    }
}

static void a_lost_answer_asks_to_look_and_never_to_post(ctest_t *test) {
    static const char look[] = "Not known whether it is online. Look at the channel first.";
    static const char way[] = "Open the channel and look. Then tell Claude: \"The post for Quiz night on Main is online.\" Or: \"It is not online.\"";
    said_show show;
    said_named("Quiz night");
    show = said_of(POSTING_SHEETS_SHAPE_WAITING, "Quiz night", "Text");
    show.row.item.state = POSTING_COLUMNS_STATE_NOT_SURE;
    show.row.item.needs = core_str_from_cstr("the answer is lost");
    show.row.item.step = core_str_from_cstr("look, then resolve");
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_WARNING, "text", look) && said_is(&show, POSTING_SHEETS_SHAPE_MORE, "text", ""));
    show.shape = POSTING_SHEETS_SHAPE_POST;
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_WARNING, "text", look));
    CHECK(test, said_step(&show, way, "Do not post it by hand before that: it would be there twice."));
    show.row.item.step = core_str_from_cstr("type the number again");
    CHECK(test, said_step(&show, "Type the number again", "These are words for Claude."));
    show.row.item.state = POSTING_COLUMNS_STATE_BY_HAND;
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_WARNING, "text", ""));
}

static bool said_where(uint8_t service, const char *channel, const char *where) {
    said_show show = said_of(POSTING_SHEETS_SHAPE_POST, "Quiz night", "Text");
    said_content.channels[SAID_CHANNEL - 1].has_desc = 1u;
    said_content.channels[SAID_CHANNEL - 1].desc.service = service;
    show.row.item.channel = core_str_from_cstr(channel);
    return said_is(&show, POSTING_SHEETS_SHAPE_POST, "where", where);
}

static void a_channel_without_a_known_service_stands_alone(ctest_t *test) {
    said_show show = said_of(POSTING_SHEETS_SHAPE_POST, "Quiz night", "Text");
    said_named("Quiz night");
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_POST, "where", "Main"));
    CHECK(test, said_where(0u, "Main", "Main") && said_where(6u, "Main", "Main") && said_where(1u, "Telegram main", "Telegram main"));
    show.source.channel = 0u;
    CHECK(test, said_is(&show, POSTING_SHEETS_SHAPE_POST, "where", "Main"));
}

static void a_channel_stands_with_its_service(ctest_t *test) {
    said_named("Quiz night");
    CHECK(test, said_where(1u, "Tg main", "Telegram, Tg main") && said_where(2u, "Main", "Viber, Main") && said_where(3u, "Main", "Google, Main"));
    CHECK(test, said_where(4u, "Main", "Facebook, Main") && said_where(5u, "Main", "Instagram, Main"));
}

static bool said_signs(const char *text) {
    const said_show show = said_of(POSTING_SHEETS_SHAPE_POST, "Quiz night", text);
    return said_is(&show, POSTING_SHEETS_SHAPE_UNREAD, "id", "signs");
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

CTEST_SUITE("posting_sheets_said",
            {"a_lost_answer_asks_to_look_and_never_to_post", a_lost_answer_asks_to_look_and_never_to_post},
            {"an_event_gives_its_name", an_event_gives_its_name},
            {"a_cut_name_ends_with_a_word", a_cut_name_ends_with_a_word},
            {"a_post_without_event_is_called_by_its_words", a_post_without_event_is_called_by_its_words},
            {"every_long_text_is_cut_at_a_word", every_long_text_is_cut_at_a_word},
            {"an_event_that_is_gone_is_said_below", an_event_that_is_gone_is_said_below},
            {"only_a_post_that_needs_a_yes_says_how_to_approve", only_a_post_that_needs_a_yes_says_how_to_approve},
            {"a_title_does_not_end_the_sentence", a_title_does_not_end_the_sentence},
            {"a_post_without_event_has_a_short_name_for_claude", a_post_without_event_has_a_short_name_for_claude},
            {"a_title_of_dots_and_dashes_gives_way_to_the_day", a_title_of_dots_and_dashes_gives_way_to_the_day},
            {"a_title_of_marks_alone_gives_way_to_the_day", a_title_of_marks_alone_gives_way_to_the_day},
            {"a_short_name_has_forty_signs", a_short_name_has_forty_signs},
            {"the_day_tells_two_posts_that_begin_the_same_apart", the_day_tells_two_posts_that_begin_the_same_apart},
            {"the_day_tells_two_events_of_one_name_apart", the_day_tells_two_events_of_one_name_apart},
            {"a_post_that_was_not_sent_says_the_way_in_plain_words", a_post_that_was_not_sent_says_the_way_in_plain_words},
            {"an_old_message_that_is_still_online_is_told", an_old_message_that_is_still_online_is_told},
            {"a_way_the_page_does_not_know_keeps_its_words", a_way_the_page_does_not_know_keeps_its_words},
            {"a_reason_says_more_than_the_state", a_reason_says_more_than_the_state},
            {"the_words_of_a_state_are_no_reason_only_where_it_is_shown", the_words_of_a_state_are_no_reason_only_where_it_is_shown},
            {"a_channel_without_a_known_service_stands_alone", a_channel_without_a_known_service_stands_alone},
            {"a_channel_stands_with_its_service", a_channel_stands_with_its_service},
            {"signs_of_the_page_are_not_spoken_of", signs_of_the_page_are_not_spoken_of},
            {"a_strange_sign_is_spoken_of", a_strange_sign_is_spoken_of})
