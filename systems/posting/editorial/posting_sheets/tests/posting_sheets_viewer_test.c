#include <string.h>

#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { VIEWER_CHANNEL = 3, VIEWER_PERSON = 5, VIEWER_NOW = 1800000000, VIEWER_LATER_S = 1800, VIEWER_PAUSE_S = 3600,
       VIEWER_START = 1800172800 };

typedef struct viewer_rights {
    uint8_t role;
    uint8_t may_approve;
} viewer_rights;

static const viewer_rights viewer_reader = {POSTING_ROLE_READER, 0u};
static const viewer_rights viewer_reader_approves = {POSTING_ROLE_READER, 1u};
static const viewer_rights viewer_editor = {POSTING_ROLE_EDITOR, 0u};
static const viewer_rights viewer_editor_approves = {POSTING_ROLE_EDITOR, 1u};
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

static void viewer_fill_row(rows *builder, const void *subject) {
    const posting_sheets_source source = viewer_source(subject);
    const posting_sheets_line line = {.row = &viewer_row, .source = &source};
    viewer_post = (posting_columns_show){.item = viewer_row.item, .text = source.text};
    posting_sheets_put_row(builder, &line);
    posting_sheets_put_when(builder, &viewer_post, &source);
    posting_sheets_put_next_step(builder, &viewer_row.item, &source);
    posting_sheets_put_call(builder, &viewer_row.item, &source);
}

static bool viewer_is(const char *name, const char *words) {
    const core_str_t cell = posting_sheets_kit_cell(&viewer_pair, POSTING_SHEETS_SHAPE_POST, 0u, name);
    return words == NULL ? cell.ptr == NULL : core_str_eq(cell, core_str_from_cstr(words));
}

static bool viewer_step(const posting_sheets_viewer *viewer, const char *step, const char *lacks) {
    posting_sheets_kit_write(&viewer_pair, viewer, viewer_fill_row, viewer_fill_row);
    return viewer_is("step", step) && viewer_is("lacks", lacks);
}

static bool viewer_reads(viewer_rights rights, const char *step, const char *lacks) {
    viewer_access = (posting_ask_access){.approvers = {{.person = VIEWER_PERSON, .enabled = rights.may_approve, .used = 1u}},
                                         .editors = {{.person = VIEWER_PERSON, .role = rights.role, .used = 1u}},
                                         .approver_count = 1u,
                                         .editor_count = 1u};
    return viewer_step(&viewer_person, step, lacks);
}

static void who_may_not_approve_lacks_the_approver_right(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_NEEDS_YES, "");
    CHECK(test, viewer_reads(viewer_reader, "approve", "approver") && viewer_reads(viewer_editor, "approve", "approver"));
    CHECK(test, viewer_reads(viewer_reader_approves, "approve", "nothing") && viewer_reads(viewer_editor_approves, "approve", "nothing"));
    CHECK(test, viewer_step(NULL, "approve", "both"));
    CHECK(test, viewer_is("call_by", "event") && viewer_is("call_name", "Quiz night") && viewer_is("call_channel", "Main"));
}

static void who_only_looks_is_told_so(ctest_t *test) {
    posting_sheets_viewer viewer = viewer_person;
    viewer_open(POSTING_COLUMNS_STATE_NEEDS_YES, "");
    CHECK(test, viewer_reads(viewer_reader, "approve", "approver"));
    viewer.only_looks = true;
    CHECK(test, viewer_step(&viewer, "approve", "look_only"));
}

static void sending_after_all_names_every_right_that_is_missing(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "");
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, failed_words_next(&viewer_content, viewer_number, EDITORIAL_POST_SCHEDULED_STATE).todo);
    CHECK(test, viewer_reads(viewer_editor_approves, "send_again", "nothing"));
    CHECK(test, viewer_reads(viewer_editor, "send_again", "approver"));
    CHECK(test, viewer_reads(viewer_reader_approves, "send_again", "role"));
    CHECK(test, viewer_reads(viewer_reader, "send_again", "both"));
}

static void words_for_claude_name_no_step_that_is_refused(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "withdraw it, in other words");
    CHECK(test, viewer_reads(viewer_reader_approves, "said", "role") && viewer_is("step_said", NULL));
    CHECK(test, viewer_reads(viewer_editor, "said", "nothing") && viewer_is("step_said", "Withdraw it, in other words"));
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "look at the edited text, then (edit)");
    CHECK(test, viewer_reads(viewer_reader_approves, "said", "role") && viewer_is("step_said", NULL));
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "look at the edited text, no re_edit");
    CHECK(test, viewer_reads(viewer_reader, "said", "nothing") && viewer_is("step_said", "Look at the edited text, no re_edit"));
}

static uint32_t viewer_seen(viewer_rights rights, const char *words, unsigned char *place, size_t bytes) {
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, words);
    if (!viewer_reads(rights, "said", rights.role == viewer_editor.role ? "nothing" : "role") || viewer_pair.sheet_bytes > bytes) return 0u;
    memcpy(place, viewer_pair.sheet, viewer_pair.sheet_bytes);
    return viewer_pair.sheet_bytes;
}

static void who_lacks_the_role_cannot_tell_the_words_of_a_step(ctest_t *test) {
    static const char open[] = "withdraw it, in other words";
    static const char hidden[] = "withdraw it, call 088 123 45 67 89";
    static unsigned char first[sizeof viewer_pair.sheet];
    static unsigned char second[sizeof viewer_pair.sheet];
    const uint32_t bytes = viewer_seen(viewer_reader_approves, open, first, sizeof first);
    CHECK(test, bytes > 0u && viewer_seen(viewer_reader_approves, hidden, second, sizeof second) == bytes && memcmp(first, second, bytes) == 0);
    CHECK(test, viewer_seen(viewer_editor, open, first, sizeof first) > 0u && viewer_is("step_said", "Withdraw it, in other words"));
    CHECK(test, viewer_seen(viewer_editor, hidden, second, sizeof second) > 0u && viewer_is("step_unsaid", "private"));
}

static bool viewer_holds(const char *way_out, const char *leaves) {
    posting_sheets_kit_write(&viewer_pair, &viewer_person, viewer_fill_row, viewer_fill_row);
    return viewer_is("way_out", way_out) && viewer_is("leaves", leaves) && viewer_is("pause_ends_at", NULL);
}

static void a_planned_post_says_what_holds_it(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    CHECK(test, viewer_holds("itself", "goes"));
    posting_alerts_note_switch(&viewer_alerts, VIEWER_CHANNEL, false);
    CHECK(test, viewer_holds("off", "planned"));
    posting_alerts_note_switch(&viewer_alerts, VIEWER_CHANNEL, true);
    CHECK(test, viewer_holds("itself", "goes"));
}

static void a_disabled_channel_holds_a_post_in_every_state(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    viewer_channels[VIEWER_CHANNEL - 1].enabled = 0u;
    CHECK(test, viewer_holds("disabled", "planned") && viewer_is("channel", "Main"));
    viewer_row.item.channel = core_str_from_cstr("");
    CHECK(test, viewer_holds("disabled", "planned") && viewer_is("channel", NULL));
    viewer_row.item.state = POSTING_COLUMNS_STATE_SENDING;
    CHECK(test, viewer_holds("disabled", "planned") && viewer_is("state", "being_sent"));
    viewer_row.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
    CHECK(test, viewer_holds("disabled", "was"));
}

static void a_key_nobody_reported_is_not_called_missing(ctest_t *test) {
    uint8_t *state = &viewer_alerts.keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1].state;
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    *state = POSTING_ALERTS_KEY_UNKNOWN;
    CHECK(test, viewer_holds("unchecked", "planned"));
    *state = POSTING_ALERTS_KEY_MISSING;
    CHECK(test, viewer_holds("no_key", "planned"));
    *state = POSTING_ALERTS_KEY_THERE;
    CHECK(test, viewer_holds("itself", "goes"));
    viewer_content.channels[VIEWER_CHANNEL - 1u].desc.service = 4u;
    CHECK(test, viewer_holds("unchecked", "planned"));
}

static bool viewer_pauses_until(const char *moment) {
    posting_sheets_kit_write(&viewer_pair, &viewer_person, viewer_fill_row, viewer_fill_row);
    return viewer_is("way_out", "later") && viewer_is("pause_ends_at", moment) && viewer_is("leaves", "planned");
}

static void a_pause_says_until_when(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    posting_stops_pause(&viewer_alerts.stops, VIEWER_CHANNEL, (int64_t)VIEWER_NOW * 1000000, VIEWER_PAUSE_S);
    CHECK(test, viewer_pauses_until("1800003600"));
    viewer_alerts.missed_limit_s = VIEWER_LATER_S - 1;
    CHECK(test, viewer_holds("paused", "planned"));
    viewer_row.item.leaves = VIEWER_NOW + VIEWER_PAUSE_S;
    CHECK(test, viewer_holds("itself", "goes"));
}

static void a_post_for_a_person_is_no_fault(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    viewer_channels[VIEWER_CHANNEL - 1].mode = EDITORIAL_MODE_MANUAL;
    CHECK(test, viewer_holds("by_hand", "planned"));
    viewer_channels[VIEWER_CHANNEL - 1].mode = EDITORIAL_MODE_DESK;
    CHECK(test, viewer_holds("desk", "planned"));
}

static void a_text_too_long_or_without_a_yes_is_held(ctest_t *test) {
    viewer_open(POSTING_COLUMNS_STATE_PLANNED, "");
    viewer_content.channels[VIEWER_CHANNEL - 1u].desc.text_max_chars = 3u;
    CHECK(test, viewer_holds("too_long", "planned"));
    viewer_content.channels[VIEWER_CHANNEL - 1u].desc.text_max_chars = 0u;
    viewer_content.posts[0].has_approval = 0u;
    CHECK(test, viewer_holds("no_yes", "planned"));
}

static bool viewer_hides(posting_columns_item *item) {
    item->needs = core_str_from_cstr("no");
    posting_sheets_hide_row(item, &viewer_person);
    return item->needs.ptr == posting_sheets_refused();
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

static bool viewer_not_sent_says(uint8_t number, const char *needs, const char *said, const char *unsaid) {
    viewer_open(POSTING_COLUMNS_STATE_NOT_SENT, "");
    viewer_row.item.needs = core_str_from_cstr(needs);
    viewer_row.item.post_id[0] = number;
    posting_sheets_hide_row(&viewer_row.item, &viewer_person);
    posting_sheets_kit_write(&viewer_pair, &viewer_person, viewer_fill_row, viewer_fill_row);
    return viewer_is("said", said) && viewer_is("unsaid", unsaid);
}

static void posts_not_sent_say_why_in_no_words_of_a_service(ctest_t *test) {
    CHECK(test, viewer_not_sent_says(viewer_number[0], "Bad Request: these are words of the service", NULL, "refused"));
    CHECK(test, !posting_sheets_kit_holds(viewer_pair.sheet, viewer_pair.sheet_bytes, "words of the service"));
    CHECK(test, viewer_not_sent_says(8u, "The picture is missing", "The picture is missing", NULL));
    CHECK(test, viewer_not_sent_says(8u, posting_columns_state_waiting(POSTING_COLUMNS_STATE_NOT_SENT), NULL, "usual"));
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
    CHECK(test, work.show.item.needs.ptr == posting_sheets_refused() && core_str_eq(work.show.state_says, work.show.item.needs));
    CHECK(test, core_str_eq(work.places[0].says, work.show.item.needs) && core_str_eq(work.notes[0].text, work.show.item.needs));
    CHECK(test, core_str_eq(work.show.text, answer) && core_str_eq(work.places[1].says, answer) && core_str_eq(work.places[2].says, answer));
    CHECK(test, core_str_eq(work.notes[1].text, answer));
}

static void viewer_fill_note(rows *builder, const void *subject) {
    static posting_page_show_work work;
    static const posting_page_show_input input;
    posting_page_show_room room = {.work = &work};
    const posting_page_show_source page = {.input = &input, .room = &room};
    static posting_sheets_whole whole;
    whole.page = &page;
    whole.work = &work;
    whole.plan.notes_fit = 1u;
    whole.source = viewer_source(&viewer_person);
    memset(&work.show, 0, sizeof work.show);
    work.show.item = viewer_row.item;
    work.notes[0] = *(const posting_columns_note *)subject;
    posting_sheets_put_whole(builder, &whole);
}

static bool viewer_first(const char *name, const char *text, const char *what) {
    const posting_columns_note note = {.note_id = core_str_from_cstr(name), .text = core_str_from_cstr(text)};
    viewer_open(POSTING_COLUMNS_STATE_NEEDS_YES, "");
    posting_sheets_kit_write(&viewer_pair, &note, viewer_fill_note, viewer_fill_note);
    if (posting_sheets_kit_count(&viewer_pair, POSTING_SHEETS_SHAPE_FIRST) != (what == NULL ? 0u : 1u)) return false;
    if (posting_sheets_kit_count(&viewer_pair, POSTING_SHEETS_SHAPE_NOTE) != (what == NULL ? 1u : 0u)) return false;
    return core_str_eq(posting_sheets_kit_cell(&viewer_pair, POSTING_SHEETS_SHAPE_FIRST, 0u, "what"), core_str_from_cstr(what == NULL ? "" : what));
}

static void what_comes_first_is_told_apart(ctest_t *test) {
    CHECK(test, viewer_first("settle_first",
                            "settle first: an earlier change of this post has no answer yet; call resolve with pub_id=0123456789abcdef0123456789abcdef",
                            "settle"));
    CHECK(test, viewer_first("look_first", "look first: the channel has rejected the message that is online and does not say", "rejected"));
    CHECK(test, viewer_first("look_first_2", "look first: a later look did not find the message on the channel; call reject", "lost"));
    CHECK(test, viewer_first("looks", "look first: no", NULL));
}

CTEST_SUITE("posting_sheets_viewer",
            {"who_may_not_approve_lacks_the_approver_right", who_may_not_approve_lacks_the_approver_right},
            {"who_only_looks_is_told_so", who_only_looks_is_told_so},
            {"sending_after_all_names_every_right_that_is_missing", sending_after_all_names_every_right_that_is_missing},
            {"who_lacks_the_role_cannot_tell_the_words_of_a_step", who_lacks_the_role_cannot_tell_the_words_of_a_step},
            {"words_for_claude_name_no_step_that_is_refused", words_for_claude_name_no_step_that_is_refused},
            {"a_planned_post_says_what_holds_it", a_planned_post_says_what_holds_it},
            {"a_disabled_channel_holds_a_post_in_every_state", a_disabled_channel_holds_a_post_in_every_state},
            {"a_key_nobody_reported_is_not_called_missing", a_key_nobody_reported_is_not_called_missing},
            {"a_pause_says_until_when", a_pause_says_until_when},
            {"a_post_for_a_person_is_no_fault", a_post_for_a_person_is_no_fault},
            {"a_text_too_long_or_without_a_yes_is_held", a_text_too_long_or_without_a_yes_is_held},
            {"words_of_a_service_never_stand_there", words_of_a_service_never_stand_there},
            {"posts_not_sent_say_why_in_no_words_of_a_service", posts_not_sent_say_why_in_no_words_of_a_service},
            {"every_place_of_the_page_hides_the_answer", every_place_of_the_page_hides_the_answer},
            {"what_comes_first_is_told_apart", what_comes_first_is_told_apart})
