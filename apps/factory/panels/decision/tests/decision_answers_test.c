#include "apps/factory/panels/decision/tests/decision_kit.h"

#include <string.h>

#include "ctest/ctest.h"

enum { ANS_PROPS = 128, ANS_DATA = 32, ANS_TEXT = 16384 };

static decision_facts ans_facts;
static decision_words ans_room;
static answerbar_decision ans_decision;
static screenasks_book ans_book;
static answerbar_bar ans_bar;
static answerbar_sheet ans_sheet;
static a2ui_view_comp_t ans_comps[ANSWERBAR_COMPONENTS + 8];
static a2ui_view_prop_t ans_props[ANS_PROPS];
static a2ui_view_data_t ans_data[ANS_DATA];
static char ans_text[ANS_TEXT];
static a2ui_view_surface_t ans_surface;
static a2ui_view_scratch_t ans_scratch;

static bool ans_draw_bar(uint64_t now_ms, uint8_t fresh_byte) {
    static const a2ui_view_caps_t caps = {ANSWERBAR_COMPONENTS + 8, ANS_PROPS, ANS_DATA, ANS_TEXT};
    a2ui_view_mem_t mem = {ans_comps, ans_props, ans_data, ans_text};
    answerbar_moment moment = {.person = 7, .now = now_ms};
    memset(&ans_book, 0, sizeof ans_book);
    memset(moment.fresh.bytes, fresh_byte, sizeof moment.fresh.bytes);
    memcpy(moment.newest, ans_facts.change.digest, PANEL_DIGEST_BYTES);
    answerbar_init(&ans_bar, &ans_book);
    if (!decision_answers(&ans_facts, &ans_room, &ans_decision)) return false;
    if (!answerbar_show(&ans_bar, &ans_decision, &moment)) return false;
    if (a2ui_view_init(&ans_surface, &caps, &mem) != A2UI_VIEW_OK) return false;
    ans_sheet.out = &ans_surface;
    ans_sheet.scratch = &ans_scratch;
    return answerbar_draw(&ans_bar, &ans_decision, &ans_sheet) == A2UI_VIEW_OK;
}

static bool ans_data_has(const char *path, const char *needle) {
    for (size_t index = 0; index < ans_surface.data_count; index++) {
        const a2ui_view_data_t *row = &ans_surface.mem.data[index];
        if (!core_str_eq(row->path, core_str_from_cstr(path))) continue;
        return core_str_find(row->json, core_str_from_cstr(needle)) != CORE_NPOS;
    }
    return false;
}

static bool ans_any_data_has(const char *needle) {
    for (size_t index = 0; index < ans_surface.data_count; index++) {
        if (core_str_find(ans_surface.mem.data[index].json, core_str_from_cstr(needle)) != CORE_NPOS) return true;
    }
    return false;
}

static void t_decision_nothing_chosen(ctest_t *test) {
    decision_kit_fill(&ans_facts, PANEL_ENTRY_FAILED);
    CHECK(test, ans_draw_bar(5000, 1));
    CHECK_EQ_U64(test, ans_bar.chosen, 0);
    CHECK(test, ans_data_has("/answerbar/main", "\"ready\":false"));
    CHECK(test, ans_data_has("/answerbar/main", "Choose 1 to 4 first"));
    CHECK(test, ans_data_has("/answerbar/main", "\"shown\":\"\""));
    CHECK(test, !ans_any_data_has("(chosen)"));
    CHECK(test, ans_data_has("/answerbar/silence", "it waits for you."));
}

static void t_decision_silence_without_discard(ctest_t *test) {
    decision_kit_fill(&ans_facts, PANEL_ENTRY_READY);
    ans_facts.can = PANEL_CAN_PUBLISH | PANEL_CAN_SEND_BACK;
    CHECK(test, ans_draw_bar(5000, 3));
    CHECK(test, !answerbar_waits(&ans_decision));
    CHECK(test, core_str_eq(ans_decision.silence, core_str_from_cstr("it waits for you.")));
    CHECK(test, ans_data_has("/answerbar/silence", "it waits for you."));
}

static void t_decision_answer_order_and_rules(ctest_t *test) {
    decision_kit_fill(&ans_facts, PANEL_ENTRY_FAILED);
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK_EQ_U64(test, ans_decision.count, 4);
    CHECK_EQ_U64(test, ans_decision.answers[0].action, DECISION_PUBLISH);
    CHECK_EQ_U64(test, ans_decision.answers[0].kind, ANSWERBAR_YES);
    CHECK_EQ_U64(test, ans_decision.answers[1].action, DECISION_RETRY);
    CHECK_EQ_U64(test, ans_decision.answers[1].kind, ANSWERBAR_YES);
    CHECK_EQ_U64(test, ans_decision.answers[2].action, DECISION_SEND_BACK);
    CHECK_EQ_U64(test, ans_decision.answers[2].kind, ANSWERBAR_BACK);
    CHECK_EQ_U64(test, ans_decision.answers[3].action, DECISION_DISCARD);
    CHECK_EQ_U64(test, ans_decision.answers[3].kind, ANSWERBAR_YES);
    CHECK(test, ans_decision.answers[3].lasts);
    CHECK_EQ_U64(test, ans_decision.about, ANSWERBAR_ABOUT_DELETION);
    CHECK(test, answerbar_waits(&ans_decision));
    CHECK_EQ_U64(test, ans_decision.unchecked, 3);
    CHECK_EQ_U64(test, ans_decision.work, ans_facts.run);
    CHECK_EQ_MEM(test, ans_decision.shown, PANEL_DIGEST_BYTES, ans_facts.change.digest, PANEL_DIGEST_BYTES);
    decision_kit_fill(&ans_facts, PANEL_ENTRY_READY);
    ans_facts.can = PANEL_CAN_PUBLISH | PANEL_CAN_RETRY | PANEL_CAN_SEND_BACK | PANEL_CAN_DISCARD;
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK_EQ_U64(test, ans_decision.count, 3);
    CHECK_EQ_U64(test, ans_decision.answers[1].action, DECISION_SEND_BACK);
}

static void t_decision_what_follows(ctest_t *test) {
    decision_kit_fill(&ans_facts, PANEL_ENTRY_FAILED);
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK_EQ_STR(test, ans_room.publish, "Publishes the patch of run 41 as a pull request.");
    CHECK_EQ_STR(test, ans_room.retry, "Starts a new try of run 41 from scratch, without a note.");
    CHECK_EQ_STR(test, ans_room.send_back, "Starts a new try from the patch of run 41 with your note.");
    CHECK_EQ_STR(test, ans_room.discard, "Discards run 41.");
    ans_facts.can = PANEL_CAN_SEND_BACK;
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK_EQ_U64(test, ans_decision.count, 1);
    CHECK_EQ_U64(test, ans_decision.answers[0].action, DECISION_SEND_BACK);
}

static void t_decision_every_part_in_bar(ctest_t *test) {
    decision_kit_fill(&ans_facts, PANEL_ENTRY_READY);
    ans_facts.change.parts = 0;
    ans_facts.change.opened = 0;
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK_EQ_U64(test, ans_decision.answers[0].action, DECISION_SEND_BACK);
    CHECK(test, decision_kit_draws(&ans_facts, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_open_first", "text"), "\"Open every part of the change first\"");
    ans_facts.change.parts = 3;
    ans_facts.change.opened = 1;
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK_EQ_U64(test, ans_decision.answers[0].action, DECISION_SEND_BACK);
    CHECK(test, decision_kit_draws(&ans_facts, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_open_first", "text"), "\"Open every part of the change first\"");
    ans_facts.change.opened = 3;
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK_EQ_U64(test, ans_decision.answers[0].action, DECISION_PUBLISH);
    CHECK(test, decision_kit_draws(&ans_facts, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_open_first", "text"), "none");
    decision_kit_fill(&ans_facts, PANEL_ENTRY_READY);
    ans_facts.has ^= PANEL_HAS_CHANGE;
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK_EQ_U64(test, ans_decision.answers[0].action, DECISION_SEND_BACK);
    CHECK(test, decision_kit_draws(&ans_facts, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_open_first", "text"), "\"Open every part of the change first\"");
}

static void t_decision_answers_unchecked_and_clock(ctest_t *test) {
    uint32_t first_count;
    decision_kit_fill(&ans_facts, PANEL_ENTRY_READY);
    ans_facts.has ^= PANEL_HAS_POINTS;
    ans_facts.not_checked = 0;
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK(test, ans_decision.unchecked >= 1);
    ans_facts.has |= PANEL_HAS_POINTS;
    ans_facts.not_checked = 2000;
    CHECK(test, ans_draw_bar(5000, 2));
    CHECK_EQ_U64(test, ans_decision.unchecked, ANSWERBAR_COUNT_MAX);
    first_count = ans_decision.count;
    ans_facts.head.now_s += 61;
    CHECK(test, decision_answers(&ans_facts, &ans_room, &ans_decision));
    CHECK_EQ_U64(test, ans_decision.count, first_count);
    CHECK_EQ_U64(test, ans_decision.unchecked, ANSWERBAR_COUNT_MAX);
    ans_facts.can = 0;
    CHECK(test, !decision_answers(&ans_facts, &ans_room, &ans_decision));
    decision_kit_fill(&ans_facts, PANEL_ENTRY_READY);
    memset(ans_facts.change.digest, 0, PANEL_DIGEST_BYTES);
    CHECK(test, !decision_answers(&ans_facts, &ans_room, &ans_decision));
}

static void t_decision_answers_unsound(ctest_t *test) {
    decision_kit_fill(&ans_facts, PANEL_ENTRY_READY);
    CHECK(test, !decision_answers(NULL, &ans_room, &ans_decision));
    CHECK(test, !decision_answers(&ans_facts, NULL, &ans_decision));
    CHECK(test, !decision_answers(&ans_facts, &ans_room, NULL));
    ans_facts.head.scope = PANEL_SCOPE_NOT_SAID;
    CHECK(test, !decision_answers(&ans_facts, &ans_room, &ans_decision));
    decision_kit_fill(&ans_facts, PANEL_ENTRY_STARTED);
    CHECK(test, !decision_answers(&ans_facts, &ans_room, &ans_decision));
    decision_kit_fill(&ans_facts, PANEL_ENTRY_READY);
    ans_facts.change.parts = 2;
    ans_facts.change.opened = 3;
    CHECK(test, !decision_answers(&ans_facts, &ans_room, &ans_decision));
    decision_kit_fill(&ans_facts, PANEL_ENTRY_READY);
    decision_kit_guarded(&ans_facts, 1, 2);
    CHECK(test, !decision_answers(&ans_facts, &ans_room, &ans_decision));
}

CTEST_SUITE("decision_answers",
            {"nothing_chosen", t_decision_nothing_chosen},
            {"silence_without_discard", t_decision_silence_without_discard},
            {"answer_order_and_rules", t_decision_answer_order_and_rules},
            {"what_follows", t_decision_what_follows},
            {"every_part_in_bar", t_decision_every_part_in_bar},
            {"unchecked_and_clock", t_decision_answers_unchecked_and_clock},
            {"unsound", t_decision_answers_unsound})
