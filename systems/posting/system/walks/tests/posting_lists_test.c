#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { LISTS_COUNT = 3, LISTS_ROWS = 40, LISTS_STEPS = 24, LISTS_QUARTER = 6, LISTS_LEAST = 3 };

static const char LISTS_LETTERS[LISTS_STEPS + 1] = "lfxycaewrpLkHmOTSudVIzD1";
static posting_view_scratch lists_scratch;
static unsigned char lists_place[ROWS_TAIL_MAX];
static char lists_digits[ROWS_DIGITS_BYTES];
static char lists_words[256];
static rows_data lists_data;
static rows_place lists_row;
static uint32_t lists_seen;

static const void *lists_state(const char *name) {
    const evplan *plan = &approval_kit_bench()->plan;
    uint32_t bytes = 0;
    return evplan_state(plan, 0, evplan_selector_named(plan, 0, name), &bytes);
}

static posting_view_facts lists_facts(void) {
    return (posting_view_facts){.posts = lists_state("editorial.posts"), .pubs = lists_state("editorial.publications"),
                                .drafting = lists_state("editorial.drafting"), .alerts = lists_state("editorial.posting_alerts"),
                                .marks = lists_state("editorial.pub_marks"), .content = lists_state("posting.content"),
                                .follow = lists_state("editorial.pub_follow"), .rules = lists_state("editorial.rules"),
                                .week_batch = lists_state("editorial.week_batch"), .schedule = lists_state("editorial.schedule"),
                                .messages = lists_state("editorial.posting_view_messages"), .owners = lists_state("editorial.setup_owners"),
                                .now_utc = walk_clock()};
}

static core_str_t lists_cell(const char *name) {
    return rows_data_text(&lists_data, lists_row, core_str_from_cstr(name), lists_digits);
}

static bool lists_find(ctest_t *test, const posting_view_facts *facts, uint8_t list) {
    const posting_view_sheet_ask ask = {.facts = facts, .scratch = &lists_scratch, .rows = LISTS_ROWS, .list = list};
    posting_sheets_page page = {.place = lists_place, .capacity = sizeof lists_place};
    char open[WALK_HEX + 5] = "post:";
    walk_name_post(open + 5);
    CHECK(test, posting_view_collect_list(&ask, &page));
    CHECK(test, rows_data_open(&lists_data, page.place, page.bytes, &posting_sheets_list_table));
    lists_row = (rows_place){0};
    while (rows_data_next(&lists_data, &lists_row)) {
        const core_str_t cell = lists_cell("to_post");
        if (cell.len == strlen(open) && memcmp(cell.ptr, open, cell.len) == 0) return true;
    }
    return false;
}

static const posts_entry *lists_post(const posting_view_facts *facts) {
    char own[WALK_HEX];
    char hex[WALK_HEX];
    walk_name_post(own);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        walk_hex(facts->posts->entries[slot].post_id, hex);
        if (facts->posts->entries[slot].state != 0u && strcmp(own, hex) == 0) return &facts->posts->entries[slot];
    }
    return NULL;
}

static const char *lists_why_out(const posts_entry *entry, const publications_record *rec) {
    if (rec->state == EDITORIAL_PUB_LIVE_STATE) return "online";
    if (rec->state == EDITORIAL_PUB_IN_FLIGHT_STATE) return "being sent";
    return rec->state == EDITORIAL_PUB_DUE_STATE && entry->state == EDITORIAL_POST_APPROVED_STATE ? "a correction on its way" : NULL;
}

static const char *lists_why_none(const posting_view_facts *facts) {
    const posts_entry *entry = lists_post(facts);
    const publications_record *rec = NULL;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (entry == NULL) return "no post";
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE) return "taken back";
    if (walk_clock() >= walk_now()->start_utc) return "the event has begun";
    if (publications_key(entry->post_id, entry->revision, entry->channel, pub_id)) rec = publications_by_id(facts->pubs, pub_id);
    return rec == NULL ? NULL : lists_why_out(entry, rec);
}

static bool lists_planned_is_scheduled(ctest_t *test, const posting_view_facts *facts) {
    const posts_entry *entry = lists_post(facts);
    return !lists_find(test, facts, POSTING_VIEW_LIST_PLANNED) || (entry != NULL && entry->state == EDITORIAL_POST_SCHEDULED_STATE);
}

static void lists_look(ctest_t *test, const char *base, const char *steps) {
    const posting_view_facts facts = lists_facts();
    const char *why = lists_why_none(&facts);
    uint32_t count = 0u;
    for (uint8_t list = 0u; list < LISTS_COUNT; list++) count += lists_find(test, &facts, list) ? 1u : 0u;
    lists_seen += 1u;
    CHECK(test, lists_planned_is_scheduled(test, &facts));
    if (count == 1u || (count == 0u && why != NULL)) return;
    (void)snprintf(lists_words, sizeof lists_words, "%s%s: in %u lists, %s", base, steps, (unsigned)count, why == NULL ? "event ahead" : why);
    CHECK_EQ_STR(test, lists_words, "");
}

static bool lists_step(ctest_t *test, char letter) {
    return letter == '1' ? walk_take_first(test) : walk_act(test, letter);
}

static bool lists_play(ctest_t *test, const char *base, const char *steps) {
    if (!walk_play(test, base)) return false;
    for (const char *step = steps; *step != '\0'; step++) {
        if (!lists_step(test, *step)) return false;
    }
    lists_look(test, base, steps);
    return true;
}

static void lists_after(ctest_t *test, const char *base, uint32_t quarter) {
    char steps[3] = {0};
    lists_seen = 0u;
    for (uint32_t first = quarter * LISTS_QUARTER; first < (quarter + 1u) * LISTS_QUARTER; first++) {
        steps[0] = LISTS_LETTERS[first];
        steps[1] = '\0';
        if (!lists_play(test, base, steps)) continue;
        for (uint32_t second = 0u; second < LISTS_STEPS; second++) {
            steps[1] = LISTS_LETTERS[second];
            (void)lists_play(test, base, steps);
        }
    }
    CHECK(test, lists_seen >= LISTS_LEAST);
}

static void lists_check_cell(ctest_t *test, const char *name, const char *words) {
    const core_str_t cell = lists_cell(name);
    (void)snprintf(lists_words, sizeof lists_words, "%.*s", (int)cell.len, cell.ptr == NULL ? "" : cell.ptr);
    CHECK_EQ_STR(test, lists_words, words);
}

static void lists_check_step(ctest_t *test, const posting_view_facts *facts, const char *words) {
    char hex[WALK_HEX];
    const posting_view_sheet_ask ask = {.facts = facts, .scratch = &lists_scratch, .item = {hex, sizeof hex - 1u}, .rows = 1u};
    posting_sheets_page page = {.place = lists_place, .capacity = sizeof lists_place};
    walk_name_post(hex);
    CHECK(test, posting_view_collect_post(&ask, &page));
    lists_row = (rows_place){0};
    CHECK(test, rows_data_open(&lists_data, page.place, page.bytes, &posting_sheets_whole_table) && rows_data_next(&lists_data, &lists_row));
    lists_check_cell(test, "step", words);
}

static void t_lists_a_person_says_it_is_not_online(ctest_t *test) {
    posting_view_facts facts;
    CHECK(test, lists_play(test, "x", "1"));
    facts = lists_facts();
    CHECK(test, !lists_find(test, &facts, POSTING_VIEW_LIST_WAITING) && !lists_find(test, &facts, POSTING_VIEW_LIST_PLANNED));
    CHECK(test, lists_find(test, &facts, POSTING_VIEW_LIST_NOT_SENT));
    lists_check_cell(test, "state", "not_sent");
    lists_check_cell(test, "said", "A person reported that it was not posted");
    lists_check_step(test, &facts, "send_again");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 1\n"));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, "") &&
                    approval_kit_says("ithdraw it, call edit, approve it and schedule it again; or only withdraw it"));
}

static void t_lists_a_planned_correction_is_refused(ctest_t *test) {
    posting_view_facts facts;
    CHECK(test, lists_play(test, "leap", "f"));
    facts = lists_facts();
    CHECK(test, lists_find(test, &facts, POSTING_VIEW_LIST_NOT_SENT));
    lists_check_cell(test, "state", "not_sent");
    lists_check_cell(test, "said", "The channel refused to change it: the old text is still online, unless the message is gone");
    lists_check_step(test, &facts, "send_again_online");
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("orrect the text there by hand, then call resolve with outcome "));
    CHECK(test, approval_kit_says("; or call withdraw to take it down, then edit, approve and schedule it: it goes out as a new post"));
}

static void t_lists_after_a_post_of_an_event_0(ctest_t *test) { lists_after(test, "", 0u); }
static void t_lists_after_a_post_of_an_event_1(ctest_t *test) { lists_after(test, "", 1u); }
static void t_lists_after_a_post_of_an_event_2(ctest_t *test) { lists_after(test, "", 2u); }
static void t_lists_after_a_post_of_an_event_3(ctest_t *test) { lists_after(test, "", 3u); }
static void t_lists_after_a_post_without_event_0(ctest_t *test) { lists_after(test, "n", 0u); }
static void t_lists_after_a_post_without_event_1(ctest_t *test) { lists_after(test, "n", 1u); }
static void t_lists_after_a_post_without_event_2(ctest_t *test) { lists_after(test, "n", 2u); }
static void t_lists_after_a_post_without_event_3(ctest_t *test) { lists_after(test, "n", 3u); }
static void t_lists_after_a_post_by_hand_0(ctest_t *test) { lists_after(test, "h", 0u); }
static void t_lists_after_a_post_by_hand_1(ctest_t *test) { lists_after(test, "h", 1u); }
static void t_lists_after_a_post_by_hand_2(ctest_t *test) { lists_after(test, "h", 2u); }
static void t_lists_after_a_post_by_hand_3(ctest_t *test) { lists_after(test, "h", 3u); }
static void t_lists_after_a_post_for_later_1(ctest_t *test) { lists_after(test, "Z", 1u); }
static void t_lists_after_a_post_for_later_2(ctest_t *test) { lists_after(test, "Z", 2u); }
static void t_lists_after_a_post_for_later_3(ctest_t *test) { lists_after(test, "Z", 3u); }
static void t_lists_after_a_lost_answer_1(ctest_t *test) { lists_after(test, "x", 1u); }
static void t_lists_after_a_lost_answer_2(ctest_t *test) { lists_after(test, "x", 2u); }
static void t_lists_after_a_lost_answer_3(ctest_t *test) { lists_after(test, "x", 3u); }
static void t_lists_after_a_refusal_1(ctest_t *test) { lists_after(test, "f", 1u); }
static void t_lists_after_a_refusal_2(ctest_t *test) { lists_after(test, "f", 2u); }
static void t_lists_after_a_refusal_3(ctest_t *test) { lists_after(test, "f", 3u); }
static void t_lists_after_a_new_text_0(ctest_t *test) { lists_after(test, "le", 0u); }
static void t_lists_after_a_new_text_1(ctest_t *test) { lists_after(test, "le", 1u); }
static void t_lists_after_a_new_text_2(ctest_t *test) { lists_after(test, "le", 2u); }
static void t_lists_after_a_new_text_3(ctest_t *test) { lists_after(test, "le", 3u); }
static void t_lists_after_a_correction_0(ctest_t *test) { lists_after(test, "lea", 0u); }
static void t_lists_after_a_correction_1(ctest_t *test) { lists_after(test, "lea", 1u); }
static void t_lists_after_a_correction_2(ctest_t *test) { lists_after(test, "lea", 2u); }
static void t_lists_after_a_correction_3(ctest_t *test) { lists_after(test, "lea", 3u); }

CTEST_SUITE("posting_lists",
            {"a_person_says_it_is_not_online", t_lists_a_person_says_it_is_not_online},
            {"a_planned_correction_is_refused", t_lists_a_planned_correction_is_refused},
            {"after_a_post_of_an_event_0", t_lists_after_a_post_of_an_event_0}, {"after_a_post_of_an_event_1", t_lists_after_a_post_of_an_event_1},
            {"after_a_post_of_an_event_2", t_lists_after_a_post_of_an_event_2}, {"after_a_post_of_an_event_3", t_lists_after_a_post_of_an_event_3},
            {"after_a_post_without_event_0", t_lists_after_a_post_without_event_0}, {"after_a_post_without_event_1", t_lists_after_a_post_without_event_1},
            {"after_a_post_without_event_2", t_lists_after_a_post_without_event_2}, {"after_a_post_without_event_3", t_lists_after_a_post_without_event_3},
            {"after_a_post_by_hand_0", t_lists_after_a_post_by_hand_0}, {"after_a_post_by_hand_1", t_lists_after_a_post_by_hand_1},
            {"after_a_post_by_hand_2", t_lists_after_a_post_by_hand_2}, {"after_a_post_by_hand_3", t_lists_after_a_post_by_hand_3},
            {"after_a_post_for_later_1", t_lists_after_a_post_for_later_1}, {"after_a_post_for_later_2", t_lists_after_a_post_for_later_2},
            {"after_a_post_for_later_3", t_lists_after_a_post_for_later_3}, {"after_a_lost_answer_1", t_lists_after_a_lost_answer_1},
            {"after_a_lost_answer_2", t_lists_after_a_lost_answer_2}, {"after_a_lost_answer_3", t_lists_after_a_lost_answer_3},
            {"after_a_refusal_1", t_lists_after_a_refusal_1}, {"after_a_refusal_2", t_lists_after_a_refusal_2},
            {"after_a_refusal_3", t_lists_after_a_refusal_3}, {"after_a_new_text_0", t_lists_after_a_new_text_0},
            {"after_a_new_text_1", t_lists_after_a_new_text_1}, {"after_a_new_text_2", t_lists_after_a_new_text_2},
            {"after_a_new_text_3", t_lists_after_a_new_text_3}, {"after_a_correction_0", t_lists_after_a_correction_0},
            {"after_a_correction_1", t_lists_after_a_correction_1}, {"after_a_correction_2", t_lists_after_a_correction_2},
            {"after_a_correction_3", t_lists_after_a_correction_3})
