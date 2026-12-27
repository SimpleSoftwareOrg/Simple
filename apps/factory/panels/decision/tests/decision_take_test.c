#include "apps/factory/panels/decision/tests/decision_kit.h"

#include <string.h>

#include "ctest/ctest.h"

static decision_facts take_facts;
static decision_order take_order;
static char take_note[DECISION_NOTE_MOST + 16];

static bool take_model_allowed(const decision_facts *now, const decision_press *press) {
    bool all_open = (now->has & PANEL_HAS_CHANGE) != 0 && now->change.parts > 0 && now->change.opened == now->change.parts;
    if (press->action == DECISION_PUBLISH) return (now->can & PANEL_CAN_PUBLISH) != 0 && all_open;
    if (press->action == DECISION_RETRY) return (now->can & PANEL_CAN_RETRY) != 0 && now->kind == PANEL_ENTRY_FAILED;
    if (press->action == DECISION_DISCARD) return (now->can & PANEL_CAN_DISCARD) != 0;
    return (now->can & PANEL_CAN_SEND_BACK) != 0 && core_str_trim(press->note).len > 0 && press->note.len <= DECISION_NOTE_MOST;
}

static decision_told take_model(const decision_facts *now, const decision_press *press) {
    if (press->run != now->run || memcmp(press->digest, now->change.digest, PANEL_DIGEST_BYTES) != 0) return DECISION_REFUSED;
    if (!take_model_allowed(now, press)) return DECISION_REFUSED;
    if ((press->action == DECISION_PUBLISH || press->action == DECISION_DISCARD) && !press->agreed) return DECISION_OPEN_QUESTION;
    return DECISION_ORDERED;
}

static void t_decision_older_patch(ctest_t *test) {
    static const decision_action actions[] = {DECISION_PUBLISH, DECISION_RETRY, DECISION_SEND_BACK, DECISION_DISCARD};
    for (uint32_t index = 0; index < 4; index++) {
        decision_press press;
        decision_kit_fill(&take_facts, PANEL_ENTRY_FAILED);
        press = decision_kit_press(&take_facts, actions[index], true);
        press.note = core_str_from_cstr("keep going");
        press.digest[8] ^= 1U;
        CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_REFUSED);
        CHECK_EQ_STR(test, take_order.sentence, "There is a newer one. Look at it first.");
        press = decision_kit_press(&take_facts, actions[index], false);
        press.run += 1;
        CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_REFUSED);
        CHECK_EQ_STR(test, take_order.sentence, "There is a newer one. Look at it first.");
    }
}

static void t_decision_every_part_press(ctest_t *test) {
    static const uint16_t parts[] = {0, 3, 3};
    static const uint16_t opened[] = {0, 1, 3};
    static const decision_told expect[] = {DECISION_REFUSED, DECISION_REFUSED, DECISION_ORDERED};
    decision_press press;
    for (uint32_t index = 0; index < 3; index++) {
        decision_kit_fill(&take_facts, PANEL_ENTRY_READY);
        take_facts.change.parts = parts[index];
        take_facts.change.opened = opened[index];
        press = decision_kit_press(&take_facts, DECISION_PUBLISH, true);
        CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), expect[index]);
        if (expect[index] == DECISION_REFUSED) {
            CHECK_EQ_STR(test, take_order.sentence, "Open every part of the change first.");
        }
    }
    decision_kit_fill(&take_facts, PANEL_ENTRY_READY);
    take_facts.has ^= PANEL_HAS_CHANGE;
    press = decision_kit_press(&take_facts, DECISION_PUBLISH, true);
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_REFUSED);
    CHECK_EQ_STR(test, take_order.sentence, "Open every part of the change first.");
}

static void t_decision_asked_once_more(ctest_t *test) {
    static const uint8_t zero_digest[PANEL_DIGEST_BYTES];
    decision_press press;
    decision_kit_fill(&take_facts, PANEL_ENTRY_READY);
    press = decision_kit_press(&take_facts, DECISION_PUBLISH, false);
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_OPEN_QUESTION);
    CHECK_EQ_U64(test, take_order.action, DECISION_ACTION_NONE);
    CHECK_EQ_U64(test, take_order.run, 0);
    CHECK_EQ_MEM(test, take_order.digest, PANEL_DIGEST_BYTES, zero_digest, PANEL_DIGEST_BYTES);
    CHECK_EQ_U64(test, take_order.note.len, 0);
    press.agreed = true;
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_ORDERED);
    CHECK_EQ_U64(test, take_order.action, DECISION_PUBLISH);
    press = decision_kit_press(&take_facts, DECISION_DISCARD, false);
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_OPEN_QUESTION);
    CHECK_EQ_U64(test, take_order.action, DECISION_ACTION_NONE);
    CHECK_EQ_U64(test, take_order.run, 0);
    CHECK_EQ_MEM(test, take_order.digest, PANEL_DIGEST_BYTES, zero_digest, PANEL_DIGEST_BYTES);
    CHECK_EQ_U64(test, take_order.note.len, 0);
    press.agreed = true;
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_ORDERED);
    CHECK_EQ_U64(test, take_order.action, DECISION_DISCARD);
}

static void fill_utf8_note(size_t pairs) {
    for (size_t index = 0; index < pairs; index++) {
        take_note[index * 2] = '\xc3';
        take_note[index * 2 + 1] = '\xa9';
    }
}

static void t_decision_note(ctest_t *test) {
    static const char sample[] = "First line\n  caf\xc3\xa9 \n";
    decision_press press;
    decision_kit_fill(&take_facts, PANEL_ENTRY_READY);
    press = decision_kit_press(&take_facts, DECISION_SEND_BACK, false);
    press.note = core_str_from_cstr(sample);
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_ORDERED);
    CHECK_EQ_MEM(test, take_order.note.ptr, take_order.note.len, sample, sizeof sample - 1);
    press.note = core_str_from_cstr(" \t\n\r ");
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_REFUSED);
    CHECK_EQ_STR(test, take_order.sentence, "Write what should change.");
    memset(take_note, 'n', DECISION_NOTE_MOST + 2);
    press.note = (core_str_t){.ptr = take_note, .len = DECISION_NOTE_MOST};
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_ORDERED);
    CHECK_EQ_U64(test, take_order.note.len, DECISION_NOTE_MOST);
    press.note = (core_str_t){.ptr = take_note, .len = DECISION_NOTE_MOST + 1};
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_REFUSED);
    CHECK_EQ_U64(test, take_order.extra, 1);
    CHECK_EQ_U64(test, take_order.note.len, 0);
    CHECK_EQ_STR(test, take_order.sentence, "The note is 1 byte too long.");
    fill_utf8_note(DECISION_NOTE_MOST / 2 + 1);
    press.note = (core_str_t){.ptr = take_note, .len = DECISION_NOTE_MOST + 2};
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_REFUSED);
    CHECK_EQ_U64(test, take_order.extra, 2);
    CHECK_EQ_STR(test, take_order.sentence, "The note is 2 bytes too long.");
}

static void check_one_press(ctest_t *test, decision_action action, bool agreed, bool same_digest) {
    decision_press press = decision_kit_press(&take_facts, action, agreed);
    press.note = core_str_from_cstr("fix edge case");
    if (!same_digest) press.digest[PANEL_DIGEST_BYTES - 1] ^= 1U;
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), take_model(&take_facts, &press));
}

static void t_decision_all_presses(ctest_t *test) {
    static const uint8_t kinds[] = {PANEL_ENTRY_READY, PANEL_ENTRY_FAILED};
    for (uint32_t kind_index = 0; kind_index < 2; kind_index++) {
        decision_kit_fill(&take_facts, kinds[kind_index]);
        for (uint8_t can = 0; can < 16; can++) {
            take_facts.can = can;
            for (decision_action action = DECISION_PUBLISH; action <= DECISION_DISCARD; action++) {
                check_one_press(test, action, false, false);
                check_one_press(test, action, false, true);
                check_one_press(test, action, true, false);
                check_one_press(test, action, true, true);
            }
        }
    }
}

static void t_decision_take_clock_and_unsound(ctest_t *test) {
    decision_press press;
    decision_kit_fill(&take_facts, PANEL_ENTRY_FAILED);
    press = decision_kit_press(&take_facts, DECISION_RETRY, false);
    press.note = core_str_from_cstr("ignored");
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_ORDERED);
    CHECK_EQ_U64(test, take_order.note.len, 0);
    take_facts.head.now_s += 61;
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_ORDERED);
    take_facts.can = 0;
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_REFUSED);
    CHECK_EQ_STR(test, take_order.sentence, "This is not possible any more.");
    take_facts.kind = PANEL_ENTRY_PUBLISHED;
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_REFUSED);
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, NULL), DECISION_REFUSED);
    decision_kit_fill(&take_facts, PANEL_ENTRY_READY);
    memset(take_facts.change.digest, 0, PANEL_DIGEST_BYTES);
    press = decision_kit_press(&take_facts, DECISION_PUBLISH, true);
    CHECK_EQ_I64(test, decision_take(&take_facts, &press, &take_order), DECISION_REFUSED);
    CHECK_EQ_STR(test, take_order.sentence, "This decision cannot be used.");
}

CTEST_SUITE("decision_take",
            {"older_patch", t_decision_older_patch},
            {"every_part_press", t_decision_every_part_press},
            {"asked_once_more", t_decision_asked_once_more},
            {"note", t_decision_note},
            {"all_presses", t_decision_all_presses},
            {"take_clock_and_unsound", t_decision_take_clock_and_unsound})
