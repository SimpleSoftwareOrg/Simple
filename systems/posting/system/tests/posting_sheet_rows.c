#include "systems/posting/system/tests/posting_sheet_rows.h"

#include <stdio.h>

#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/tests/posting_sheet_kit.h"

enum { ROWS_BOT = 1, ROWS_DAY_S = 86400, ROWS_DAYS = 9, ROWS_LAST_S = 100, ROWS_SOON_S = 600, ROWS_ROUNDS = 3, ROWS_TAIL = 256, ROWS_OTHER_PERSON = 33,
       ROWS_LATE_HOUR = 18, ROWS_LENGTH_S = 7200 };

static const char ROWS_LIVE[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char ROWS_OTHER_LIVE[] = "{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char ROWS_REVOKED[] = "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}";
static const char ROWS_BAD[] = "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message can't be edited\"}";
static const char ROWS_GONE[] = "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message to edit not found\"}";

typedef struct rows_fact {
    const void *head;
    uint32_t bytes;
    uint16_t kind;
    bool is_foreign;
} rows_fact;

const char *sheet_rows_live_answer(void) {
    return ROWS_LIVE;
}

static void rows_step(ctest_t *test, uint16_t kind, const void *event, uint32_t bytes) {
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), kind, event, bytes));
}

static void rows_step_text(ctest_t *test, const rows_fact *fact, const char *text) {
    static _Alignas(8) unsigned char room[ROWS_TAIL];
    const uint32_t bytes = fact->bytes + posting_kit_u32(strlen(text));
    posting_kit_true(test, bytes <= sizeof room, __LINE__);
    memcpy(room, fact->head, fact->bytes);
    memcpy(room + fact->bytes, text, strlen(text));
    if (fact->is_foreign) sheet_kit_done(test, posting_bench_routed(approval_kit_bench(), fact->kind, room, bytes));
    else rows_step(test, fact->kind, room, bytes);
}

static void rows_settle(ctest_t *test) {
    for (uint32_t round = 0; round < ROWS_ROUNDS; round++) approval_kit_run_to_call(test);
}

static void rows_answer(ctest_t *test, uint16_t status, const char *body) {
    const e2e_answer_spec answer = {.status = status, .exchanged = 1, .body = body};
    sheet_kit_done(test, e2e_answer_latest_go(approval_kit_bench(), &answer));
    rows_settle(test);
}

static e2e_post_spec rows_other(void) {
    return (e2e_post_spec){.num = SHEET_ROWS_OTHER, .channel = ROWS_BOT, .mode = 1, .text = "Another evening",
                           .event_after_s = SHEET_ROWS_START - POSTING_BENCH_START_UTC};
}

static bool rows_other_tool(ctest_t *test, uint16_t tool, const char *more) {
    static char args[ROWS_TAIL];
    (void)snprintf(args, sizeof args, "{\"post_id\":\"1000000000000000000000000000002a\"%s}", more);
    return approval_kit_tool(test, tool, args);
}

void sheet_rows_other_draft(ctest_t *test) {
    const e2e_post_spec other = rows_other();
    calendar_event_set event = {.start_utc = SHEET_ROWS_START, .end_utc = SHEET_ROWS_START + ROWS_LENGTH_S, .brand = 1, .status = 1};
    posting_bench_id(event.event_id, 0x20u, SHEET_ROWS_OTHER);
    sheet_kit_done(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event));
    approval_kit_slug_of(test, SHEET_ROWS_OTHER, "other-evening");
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &other));
}

static void rows_other_approved(ctest_t *test) {
    static const char label[] = "content_hash: ";
    char more[ROWS_TAIL];
    const char *found;
    sheet_rows_other_draft(test);
    posting_kit_true(test, rows_other_tool(test, POSTING_TOOL_SHOW, ""), __LINE__);
    found = strstr(approval_kit_reply(), label);
    posting_kit_true(test, found != NULL, __LINE__);
    if (found == NULL) return;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(label));
    posting_kit_true(test, rows_other_tool(test, POSTING_TOOL_APPROVE, more), __LINE__);
}

static void rows_other_planned(ctest_t *test) {
    char more[ROWS_TAIL];
    rows_other_approved(test);
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)SHEET_ROWS_START - ROWS_LAST_S);
    posting_kit_true(test, rows_other_tool(test, POSTING_TOOL_SCHEDULE, more), __LINE__);
}

static void rows_other_withdrawn(ctest_t *test) {
    posting_kit_true(test, rows_other_tool(test, POSTING_TOOL_WITHDRAW, ""), __LINE__);
}

static void rows_other_rejected(ctest_t *test) {
    sheet_rows_other_draft(test);
    posting_kit_true(test, rows_other_tool(test, POSTING_TOOL_REJECT, ",\"note\":\"no\""), __LINE__);
}

static void rows_other_stale(ctest_t *test) {
    const posting_bench_call lost = {.num = SHEET_ROWS_OTHER, .rev = 1, .actor = 1, .reason = 1};
    rows_other_planned(test);
    sheet_kit_done(test, posting_bench_stale(approval_kit_bench(), &lost));
}

static void rows_other_goes(ctest_t *test) {
    e2e_post_spec other = rows_other();
    other.num = SHEET_ROWS_THIRD;
    other.due_utc = POSTING_BENCH_START_UTC + (int64_t)approval_kit_bench()->tick_at_s + ROWS_SOON_S;
    sheet_kit_done(test, e2e_schedule_to_due(approval_kit_bench(), &other));
    approval_kit_run_to_call(test);
}

static void rows_other_live(ctest_t *test) {
    rows_other_goes(test);
    rows_answer(test, 200, ROWS_OTHER_LIVE);
}

static void rows_other_lost(ctest_t *test) {
    rows_other_goes(test);
    rows_answer(test, 502, "{\"bad\":true}");
}

static void rows_stopped(ctest_t *test) {
    rows_other_goes(test);
    rows_answer(test, 401, ROWS_REVOKED);
}

static void rows_switch_on(ctest_t *test) {
    sheet_kit_done(test, e2e_set_switch(approval_kit_bench(), ROWS_BOT, 1));
}

static void rows_switch_off(ctest_t *test) {
    sheet_kit_done(test, e2e_set_switch(approval_kit_bench(), ROWS_BOT, 0));
}

static e2e_chan_spec rows_plain(void) {
    return (e2e_chan_spec){.mode = 1, .service = ROWS_BOT, .flags = SHEET_KIT_CAN, .image_max = 4};
}

static void rows_channel_plain(ctest_t *test) {
    sheet_kit_set_channel(test, ROWS_BOT, rows_plain());
}

static void rows_channel_off(ctest_t *test) {
    e2e_chan_spec chan = rows_plain();
    chan.is_off = 1;
    sheet_kit_set_channel(test, ROWS_BOT, chan);
}

static void rows_more_pictures(ctest_t *test) {
    e2e_chan_spec chan = rows_plain();
    chan.image_min = 2;
    sheet_kit_set_channel(test, ROWS_BOT, chan);
}

static void rows_no_edits(ctest_t *test) {
    e2e_chan_spec chan = rows_plain();
    chan.flags = EDITORIAL_CHAN_CAN_DELETE;
    sheet_kit_set_channel(test, ROWS_BOT, chan);
}

static void rows_no_deletes(ctest_t *test) {
    e2e_chan_spec chan = rows_plain();
    chan.flags = EDITORIAL_CHAN_CAN_EDIT;
    sheet_kit_set_channel(test, ROWS_BOT, chan);
}

static void rows_by_hand(ctest_t *test) {
    sheet_kit_mode(test, ROWS_BOT);
}

static void rows_named(ctest_t *test) {
    sheet_kit_name(test, ROWS_BOT);
}

static void rows_named_only(ctest_t *test) {
    const editorial_channel_set item = {.channel = ROWS_BOT, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 5};
    rows_step_text(test, &(rows_fact){.head = &item, .bytes = sizeof item, .kind = EDITORIAL_CHANNEL_SET}, "Daily");
}

static void rows_chat(ctest_t *test) {
    sheet_kit_chat(test, ROWS_BOT);
}

static void rows_chat_back(ctest_t *test) {
    approval_kit_address(test, APPROVAL_KIT_BASE);
}

static void rows_no_place(ctest_t *test) {
    const editorial_route_ids_set ids = {.channel = ROWS_BOT, .id_count = 1, .kinds = {EDITORIAL_ROUTE_ID_OTHER},
                                        .len_0 = posting_kit_u8(strlen(APPROVAL_KIT_BASE))};
    rows_step_text(test, &(rows_fact){.head = &ids, .bytes = sizeof ids, .kind = EDITORIAL_ROUTE_IDS_SET}, APPROVAL_KIT_BASE);
}

static void rows_bot(ctest_t *test) {
    sheet_kit_bot(test, ROWS_BOT);
}

static void rows_story(ctest_t *test) {
    sheet_kit_story(test, ROWS_BOT);
}

static void rows_language(ctest_t *test) {
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, ROWS_BOT, "de"));
}

static void rows_form(ctest_t *test) {
    const editorial_route_form_set form = {.route_id = SHEET_KIT_ROUTE, .channel = ROWS_BOT, .enabled = 1, .parts = EDITORIAL_FORM_PART_TITLE};
    rows_step(test, EDITORIAL_ROUTE_FORM_SET, &form, sizeof form);
}

static void rows_folder(ctest_t *test) {
    sheet_kit_folder(test, ROWS_BOT);
}

static void rows_prefix(ctest_t *test) {
    sheet_kit_prefix(test, ROWS_BOT);
}

static void rows_picture(ctest_t *test) {
    sheet_kit_picture(test, ROWS_BOT);
}

static void rows_zone(ctest_t *test) {
    sheet_kit_zone(test, ROWS_BOT);
}

static void rows_hour(ctest_t *test) {
    sheet_kit_rhythm(test, ROWS_BOT, ROWS_LATE_HOUR);
}

static void rows_hour_back(ctest_t *test) {
    sheet_kit_rhythm(test, ROWS_BOT, SHEET_ROWS_HOUR);
}

static void rows_quiet(ctest_t *test, uint16_t kind) {
    editorial_rule_quiet_date quiet = {0};
    posting_kit_true(test, rules_day_from_ymd(2027, 1, 15, &quiet.local_day), __LINE__);
    for (const int32_t end = quiet.local_day + ROWS_DAYS; quiet.local_day < end; quiet.local_day++) rows_step(test, kind, &quiet, sizeof quiet);
}

static void rows_quiet_days(ctest_t *test) {
    rows_quiet(test, EDITORIAL_RULE_QUIET_DATE_SET);
}

static void rows_no_quiet_days(ctest_t *test) {
    rows_quiet(test, EDITORIAL_RULE_QUIET_DATE_REMOVED);
}

static void rows_term(ctest_t *test, uint16_t kind) {
    const editorial_rule_term term = {.term_bytes = 4};
    rows_step_text(test, &(rows_fact){.head = &term, .bytes = sizeof term, .kind = kind}, "come");
}

static void rows_word_forbidden(ctest_t *test) {
    rows_term(test, EDITORIAL_RULE_TERM_ADDED);
}

static void rows_word_allowed(ctest_t *test) {
    rows_term(test, EDITORIAL_RULE_TERM_REMOVED);
}

static void rows_own_time(ctest_t *test) {
    editorial_rule_slot_set slot = {.due_utc = SHEET_ROWS_START - ROWS_DAY_S, .channel = ROWS_BOT};
    posting_bench_id(slot.event_id, 0x20u, APPROVAL_KIT_EVENT);
    rows_step(test, EDITORIAL_RULE_SLOT_SET, &slot, sizeof slot);
}

static void rows_no_own_time(ctest_t *test) {
    editorial_rule_slot_removed slot = {.channel = ROWS_BOT};
    posting_bench_id(slot.event_id, 0x20u, APPROVAL_KIT_EVENT);
    rows_step(test, EDITORIAL_RULE_SLOT_REMOVED, &slot, sizeof slot);
}

static void rows_batch_turned(ctest_t *test) {
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    sheet_kit_batch(test, ROWS_BOT, rules_week_batch_enabled(rules, ROWS_BOT) ? 0 : 1);
}

static void rows_starts(ctest_t *test) {
    posting_sheet_kit_start(test, ROWS_BOT);
}

static void rows_ends(ctest_t *test) {
    sheet_kit_end(test, ROWS_BOT);
}

static void rows_brand(ctest_t *test) {
    sheet_kit_brand(test, ROWS_BOT);
}

static void rows_hidden(ctest_t *test) {
    sheet_kit_hidden(test, ROWS_BOT);
}

static void rows_over(ctest_t *test) {
    sheet_kit_over(test, ROWS_BOT);
}

static void rows_event_back(ctest_t *test) {
    sheet_kit_starts_at(test, SHEET_ROWS_START);
}

static void rows_title(ctest_t *test) {
    sheet_kit_title(test, ROWS_BOT);
}

static void rows_title_back(ctest_t *test) {
    approval_kit_name(test, "Winter Show");
}

static void rows_page(ctest_t *test) {
    sheet_kit_slug(test, ROWS_BOT);
}

static void rows_page_back(ctest_t *test) {
    approval_kit_slug(test, "winter-show-01-15");
}

static void rows_event_gone(ctest_t *test) {
    approval_kit_remove_event(test);
}

static void rows_description(ctest_t *test) {
    calendar_event_content_set content = {.description_en_bytes = 12};
    posting_bench_id(content.event_id, 0x20u, APPROVAL_KIT_EVENT);
    rows_step_text(test, &(rows_fact){.head = &content, .bytes = sizeof content, .kind = POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, .is_foreign = true},
                   "A late night");
}

static void rows_tickets(ctest_t *test) {
    calendar_event_tickets_set tickets = {0};
    posting_bench_id(tickets.event_id, 0x20u, APPROVAL_KIT_EVENT);
    sheet_kit_done(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, &tickets, sizeof tickets));
}

static void rows_text(ctest_t *test) {
    sheet_kit_text(test, ROWS_BOT);
}

static void rows_rejected(ctest_t *test) {
    const bool is_draft = approval_kit_post()->state == EDITORIAL_POST_DRAFT;
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ",\"note\":\"no\"") == is_draft, __LINE__);
}

static void rows_withdrawn(ctest_t *test) {
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""), __LINE__);
}

static void rows_withdrawn_alone(ctest_t *test) {
    rows_no_deletes(test);
    rows_withdrawn(test);
}

static void rows_time(ctest_t *test, uint32_t seconds) {
    sheet_kit_done(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, seconds));
    sheet_kit_done(test, e2e_tick_channels(approval_kit_bench(), 1));
}

static void rows_a_day(ctest_t *test) {
    rows_time(test, ROWS_DAY_S);
}

static void rows_four_days(ctest_t *test) {
    rows_time(test, 4 * ROWS_DAY_S);
}

static void rows_week_left(ctest_t *test) {
    rows_other_approved(test);
    rows_four_days(test);
}

static void rows_six_days(ctest_t *test) {
    rows_time(test, 6 * ROWS_DAY_S);
}

static void rows_window(ctest_t *test) {
    const editorial_planning_window_set window = {.days_before = 1};
    rows_step(test, EDITORIAL_PLANNING_WINDOW_SET, &window, sizeof window);
}

static void rows_late_limit(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = 40000};
    rows_step(test, EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit);
}

static void rows_person(ctest_t *test) {
    const editorial_posting_editor_set editor = {.person = ROWS_OTHER_PERSON, .role = 2};
    const editorial_posting_approver_set approver = {.person = ROWS_OTHER_PERSON, .enabled = 1};
    rows_step(test, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor);
    rows_step(test, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver);
}

static void rows_restart(ctest_t *test) {
    approval_kit_restart(test);
}

static void rows_nothing(ctest_t *test) {
    (void)test;
}

static void rows_change_done(ctest_t *test) {
    rows_answer(test, 200, ROWS_LIVE);
}

static void rows_change_refused(ctest_t *test) {
    rows_answer(test, 400, ROWS_BAD);
}

static void rows_change_not_found(ctest_t *test) {
    rows_answer(test, 400, ROWS_GONE);
}

static void rows_first_deleted(ctest_t *test) {
    rows_answer(test, 200, ROWS_LIVE);
    rows_answer(test, 200, "{\"ok\":true,\"result\":true}");
}

static void rows_first_not_deleted(ctest_t *test) {
    rows_answer(test, 200, ROWS_LIVE);
    rows_answer(test, 400, "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message can't be deleted\"}");
}

static void rows_change_lost(ctest_t *test) {
    rows_answer(test, 502, "{\"bad\":true}");
}

const sheet_rows_row SHEET_ROWS_TABLE[] = {
    {.what = "nothing", .make = rows_nothing},
    {.what = "text", .make = rows_text, .ends = SHEET_ROWS_ALL},
    {.what = "rejected", .make = rows_rejected, .ends = SHEET_ROWS_DRAFTS | SHEET_ROWS_ONLINE | SHEET_ROWS_WITHDRAWN},
    {.what = "withdrawn", .make = rows_withdrawn, .ends = SHEET_ROWS_ALL},
    {.what = "withdrawn, without the delete right", .make = rows_withdrawn_alone, .ends = SHEET_ROWS_LIVE, .only = SHEET_ROWS_LIVE},
    {.what = "another draft", .make = sheet_rows_other_draft},
    {.what = "another post approved", .make = rows_other_approved, .undo = rows_other_withdrawn},
    {.what = "another post planned", .make = rows_other_planned, .undo = rows_other_withdrawn},
    {.what = "another post rejected", .make = rows_other_rejected},
    {.what = "another post lost its approval", .make = rows_other_stale},
    {.what = "another post online", .make = rows_other_live, .ends = SHEET_ROWS_SENDING | SHEET_ROWS_TAKING},
    {.what = "another post without an answer", .make = rows_other_lost, .ends = SHEET_ROWS_SENDING | SHEET_ROWS_TAKING},
    {.what = "channel stopped", .make = rows_stopped, .undo = rows_switch_on, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "publishing switched off", .make = rows_switch_off, .undo = rows_switch_on, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "channel switched off", .make = rows_channel_off, .undo = rows_channel_plain, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "by hand", .make = rows_by_hand, .undo = rows_channel_plain, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "more pictures needed", .make = rows_more_pictures, .undo = rows_channel_plain,
     .ends = SHEET_ROWS_TO_GO, .ends_back = SHEET_ROWS_TO_GO},
    {.what = "edit right", .make = rows_no_edits, .undo = rows_channel_plain, .ends = SHEET_ROWS_ONLINE | SHEET_ROWS_DOWN,
     .ends_back = SHEET_ROWS_ONLINE | SHEET_ROWS_DOWN},
    {.what = "delete right", .make = rows_no_deletes, .undo = rows_channel_plain},
    {.what = "name of the channel", .make = rows_named, .undo = rows_channel_plain, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_DRAFTS},
    {.what = "channel set again", .make = rows_named_only, .ends = SHEET_ROWS_ALL},
    {.what = "chat", .make = rows_chat, .undo = rows_chat_back, .ends = SHEET_ROWS_ALL & ~SHEET_ROWS_LOST, .ends_back = SHEET_ROWS_ALL},
    {.what = "no place at all", .make = rows_no_place, .undo = rows_chat_back, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "bot", .make = rows_bot, .ends = SHEET_ROWS_ALL},
    {.what = "story", .make = rows_story, .ends = SHEET_ROWS_ALL},
    {.what = "language of the rule", .make = rows_language},
    {.what = "form of the rule", .make = rows_form},
    {.what = "picture folder", .make = rows_folder, .ends = SHEET_ROWS_ALL},
    {.what = "picture form", .make = rows_prefix, .ends = SHEET_ROWS_LOST},
    {.what = "picture", .make = rows_picture, .ends = SHEET_ROWS_ALL},
    {.what = "time zone", .make = rows_zone, .ends = SHEET_ROWS_ALL},
    {.what = "hour of the week rule", .make = rows_hour, .undo = rows_hour_back, .ends = SHEET_ROWS_TO_GO, .ends_back = SHEET_ROWS_TO_GO},
    {.what = "quiet days", .make = rows_quiet_days, .undo = rows_no_quiet_days, .ends = SHEET_ROWS_TO_GO, .ends_back = SHEET_ROWS_TO_GO},
    {.what = "forbidden word", .make = rows_word_forbidden, .undo = rows_word_allowed, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "own time of the event", .make = rows_own_time, .undo = rows_no_own_time, .ends = SHEET_ROWS_TO_GO, .ends_back = SHEET_ROWS_TO_GO},
    {.what = "week batch", .make = rows_batch_turned, .undo = rows_batch_turned, .ends = SHEET_ROWS_TO_GO, .ends_back = SHEET_ROWS_TO_GO},
    {.what = "start", .make = rows_starts, .undo = rows_event_back, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "end", .make = rows_ends, .undo = rows_event_back, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "brand", .make = rows_brand, .undo = rows_event_back, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "event hidden", .make = rows_hidden, .undo = rows_event_back, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "event over", .make = rows_over, .undo = rows_event_back, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "event removed", .make = rows_event_gone, .ends = SHEET_ROWS_ALL},
    {.what = "title", .make = rows_title, .undo = rows_title_back, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "page of the event", .make = rows_page, .undo = rows_page_back, .ends = SHEET_ROWS_ALL, .ends_back = SHEET_ROWS_ALL},
    {.what = "description", .make = rows_description},
    {.what = "tickets", .make = rows_tickets},
    {.what = "a day later", .make = rows_a_day, .only = SHEET_ROWS_SETTLED},
    {.what = "the week's batch has left", .make = rows_week_left, .ends = SHEET_ROWS_DRAFTS | SHEET_ROWS_AGAIN_SELF, .only = SHEET_ROWS_SETTLED},
    {.what = "four days later", .make = rows_four_days, .ends = SHEET_ROWS_NEW, .day = SHEET_ROWS_SELF | SHEET_ROWS_AGAIN_SELF, .only = SHEET_ROWS_SETTLED},
    {.what = "six days later", .make = rows_six_days, .ends = SHEET_ROWS_SETTLED, .only = SHEET_ROWS_SETTLED},
    {.what = "planning window", .make = rows_window, .ends = SHEET_ROWS_TO_GO},
    {.what = "limit for late posts", .make = rows_late_limit, .ends = SHEET_ROWS_TO_GO},
    {.what = "another person", .make = rows_person},
    {.what = "restart", .make = rows_restart, .ends = SHEET_ROWS_TAKING},
    {.what = "earlier change done", .make = rows_change_done, .ends = SHEET_ROWS_TAKING, .only = SHEET_ROWS_CHANGING | SHEET_ROWS_TAKING},
    {.what = "earlier change refused", .make = rows_change_refused, .ends = SHEET_ROWS_TAKING, .only = SHEET_ROWS_CHANGING | SHEET_ROWS_TAKING},
    {.what = "earlier change without a message", .make = rows_change_not_found, .ends = SHEET_ROWS_TAKING, .only = SHEET_ROWS_CHANGING | SHEET_ROWS_TAKING},
    {.what = "earlier change without an answer", .make = rows_change_lost, .ends = SHEET_ROWS_TAKING, .only = SHEET_ROWS_CHANGING | SHEET_ROWS_TAKING},
    {.what = "first message online after all", .make = rows_change_done, .ends = SHEET_ROWS_SENDING, .only = SHEET_ROWS_SENDING},
    {.what = "first message without an answer", .make = rows_change_lost, .ends = SHEET_ROWS_SENDING, .only = SHEET_ROWS_SENDING},
    {.what = "first message refused", .make = rows_change_refused, .ends = SHEET_ROWS_SENDING, .only = SHEET_ROWS_SENDING},
    {.what = "first message online and deleted", .make = rows_first_deleted, .ends = SHEET_ROWS_SENDING, .only = SHEET_ROWS_SENDING},
    {.what = "first message online and not deleted", .make = rows_first_not_deleted, .ends = SHEET_ROWS_SENDING, .only = SHEET_ROWS_SENDING},
};

const size_t SHEET_ROWS_COUNT = sizeof SHEET_ROWS_TABLE / sizeof SHEET_ROWS_TABLE[0];
