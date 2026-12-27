#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { NAMED_BOT = 1, NAMED_WORD = 16, NAMED_STORIES = 22, NAMED_LISTS = 2, NAMED_HIDDEN = 4, NAMED_KINDS = 4, NAMED_TEXT = 14, NAMED_OWN = 9, NAMED_ARGS = 128,
       NAMED_BEGUN = APPROVAL_KIT_START + 60,
       NAMED_OVER = APPROVAL_KIT_START + 2 * 86400 };

static const char NAMED_PLACE[] = "the place";
static const uint16_t KINDS[NAMED_KINDS] = {0u, EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_CHAN_CAN_DELETE,
                                            EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE};
static const uint16_t LISTS[NAMED_LISTS] = {POSTING_TOOL_ALERTS, POSTING_TOOL_WAITING};
static const char *const STORIES[NAMED_STORIES] = {"Dm", "Dme", "DH", "DHe", "Dg", "Dge", "sm", "sH", "sHe", "sg", "sge", "sclwcdem",
                                                   "sclwcdeH", "sclwcdge", "sclwbe", "sclwcdbe",
                                                   "scleCb", "scleo", "scleCH", "scleam", "scleag", "scleaclge"};

static void named_go_to(ctest_t *test, int64_t utc) {
    posting_bench *bench = approval_kit_bench();
    ports_wall_time_t now;
    CHECK_EQ_I64(test, simclock_wall_now(&bench->clock, &now), PORTS_WALL_OK);
    CHECK_EQ_I64(test, e2e_tick_kind(bench, EDITORIAL_CLOCK_TICK, (uint32_t)(utc - now.sec)), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(bench, 1), EVSTEP_DONE);
    e2e_drain_editorial(bench, 3);
}

static void named_moves_place(ctest_t *test) {
    approval_kit_move_place(test);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 60), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void named_loses_its_edit(ctest_t *test) {
    const uint16_t kept = posting_bench_content(approval_kit_bench())->channels[NAMED_BOT - 1].desc.flags & EDITORIAL_CHAN_CAN_DELETE;
    const e2e_chan_spec chan = {.channel = NAMED_BOT, .mode = 1, .service = NAMED_BOT, .flags = kept, .image_max = 4, .outcome_class = 2};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE);
}

static void named_event_does(ctest_t *test, char what) {
    if (what == 'm') approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    if (what == 'H') approval_kit_event(test, APPROVAL_KIT_START, NAMED_HIDDEN);
    if (what == 'g') approval_kit_remove_event(test);
    if (what == 'b') named_go_to(test, NAMED_BEGUN);
    if (what == 'o') named_go_to(test, NAMED_OVER);
    if (what == 'p') named_moves_place(test);
    if (what == 'C') named_loses_its_edit(test);
}

static void named_does(ctest_t *test, char what) {
    static const char online[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
    if (what == 'c') approval_kit_run_to_call(test);
    else if (what == 'l') approval_kit_answer(test, online);
    else if (what == 'd') approval_kit_answer(test, "{\"ok\":true,\"result\":true}");
    else if (what == 'w') (void)approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "");
    else if (what == 'e') (void)approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"");
    else if (what == 'a') (void)approval_kit_approve(test);
    else named_event_does(test, what);
}

static void named_draft_without_event(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(editorial_draft_wanted) + 16];
    editorial_draft_wanted draft = {.event_start_utc = APPROVAL_KIT_START, .revision = 1, .editor = APPROVAL_KIT_PERSON,
                                    .text_bytes = NAMED_TEXT, .channel = NAMED_BOT, .brand = 1, .lang = {'e', 'n'},
                                    .origin = EDITORIAL_ORIGIN_PERSON, .actor = EDITORIAL_ORIGIN_PERSON};
    posting_bench_id(draft.post_id, 0x10u, APPROVAL_KIT_EVENT);
    posting_bench_id(draft.event_id, 0x20u, APPROVAL_KIT_EVENT);
    posting_approval_mark_no_event(draft.event_id);
    memcpy(room, &draft, sizeof draft);
    memcpy(room + sizeof draft, "Come and dance", NAMED_TEXT);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_DRAFT_WANTED, room, sizeof draft + NAMED_TEXT), EVSTEP_DONE);
}

static void named_plan(ctest_t *test, int64_t due_utc) {
    char more[NAMED_WORD * 3];
    CHECK(test, approval_kit_approve(test));
    CHECK(test, (size_t)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)due_utc) < sizeof more);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
}

static void named_reach(ctest_t *test, const char *story, uint16_t kind) {
    approval_kit_open(test, NAMED_BOT, kind);
    if (story[0] == 'D') approval_kit_draft(test, NAMED_BOT);
    else if (story[0] == 'N' || story[0] == 'n') named_draft_without_event(test);
    else approval_kit_schedule(test, NAMED_BOT, POSTING_BENCH_START_UTC + 50);
    if (story[0] == 'n') named_plan(test, POSTING_BENCH_START_UTC + 50);
    for (const char *step = story + 1; *step != '\0'; step++) named_does(test, *step);
}

static bool named_by_text_row(const char *line, char word[NAMED_WORD]) {
    static const char *const HEADS[] = {"alert kind=draft_wait", "alert kind=approval_lost", "post "};
    const char *action = strstr(line, " action=");
    size_t length;
    bool is_text = false;
    for (size_t head = 0; head < sizeof HEADS / sizeof HEADS[0]; head++) is_text = is_text || strncmp(line, HEADS[head], strlen(HEADS[head])) == 0;
    if (!is_text || action == NULL || action > line + strcspn(line, "\n")) return false;
    action += strlen(" action=");
    length = strcspn(action, " \n");
    if (length >= NAMED_WORD) return false;
    memcpy(word, action, length);
    word[length] = '\0';
    return true;
}

static void named_in(ctest_t *test, uint16_t list, char word[NAMED_WORD]) {
    word[0] = '\0';
    CHECK(test, approval_kit_tool(test, list, "{}"));
    for (const char *line = approval_kit_reply(); line != NULL; line = strchr(line, '\n')) {
        if (*line == '\n') line++;
        if (named_by_text_row(line, word)) return;
    }
}

static bool named_take(ctest_t *test, const char *word) {
    if (strcmp(word, "approve") == 0) return approval_kit_approve(test);
    if (strcmp(word, "withdraw") == 0) return approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "");
    if (strcmp(word, "edit") == 0) return approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Third text\"");
    if (strcmp(word, "schedule") == 0) return approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    if (strcmp(word, "reject") == 0) return approval_kit_post_tool(test, POSTING_TOOL_REJECT, "");
    if (strcmp(word, "resolve") == 0) return approval_kit_deleted_by_hand(test);
    return strcmp(word, "show") == 0 && approval_kit_post_tool(test, POSTING_TOOL_SHOW, "");
}

static bool named_is_online(void) {
    const posting_content_state *content = posting_bench_content(approval_kit_bench());
    for (uint32_t index = 0; index < POSTING_CONTENT_POSTS_CAP; index++) {
        if (content->posts[index].used != 0 && (content->posts[index].is_live != 0 || content->posts[index].older_live != 0)) {
            return content->posts[index].older_live != POSTING_CONTENT_LIVE_LEAVING;
        }
    }
    return false;
}

static void named_warns(ctest_t *test, const char *story) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK_EQ_STR(test, named_is_online() == approval_kit_says("takes back") ? "" : story, "");
}

static void named_steps_work(ctest_t *test, const char *story, uint16_t kind) {
    char words[NAMED_LISTS][NAMED_WORD];
    named_reach(test, story, kind);
    for (uint32_t list = 0; list < NAMED_LISTS; list++) named_in(test, LISTS[list], words[list]);
    if (words[0][0] != '\0' && words[1][0] != '\0') CHECK_EQ_STR(test, words[0], words[1]);
    for (uint32_t list = 0; list < NAMED_LISTS; list++) {
        if (words[list][0] == '\0') continue;
        named_reach(test, story, kind);
        if (list == 0u && strcmp(words[list], "withdraw") == 0) named_warns(test, story);
        CHECK_EQ_STR(test, named_take(test, words[list]) ? "" : story, "");
    }
}

static void named_all(ctest_t *test, uint32_t kind) {
    for (uint32_t story = 0; story < NAMED_STORIES; story++) named_steps_work(test, STORIES[story], KINDS[kind]);
}

static void t_named_steps_work_on_a_channel_that_only_sends(ctest_t *test) { named_all(test, 0u); }
static void t_named_steps_work_on_a_channel_that_can_edit(ctest_t *test) { named_all(test, 1u); }
static void t_named_steps_work_on_a_channel_that_can_delete(ctest_t *test) { named_all(test, 2u); }
static void t_named_steps_work_on_a_channel_that_can_do_both(ctest_t *test) { named_all(test, 3u); }

static void t_named_approve_refuses_what_can_never_go_out(ctest_t *test) {
    for (uint32_t kind = 0; kind < NAMED_KINDS; kind++) {
        const bool can_edit = KINDS[kind] == EDITORIAL_CHAN_CAN_EDIT;
        const bool can_delete = (KINDS[kind] & EDITORIAL_CHAN_CAN_DELETE) != 0;
        named_reach(test, "sclwbe", KINDS[kind]);
        CHECK_EQ_U64(test, approval_kit_approve(test), can_edit);
        CHECK_EQ_U64(test, approval_kit_says("nothing can go out for it any more. Call withdraw to close this post."), can_delete);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    }
}

static void t_named_approve_still_corrects_what_is_online(ctest_t *test) {
    static const char *const LIVE[] = {"scleb", "sclHe"};
    for (uint32_t story = 0; story < 2u; story++) {
        named_reach(test, LIVE[story], KINDS[3]);
        CHECK(test, approval_kit_approve(test));
        named_reach(test, LIVE[story], KINDS[2]);
        CHECK(test, !approval_kit_approve(test));
    }
    named_reach(test, "scleCH", KINDS[3]);
    CHECK(test, !approval_kit_approve(test) && approval_kit_says("the event is not published in the calendar"));
    named_reach(test, "sclwHe", KINDS[0]);
    CHECK(test, !approval_kit_approve(test) && approval_kit_says("the event is not published in the calendar. Publish it there first."));
}

static void t_named_hidden_event_of_a_live_post_is_said(ctest_t *test) {
    static const char SAID[] = "the event is hidden in the calendar, but this post is still online. To take it down, ";
    for (uint32_t kind = 0; kind < NAMED_KINDS; kind++) {
        const bool can_edit = (KINDS[kind] & EDITORIAL_CHAN_CAN_EDIT) != 0;
        named_reach(test, "sclHe", KINDS[kind]);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
        CHECK(test, approval_kit_says(SAID) && !approval_kit_says("Publish it there first"));
        CHECK_EQ_U64(test, approval_kit_says("delete it there by hand, then call withdraw and do what its answer says."),
                     (KINDS[kind] & EDITORIAL_CHAN_CAN_DELETE) == 0);
        CHECK_EQ_U64(test, approval_kit_approve(test), can_edit);
        CHECK_EQ_U64(test, approval_kit_says(SAID), can_edit);
        CHECK_EQ_U64(test, approval_kit_says("delete it there by hand, then call withdraw and do what its answer says"),
                     can_edit && (KINDS[kind] & EDITORIAL_CHAN_CAN_DELETE) == 0);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
        CHECK(test, approval_kit_says(SAID));
        named_reach(test, "sclHw", KINDS[kind]);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says(SAID));
    }
}

static bool named_place_answers(ctest_t *test, uint16_t place) {
    if (place == POSTING_TOOL_SHOW) return approval_kit_post_tool(test, place, "");
    return approval_kit_tool(test, place, place == POSTING_TOOL_WHERE ? "{\"event_id\":\"4e4f45564e5400000000000000000029\"}" : "{}");
}

static void named_own_says_its_step(ctest_t *test, const char *story, uint16_t kind) {
    static const char *const ENDED[] = {"has begun", "is over", "nothing to do"};
    static const uint16_t PLACES[] = {POSTING_TOOL_SHOW, POSTING_TOOL_ALERTS, POSTING_TOOL_WAITING, POSTING_TOOL_WAITING_ALL,
                                      POSTING_TOOL_WHERE};
    char word[NAMED_WORD];
    named_reach(test, story, kind);
    named_in(test, POSTING_TOOL_WAITING, word);
    CHECK_EQ_STR(test, word[0] == '\0' ? story : "", "");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("content_hash: "));
    for (size_t place = 0; place < sizeof PLACES / sizeof PLACES[0]; place++) {
        CHECK(test, named_place_answers(test, PLACES[place]));
        for (size_t end = 0; end < sizeof ENDED / sizeof ENDED[0]; end++) CHECK_EQ_STR(test, approval_kit_says(ENDED[end]) ? ENDED[end] : "", "");
    }
}

static void t_named_a_post_without_an_event_has_no_start_that_ends_it(ctest_t *test) {
    static const char *const OWN[NAMED_OWN] = {"Nb", "No", "Nbe", "Noa", "ncbl", "nclwobe", "nclwcdoe", "Nbap", "Noap"};
    for (uint32_t kind = 0; kind < NAMED_KINDS; kind++) {
        for (uint32_t story = 0; story < NAMED_OWN; story++) {
            if (OWN[story][0] == 'N') named_own_says_its_step(test, OWN[story], KINDS[kind]);
            named_steps_work(test, OWN[story], KINDS[kind]);
        }
    }
}

static void t_named_a_post_without_an_event_goes_out_after_its_time(ctest_t *test) {
    static const char *const LATE[] = {"Nb", "No"};
    for (size_t story = 0; story < sizeof LATE / sizeof LATE[0]; story++) {
        named_reach(test, LATE[story], 0u);
        CHECK(test, approval_kit_approve(test));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
    }
}

static void t_named_a_plan_without_an_event_is_only_late_after_the_limit(ctest_t *test) {
    named_reach(test, "N", 0u);
    named_plan(test, APPROVAL_KIT_START - 60);
    named_go_to(test, NAMED_BEGUN);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    named_reach(test, "N", 0u);
    named_plan(test, APPROVAL_KIT_START - 60);
    named_go_to(test, NAMED_OVER);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("it was more than 6 h late"));
    CHECK(test, !approval_kit_says("has begun") && approval_kit_says("action=schedule"));
}

static void t_named_a_correction_without_an_event_goes_out_after_its_time(ctest_t *test) {
    named_reach(test, "ncloea", EDITORIAL_CHAN_CAN_EDIT);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static bool named_settle(ctest_t *test, const char *outcome) {
    const publications_record *sent = publications_at(posting_bench_pubs(approval_kit_bench()), 0);
    char args[NAMED_ARGS];
    size_t used = (size_t)snprintf(args, sizeof args, "{%s\"pub_id\":\"", outcome);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        used += (size_t)snprintf(args + used, sizeof args - used, "%02x", (unsigned)sent->pub_id[index]);
    }
    CHECK(test, (size_t)snprintf(args + used, sizeof args - used, "\"}") == 2u);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void named_loses_the_answer(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .exchanged = 1u, .body = "{\"bad\":true}"};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
}

static void named_sends_again(ctest_t *test, const char *refusal, int64_t utc) {
    named_loses_the_answer(test);
    named_go_to(test, utc);
    CHECK(test, named_settle(test, ""));
    CHECK_EQ_U64(test, approval_kit_says("\"send_again\" when it is not there and shall go out"), refusal == NULL || strcmp(refusal, "6 h") == 0);
    CHECK_EQ_U64(test, named_settle(test, "\"outcome\":\"send_again\","), refusal == NULL);
    if (refusal != NULL) CHECK_EQ_STR(test, approval_kit_says(refusal) ? "" : approval_kit_reply(), "");
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), refusal == NULL ? 2u : 1u);
    CHECK(test, !named_settle(test, "\"outcome\":\"send_again\","));
    named_go_to(test, NAMED_OVER + 3600);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), refusal == NULL ? 2u : 1u);
}

static void t_named_a_lost_post_is_offered_once_more_when_it_may_go(ctest_t *test) {
    named_reach(test, "nc", 0u);
    named_sends_again(test, NULL, NAMED_BEGUN);
    named_reach(test, "Nb", 0u);
    named_plan(test, NAMED_BEGUN + 600);
    named_go_to(test, NAMED_BEGUN + 660);
    named_sends_again(test, NULL, NAMED_BEGUN + 1200);
    named_reach(test, "nc", 0u);
    named_sends_again(test, "6 h", NAMED_OVER);
    named_reach(test, "sc", 0u);
    named_sends_again(test, "already started on", NAMED_BEGUN);
}

static void t_named_a_lost_post_without_an_event_goes_out_again_after_its_time(ctest_t *test) {
    named_reach(test, "nc", EDITORIAL_CHAN_CAN_EDIT);
    named_loses_the_answer(test);
    named_go_to(test, NAMED_BEGUN);
    CHECK(test, named_settle(test, "\"outcome\":\"online\","));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, named_settle(test, "\"outcome\":\"not_online\","));
    CHECK(test, !approval_kit_says("has begun") && approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void named_sent_after_all(ctest_t *test) {
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_named_a_new_destination_after_its_time_asks_for_a_new_approval(ctest_t *test) {
    char word[NAMED_WORD];
    named_reach(test, "Nbap", 0u);
    named_in(test, POSTING_TOOL_WAITING, word);
    CHECK_EQ_STR(test, word, "approve");
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"") && approval_kit_says(NAMED_PLACE));
    named_sent_after_all(test);
}

static void t_named_a_plan_after_its_time_tells_a_new_destination_before_it_is_due(ctest_t *test) {
    char word[NAMED_WORD];
    named_reach(test, "Nb", 0u);
    named_plan(test, NAMED_BEGUN + 7200);
    named_moves_place(test);
    named_in(test, POSTING_TOOL_ALERTS, word);
    CHECK_EQ_STR(test, word, "approve");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("kind=approval_lost") && approval_kit_says(NAMED_PLACE));
    named_go_to(test, NAMED_BEGUN + 7260);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    named_sent_after_all(test);
}

static void t_named_a_sent_post_without_an_event_needs_nobody_for_a_new_address(ctest_t *test) {
    static const char *const SENT[] = {"ncl", "nclo"};
    for (size_t story = 0; story < sizeof SENT / sizeof SENT[0]; story++) {
        named_reach(test, SENT[story], KINDS[3]);
        approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
        named_moves_place(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    }
}

static void named_lists_name_reject(ctest_t *test, bool has_to) {
    char word[NAMED_WORD];
    for (uint32_t list = 0; list < NAMED_LISTS; list++) {
        named_in(test, LISTS[list], word);
        if (has_to || word[0] != '\0') CHECK_EQ_STR(test, word, "reject");
    }
}

static void named_reject_keeps_the_live_post(ctest_t *test) {
    char word[NAMED_WORD];
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ""));
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_calls() == 1u && named_is_online());
    named_in(test, POSTING_TOOL_WAITING, word);
    CHECK_EQ_STR(test, word, "");
}

static void t_named_a_live_post_stays_when_its_new_text_can_not_go_out(ctest_t *test) {
    for (uint32_t kind = 1; kind < NAMED_KINDS; kind += 2u) {
        named_reach(test, "scleCb", KINDS[kind]);
        named_lists_name_reject(test, true);
        CHECK(test, !approval_kit_approve(test) && approval_kit_says("Call reject to close the new text"));
        CHECK(test, !approval_kit_says("withdraw"));
        named_reject_keeps_the_live_post(test);
        named_reach(test, "scleo", KINDS[kind]);
        named_lists_name_reject(test, false);
        named_reject_keeps_the_live_post(test);
    }
}

static void t_named_an_alert_takes_down_no_live_post_that_may_be_right(ctest_t *test) {
    static const char *const LATE[] = {"scleaCb", "scleaCo", "scleCab"};
    for (size_t story = 0; story < sizeof LATE / sizeof LATE[0]; story++) {
        for (uint32_t kind = 1; kind < NAMED_KINDS; kind += 2u) {
            named_reach(test, LATE[story], KINDS[kind]);
            CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
            CHECK(test, !approval_kit_says("action=withdraw"));
        }
    }
}

CTEST_SUITE("posting_named_step",
            {"a_lost_post_is_offered_once_more_when_it_may_go", t_named_a_lost_post_is_offered_once_more_when_it_may_go},
            {"an_alert_takes_down_no_live_post_that_may_be_right", t_named_an_alert_takes_down_no_live_post_that_may_be_right},
            {"a_live_post_stays_when_its_new_text_can_not_go_out", t_named_a_live_post_stays_when_its_new_text_can_not_go_out},
            {"a_new_destination_after_its_time_asks_for_a_new_approval", t_named_a_new_destination_after_its_time_asks_for_a_new_approval},
            {"a_plan_after_its_time_tells_a_new_destination_before_it_is_due",
             t_named_a_plan_after_its_time_tells_a_new_destination_before_it_is_due},
            {"a_sent_post_without_an_event_needs_nobody_for_a_new_address",
             t_named_a_sent_post_without_an_event_needs_nobody_for_a_new_address},
            {"a_lost_post_without_an_event_goes_out_again_after_its_time",
             t_named_a_lost_post_without_an_event_goes_out_again_after_its_time},
            {"a_post_without_an_event_has_no_start_that_ends_it", t_named_a_post_without_an_event_has_no_start_that_ends_it},
            {"a_post_without_an_event_goes_out_after_its_time", t_named_a_post_without_an_event_goes_out_after_its_time},
            {"a_plan_without_an_event_is_only_late_after_the_limit", t_named_a_plan_without_an_event_is_only_late_after_the_limit},
            {"a_correction_without_an_event_goes_out_after_its_time", t_named_a_correction_without_an_event_goes_out_after_its_time},
            {"hidden_event_of_a_live_post_is_said", t_named_hidden_event_of_a_live_post_is_said},
            {"works_on_a_channel_that_only_sends", t_named_steps_work_on_a_channel_that_only_sends},
            {"works_on_a_channel_that_can_edit", t_named_steps_work_on_a_channel_that_can_edit},
            {"works_on_a_channel_that_can_delete", t_named_steps_work_on_a_channel_that_can_delete},
            {"works_on_a_channel_that_can_do_both", t_named_steps_work_on_a_channel_that_can_do_both},
            {"approve_refuses_what_can_never_go_out", t_named_approve_refuses_what_can_never_go_out},
            {"approve_still_corrects_what_is_online", t_named_approve_still_corrects_what_is_online})
