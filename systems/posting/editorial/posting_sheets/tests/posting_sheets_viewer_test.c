#include <string.h>

#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { VIEWER_CHANNEL = 3, VIEWER_PERSON = 5, VIEWER_NOW = 1800000000, VIEWER_LATER_S = 1800, VIEWER_PAUSE_S = 3600,
       VIEWER_MIDNIGHT = 1800050400, VIEWER_START = 1800172800 };

typedef struct viewer_rights {
    uint8_t role;
    uint8_t may_approve;
} viewer_rights;

static const viewer_rights viewer_reader = {POSTING_ROLE_READER, 0u};
static const viewer_rights viewer_reader_approves = {POSTING_ROLE_READER, 1u};
static const viewer_rights viewer_editor = {POSTING_ROLE_EDITOR, 0u};
static const viewer_rights viewer_editor_approves = {POSTING_ROLE_EDITOR, 1u};
static const char viewer_no_yes[] = "Read the text. You may read posts, but not approve them yet."
                                    " To get that right, tell Claude: \"Give me the approver right in posting.\"";
static const char viewer_yes[] = "Read the text. If it is right, tell Claude: \"Show me the post for Quiz night on Main, I want to approve it.\"";
static const char viewer_send[] = "To send it after all, tell Claude: \"Send the post for Quiz night on Main after all.\"";

static posting_sheets_kit_pair viewer_pair;
static posting_content_state viewer_content;
static posting_ask_access viewer_access;
static posting_alerts_state viewer_alerts;
static publications_channel viewer_channels[EDITORIAL_CHANNELS_MAX];
static posting_columns_waiting viewer_row;
static posting_columns_show viewer_post;
static const uint8_t viewer_event[EDITORIAL_ID_BYTES] = {6};
static const uint8_t viewer_number[EDITORIAL_ID_BYTES] = {7};
static const uint8_t viewer_sending = 9;

static bool viewer_is_refused(const void *context, const uint8_t number[EDITORIAL_ID_BYTES]) {
    return number[0] == viewer_number[0] || number[0] == *(const uint8_t *)context;
}

static const posting_sheets_viewer viewer_person = {.access = &viewer_access, .person = VIEWER_PERSON,
                                                    .context = &viewer_sending,
                                                    .is_refused = viewer_is_refused,
                                                    .goes = {.content = &viewer_content,
                                                             .held = {.alerts = &viewer_alerts, .channels = viewer_channels, .now_utc = VIEWER_NOW}}};

static void viewer_open(uint8_t state, const char *step) {
    static const posting_route_ids place = {.present = 1u, .count = 1u, .channel = VIEWER_CHANNEL,
                                            .items = {{.kind = 1u, .len = 14u, .value = "-1001234567890"}}};
    const editorial_post_drafted fact = {.post_id = {7}, .event_id = {6}, .event_start_utc = VIEWER_START, .revision = 1, .text_bytes = 4,
                                         .channel = VIEWER_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    memset(&viewer_content, 0, sizeof viewer_content);
    (void)posting_content_kit_event(&viewer_content, viewer_event, VIEWER_START);
    viewer_content.events[0].has_name = 1u;
    viewer_content.events[0].name_len = 10u;
    memcpy(viewer_content.events[0].name, "Quiz night", 10u);
    viewer_content.channels[VIEWER_CHANNEL - 1u].has_desc = 1u;
    viewer_content.channels[VIEWER_CHANNEL - 1u].desc = (editorial_channel_desc){.mode = EDITORIAL_MODE_API, .service = 1u, .enabled = 1u};
    (void)posting_route_take_ids(&viewer_content.places, &place);
    (void)posting_content_kit_post(&viewer_content, &fact, "Text");
    (void)posting_content_kit_approve(&viewer_content, viewer_number);
    viewer_row = (posting_columns_waiting){.item = {.title = core_str_from_cstr("Quiz night"), .channel = core_str_from_cstr("Main"),
                                                    .step = core_str_from_cstr(step), .leaves_words = core_str_from_cstr("due_utc"),
                                                    .leaves = VIEWER_NOW + VIEWER_LATER_S, .has_item_id = 1u,
                                                    .has_post_id = 1u, .can_approve = 1u, .state = state}};
    memcpy(viewer_row.item.post_id, viewer_number, sizeof viewer_number);
    posting_alerts_init(&viewer_alerts);
    posting_alerts_note_switch(&viewer_alerts, VIEWER_CHANNEL, true);
    viewer_alerts.keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1].state = POSTING_ALERTS_KEY_THERE;
    memset(viewer_channels, 0, sizeof viewer_channels);
    viewer_channels[VIEWER_CHANNEL - 1] = (publications_channel){.channel = VIEWER_CHANNEL, .mode = EDITORIAL_MODE_API, .enabled = 1u, .has_desc = 1u};
}

static posting_sheets_source viewer_source(const posting_sheets_viewer *viewer) {
    return (posting_sheets_source){.viewer = viewer, .content = &viewer_content, .event_id = viewer_event, .text = core_str_from_cstr("Text"),
                                   .base_offset_s = 7200, .channel = VIEWER_CHANNEL, .post_state = EDITORIAL_POST_SCHEDULED_STATE};
}

static void viewer_fill_post(rows *builder, const void *subject) {
    const posting_sheets_source source = viewer_source(subject);
    viewer_post = (posting_columns_show){.item = viewer_row.item, .text = source.text};
    posting_sheets_put_post(builder, &viewer_post);
    posting_sheets_say_row(builder, POSTING_SHEETS_SHAPE_POST, &viewer_row, &source);
    posting_sheets_put_facts(builder, &viewer_post, &source);
    posting_sheets_put_step(builder, &viewer_row.item, &source);
}

static void viewer_fill_planned(rows *builder, const void *subject) {
    const posting_sheets_source source = viewer_source(subject);
    posting_sheets_put_planned(builder, &viewer_row);
    posting_sheets_say_row(builder, POSTING_SHEETS_SHAPE_PLANNED, &viewer_row, &source);
}

static bool viewer_line_is(uint16_t shape, const char *line, const char *column, const char *words) {
    rows_table table = posting_sheets_post_table;
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&data, viewer_pair.sheet, viewer_pair.sheet_bytes, &posting_sheets_post_table)) return false;
    table.shape = shape;
    data.table = &table;
    while (rows_data_next(&data, &place)) {
        if (!core_str_eq(rows_data_text(&data, place, core_str_from_cstr("id"), digits), core_str_from_cstr(line))) continue;
        return core_str_eq(rows_data_text(&data, place, core_str_from_cstr(column), digits), core_str_from_cstr(words));
    }
    return words[0] == '\0';
}

static bool viewer_step(const posting_sheets_viewer *viewer, const char *words, const char *hint) {
    posting_sheets_kit_write(&viewer_pair, viewer, viewer_fill_post, viewer_fill_post);
    return viewer_line_is(POSTING_SHEETS_SHAPE_FACT, "step", "words", words) && viewer_line_is(POSTING_SHEETS_SHAPE_MORE, "hint", "text", hint);
}

static bool viewer_reads(viewer_rights rights, const char *words, const char *hint) {
    viewer_access = (posting_ask_access){.approvers = {{.person = VIEWER_PERSON, .enabled = rights.may_approve, .used = 1u}},
                                         .editors = {{.person = VIEWER_PERSON, .role = rights.role, .used = 1u}},
                                         .approver_count = 1u,
                                         .editor_count = 1u};
    return viewer_step(&viewer_person, words, hint);
}

static void who_may_not_approve_is_told_how_to_get_the_right(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_NEEDS_YES, "");
    CHECK(test, viewer_reads(viewer_reader, viewer_no_yes, "") && viewer_reads(viewer_editor, viewer_no_yes, ""));
    CHECK(test, viewer_reads(viewer_reader_approves, viewer_yes, "") && viewer_reads(viewer_editor_approves, viewer_yes, ""));
    CHECK(test, viewer_step(NULL, viewer_no_yes, ""));
}

static void sending_after_all_names_every_right_that_is_missing(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "");
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, failed_words_next(&viewer_content, viewer_number, EDITORIAL_POST_SCHEDULED_STATE).todo);
    CHECK(test, viewer_reads(viewer_editor_approves, viewer_send, "Claude takes it back, shows you the text again and asks for your yes."));
    CHECK(test, viewer_reads(viewer_editor,
                             "To send it after all you need the approver right in posting. Tell Claude: \"Give me the approver right in posting.\"", ""));
    CHECK(test, viewer_reads(viewer_reader_approves, "To send it after all you need the role of an editor in posting."
                                                     " Tell Claude: \"Give me the role of an editor in posting.\"", ""));
    CHECK(test, viewer_reads(viewer_reader, "To send it after all you need the role of an editor and the approver right in posting."
                                            " Tell Claude: \"Give me the role of an editor and the approver right in posting.\"", ""));
}

static void words_for_claude_name_no_step_that_is_refused(ctest_t *test) {
    static const char lacks[] = "For the next step you need the role of an editor in posting. Tell Claude: \"Give me the role of an editor in posting.\"";
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "withdraw it, in other words");
    CHECK(test, viewer_reads(viewer_reader_approves, lacks, ""));
    CHECK(test, viewer_reads(viewer_editor, "Withdraw it, in other words", "These are words for Claude."));
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "look at the edited text, then (edit)");
    CHECK(test, viewer_reads(viewer_reader_approves, lacks, ""));
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "look at the edited text, no re_edit");
    CHECK(test, viewer_reads(viewer_reader, "Look at the edited text, no re_edit", "These are words for Claude."));
}

static bool viewer_page_holds(const char *words, const char *label) {
    posting_sheets_kit_write(&viewer_pair, &viewer_person, viewer_fill_post, viewer_fill_post);
    return viewer_line_is(POSTING_SHEETS_SHAPE_TIME, "leaves", "label", label) && viewer_line_is(POSTING_SHEETS_SHAPE_FACT, "held", "words", words);
}

static bool viewer_holds(const char *words) {
    const bool is_held = words[0] != '\0';
    viewer_row.item.state = POSTING_COLUMNS_STATE_NONE;
    posting_sheets_kit_write(&viewer_pair, &viewer_person, viewer_fill_planned, viewer_fill_post);
    if (posting_sheets_kit_holds(viewer_pair.sheet, viewer_pair.sheet_bytes, "Does not go out") != is_held) return false;
    if (is_held && !posting_sheets_kit_holds(viewer_pair.sheet, viewer_pair.sheet_bytes, words)) return false;
    viewer_row.item.state = POSTING_COLUMNS_STATE_PLANNED;
    return viewer_page_holds(words, is_held ? "Planned for" : "Goes out");
}

static void a_planned_post_says_what_holds_it(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    CHECK(test, viewer_holds(""));
    posting_alerts_note_switch(&viewer_alerts, VIEWER_CHANNEL, false);
    CHECK(test, viewer_holds("Does not go out: Main is switched off."));
    posting_alerts_note_switch(&viewer_alerts, VIEWER_CHANNEL, true);
    CHECK(test, viewer_holds(""));
    viewer_channels[VIEWER_CHANNEL - 1].enabled = 0u;
    CHECK(test, viewer_holds("Does not go out: Main is disabled."));
    viewer_row.item.channel = core_str_from_cstr("");
    CHECK(test, viewer_holds("Does not go out: the channel is disabled."));
    viewer_row.item.state = POSTING_COLUMNS_STATE_SENDING;
    CHECK(test, viewer_page_holds("It is being sent now. The channel has not answered yet, so it is not known whether it is online.", "Planned for"));
    viewer_row.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
    CHECK(test, viewer_page_holds("", "Was to go out"));
}

static bool viewer_key_is_unknown(void) {
    static const char words[] = "It is not known here whether the key for Main is there.";
    viewer_row.item.state = POSTING_COLUMNS_STATE_NONE;
    posting_sheets_kit_write(&viewer_pair, &viewer_person, viewer_fill_planned, viewer_fill_post);
    if (posting_sheets_kit_holds(viewer_pair.sheet, viewer_pair.sheet_bytes, "oes not go out")) return false;
    if (!posting_sheets_kit_holds(viewer_pair.sheet, viewer_pair.sheet_bytes, words)) return false;
    viewer_row.item.state = POSTING_COLUMNS_STATE_PLANNED;
    return viewer_page_holds(words, "Planned for") && viewer_line_is(POSTING_SHEETS_SHAPE_FACT, "held", "label", "What is not known");
}

static void a_key_nobody_reported_is_not_called_missing(ctest_t *test) {
    uint8_t *state = &viewer_alerts.keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1].state;
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    *state = POSTING_ALERTS_KEY_UNKNOWN;
    CHECK(test, viewer_key_is_unknown());
    *state = POSTING_ALERTS_KEY_MISSING;
    CHECK(test, viewer_holds("Does not go out: the key of Main's bot is missing."));
    *state = POSTING_ALERTS_KEY_THERE;
    CHECK(test, viewer_holds(""));
    viewer_content.channels[VIEWER_CHANNEL - 1u].desc.service = 4u;
    CHECK(test, viewer_key_is_unknown());
}

static bool viewer_goes_otherwise(const char *words) {
    viewer_row.item.state = POSTING_COLUMNS_STATE_NONE;
    posting_sheets_kit_write(&viewer_pair, &viewer_person, viewer_fill_planned, viewer_fill_post);
    if (posting_sheets_kit_holds(viewer_pair.sheet, viewer_pair.sheet_bytes, "Does not go out")) return false;
    if (!posting_sheets_kit_holds(viewer_pair.sheet, viewer_pair.sheet_bytes, words)) return false;
    viewer_row.item.state = POSTING_COLUMNS_STATE_PLANNED;
    return viewer_page_holds(words, "Planned for") && viewer_line_is(POSTING_SHEETS_SHAPE_FACT, "held", "label", "How it goes out");
}

static void a_pause_says_until_when(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    posting_stops_pause(&viewer_alerts.stops, VIEWER_CHANNEL, (int64_t)VIEWER_NOW * 1000000, VIEWER_PAUSE_S);
    CHECK(test, viewer_goes_otherwise("Goes out later than planned: Main asked for a pause until Fri 15 Jan, 11:00."));
    viewer_alerts.missed_limit_s = VIEWER_LATER_S - 1;
    CHECK(test, viewer_holds("Does not go out: Main asked for a pause that ends too late for it."));
    viewer_row.item.leaves = VIEWER_NOW + VIEWER_PAUSE_S;
    CHECK(test, viewer_holds(""));
}

static void a_pause_that_ends_after_midnight_names_the_new_day(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    viewer_row.item.leaves = VIEWER_MIDNIGHT - VIEWER_LATER_S;
    posting_stops_pause(&viewer_alerts.stops, VIEWER_CHANNEL, (int64_t)(VIEWER_MIDNIGHT - VIEWER_LATER_S) * 1000000, VIEWER_PAUSE_S);
    CHECK(test, viewer_goes_otherwise("Goes out later than planned: Main asked for a pause until Sat 16 Jan, 00:30."));
}

static void a_post_for_a_person_is_no_fault(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    viewer_channels[VIEWER_CHANNEL - 1].mode = EDITORIAL_MODE_MANUAL;
    CHECK(test, viewer_goes_otherwise("Goes out by hand: somebody has to post it."));
    viewer_channels[VIEWER_CHANNEL - 1].mode = EDITORIAL_MODE_DESK;
    CHECK(test, viewer_goes_otherwise("Goes out at the desk: somebody has to post it."));
}

static void the_name_of_the_channel_stands_inside_the_reason(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    viewer_content.channels[VIEWER_CHANNEL - 1u].desc.text_max_chars = 3u;
    CHECK(test, viewer_holds("Does not go out: its text is longer than Main takes."));
    viewer_content.channels[VIEWER_CHANNEL - 1u].desc.text_max_chars = 0u;
    viewer_content.posts[0].has_approval = 0u;
    CHECK(test, viewer_holds("Does not go out: it needs a new yes."));
}

static const char viewer_refused[] = "Refused by the channel. Ask Claude what the channel answered.";

static bool viewer_hides(posting_columns_item *item) {
    item->needs = core_str_from_cstr("no");
    posting_sheets_hide_row(item, &viewer_person);
    return core_str_eq(item->needs, core_str_from_cstr(viewer_refused));
}

static void words_of_a_service_never_stand_there(ctest_t *test) {
    posting_columns_item *item = &viewer_row.item;
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "");
    CHECK(test, viewer_hides(item));
    item->needs = (core_str_t){0};
    posting_sheets_hide_row(item, &viewer_person);
    CHECK(test, item->needs.len == 0u);
    item->state = POSTING_COLUMNS_STATE_NEEDS_YES;
    CHECK(test, !viewer_hides(item));
    item->state = POSTING_COLUMNS_STATE_NOT_SENT;
    item->post_id[0] = 8u;
    CHECK(test, !viewer_hides(item));
}

static void viewer_fill_not_sent(rows *builder, const void *subject) {
    const posting_sheets_source source = viewer_source(subject);
    posting_sheets_put_not_sent(builder, &viewer_row);
    posting_sheets_say_row(builder, POSTING_SHEETS_SHAPE_NOT_SENT, &viewer_row, &source);
}

static bool viewer_not_sent_says(uint8_t number, const char *needs, uint32_t reasons) {
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "");
    viewer_row.item.needs = core_str_from_cstr(needs);
    viewer_row.item.post_id[0] = number;
    posting_sheets_hide_row(&viewer_row.item, &viewer_person);
    posting_sheets_kit_write(&viewer_pair, &viewer_person, viewer_fill_not_sent, viewer_fill_not_sent);
    return posting_sheets_kit_count(&viewer_pair, &posting_sheets_not_sent_table, POSTING_SHEETS_SHAPE_REASON) == reasons;
}

static void posts_not_sent_say_why_in_no_words_of_a_service(ctest_t *test) {
    CHECK(test, viewer_not_sent_says(viewer_number[0], "Bad Request: these are words of the service", 1u));
    CHECK(test, posting_sheets_kit_holds(viewer_pair.sheet, viewer_pair.sheet_bytes, viewer_refused));
    CHECK(test, !posting_sheets_kit_holds(viewer_pair.sheet, viewer_pair.sheet_bytes, "words of the service"));
    CHECK(test, viewer_not_sent_says(8u, "The picture is missing", 1u));
    CHECK(test, viewer_not_sent_says(8u, posting_columns_state_waiting(POSTING_COLUMNS_STATE_NOT_SENT), 0u));
}

static void every_place_of_the_page_hides_the_answer(ctest_t *test) {
    static posting_page_show_work work;
    const posting_page_fill_plan plan = {.places_fit = 2u, .notes_fit = 2u};
    const core_str_t answer = core_str_from_cstr("Failed, no");
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "");
    viewer_row.item.needs = answer;
    work.show = (posting_columns_show){.item = viewer_row.item, .state_says = answer, .text = answer};
    for (uint32_t index = 0u; index < 3u; index++) work.places[index] = (posting_columns_place){.has_item_id = 1u, .item_id = {9}, .says = answer};
    work.places[1].item_id[0] = 8u;
    work.notes[0] = (posting_columns_note){.note_id = core_str_from_cstr("not_sent"), .text = answer};
    work.notes[1] = (posting_columns_note){.note_id = core_str_from_cstr("online"), .text = answer};
    posting_sheets_hide_post(&work, &plan, &viewer_person);
    CHECK(test, core_str_eq(work.show.item.needs, core_str_from_cstr(viewer_refused)) && core_str_eq(work.show.state_says, work.show.item.needs));
    CHECK(test, core_str_eq(work.places[0].says, work.show.item.needs) && core_str_eq(work.notes[0].text, work.show.item.needs));
    CHECK(test, core_str_eq(work.show.text, answer) && core_str_eq(work.places[1].says, answer) && core_str_eq(work.places[2].says, answer));
    CHECK(test, core_str_eq(work.notes[1].text, answer));
}

static void viewer_fill_first(rows *builder, const void *subject) {
    posting_sheets_put_post(builder, &viewer_post);
    posting_sheets_put_first(builder, subject);
}

static bool viewer_first(const char *name, const char *text, const char *label, const char *words) {
    const posting_columns_note note = {.note_id = core_str_from_cstr(name), .text = core_str_from_cstr(text)};
    viewer_open(POSTING_COLUMNS_STATE_NEEDS_YES, "");
    viewer_post = (posting_columns_show){.item = viewer_row.item};
    posting_sheets_kit_write(&viewer_pair, &note, viewer_fill_first, viewer_fill_first);
    return posting_sheets_is_said_above(&note, &viewer_post, false) &&
           core_str_eq(posting_sheets_kit_cell(&viewer_pair, POSTING_SHEETS_SHAPE_FACT, 0u, "label"), core_str_from_cstr(label)) &&
           core_str_eq(posting_sheets_kit_cell(&viewer_pair, POSTING_SHEETS_SHAPE_FACT, 0u, "words"), core_str_from_cstr(words));
}

static void what_comes_first_is_told_in_plain_words(ctest_t *test) {
    const posting_columns_note other = {.note_id = core_str_from_cstr("looks"), .text = core_str_from_cstr("look first: no")};
    CHECK(test, viewer_first("settle_first",
                            "settle first: an earlier change of this post has no answer yet; call resolve with pub_id=0123456789abcdef0123456789abcdef",
                            "Settle first", "An earlier change of this post has no answer yet. Tell Claude whether it is online."));
    CHECK(test, viewer_first("look_first", "look first: the channel has rejected the message that is online and does not say", "Look first",
                            "The channel has rejected the message that is online. Open the channel and look, then decide about the new text."));
    CHECK(test, viewer_first("look_first_2", "look first: a later look did not find the message on the channel; call reject", "Look first",
                            "A later look did not find the message of this post on the channel. Open the channel and look, then decide about the new text."));
    posting_sheets_kit_write(&viewer_pair, &other, viewer_fill_first, viewer_fill_first);
    CHECK_EQ_U64(test, posting_sheets_kit_count(&viewer_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_FACT), 0u);
}

CTEST_SUITE("posting_sheets_viewer", {"a_key_nobody_reported_is_not_called_missing", a_key_nobody_reported_is_not_called_missing},
                                     {"who_may_not_approve_is_told_how_to_get_the_right", who_may_not_approve_is_told_how_to_get_the_right},
            {"sending_after_all_names_every_right_that_is_missing", sending_after_all_names_every_right_that_is_missing},
            {"words_for_claude_name_no_step_that_is_refused", words_for_claude_name_no_step_that_is_refused},
            {"posts_not_sent_say_why_in_no_words_of_a_service", posts_not_sent_say_why_in_no_words_of_a_service},
            {"a_planned_post_says_what_holds_it", a_planned_post_says_what_holds_it},
            {"a_pause_says_until_when", a_pause_says_until_when},
            {"a_pause_that_ends_after_midnight_names_the_new_day", a_pause_that_ends_after_midnight_names_the_new_day},
            {"a_post_for_a_person_is_no_fault", a_post_for_a_person_is_no_fault},
            {"the_name_of_the_channel_stands_inside_the_reason", the_name_of_the_channel_stands_inside_the_reason},
            {"words_of_a_service_never_stand_there", words_of_a_service_never_stand_there},
            {"every_place_of_the_page_hides_the_answer", every_place_of_the_page_hides_the_answer},
            {"what_comes_first_is_told_in_plain_words", what_comes_first_is_told_in_plain_words})
