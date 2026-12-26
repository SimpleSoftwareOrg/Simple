#include "lib/view/answerbar/tests/answerbar_kit.h"

#include <string.h>

static core_str_t kit_str(const char *text) {
    return core_str_from_cstr(text);
}

static void kit_add(answerbar_decision *decision, answerbar_kind kind, const char *words, const char *follows) {
    answerbar_answer *answer = &decision->answers[decision->count];
    decision->count++;
    *answer = (answerbar_answer){.words = kit_str(words), .follows = kit_str(follows), .action = 40 + decision->count, .kind = kind};
}

static void kit_review(answerbar_decision *decision) {
    kit_add(decision, ANSWERBAR_YES, "To more people", "10% next. Everybody only after an owner's yes");
    kit_add(decision, ANSWERBAR_BACK, "Send back", "It is off for you again. The others never had it.");
    kit_add(decision, ANSWERBAR_ASK, "Ask", "Your question goes to the agent. Nothing else changes.");
    decision->unchecked = 1;
    decision->silence = kit_str("it stays on for you alone.");
}

static void kit_question(answerbar_decision *decision) {
    kit_add(decision, ANSWERBAR_YES, "The price when it was ordered", "The guest pays 4.80. Old days do not change.");
    kit_add(decision, ANSWERBAR_YES, "The price when it is paid", "The guest pays 6.20. On old days 31 tickets change.");
    decision->about = ANSWERBAR_ABOUT_MONEY;
    decision->silence = kit_str("the first answer is taken at 18:00.");
}

static void kit_drawings(answerbar_decision *decision) {
    kit_add(decision, ANSWERBAR_YES, "Build 1", "The list with a small map is built, about 2 hours.");
    kit_add(decision, ANSWERBAR_YES, "Build 2", "The map first and the list below is built, about 3 hours.");
    kit_add(decision, ANSWERBAR_BACK, "Send back", "New drawings come in about 1 hour.");
    kit_add(decision, ANSWERBAR_ASK, "Ask", "Your question goes to the agent. Nothing is built.");
    kit_add(decision, ANSWERBAR_ASK, "Later", "It comes again tomorrow at 08:00.");
    decision->silence = kit_str("drawing 2 is built from 18:00. It can be changed later.");
}

static void kit_release(answerbar_decision *decision) {
    kit_add(decision, ANSWERBAR_YES, "Release to everybody", "Version 4.12 goes to all 31 cafes now!");
    kit_add(decision, ANSWERBAR_BACK, "Send back", "It stays at 10%.");
    decision->answers[0].touch = true;
    decision->answers[0].lasts = true;
    decision->silence = kit_str("it stays at 10%.");
}

static void kit_news(answerbar_decision *decision) {
    kit_add(decision, ANSWERBAR_ASK, "I have read it", "It moves to the news.");
    decision->silence = kit_str("it moves to the news tomorrow.");
}

answerbar_decision answerbar_kit_decision(answerbar_kit_kind kind) {
    static void (*const makers[ANSWERBAR_KIT_KINDS])(answerbar_decision *) = {kit_review, kit_question, kit_drawings, kit_release, kit_news};
    answerbar_decision decision = {.work = 500 + (uint64_t)kind};
    memset(decision.shown, 0x11, sizeof decision.shown);
    makers[kind](&decision);
    return decision;
}

screenasks_number answerbar_kit_number(uint32_t seed) {
    screenasks_number number;
    memset(&number, 0xA5, sizeof number);
    memcpy(number.bytes + SCREENASKS_NUMBER_BYTES - sizeof seed, &seed, sizeof seed);
    return number;
}

answerbar_moment answerbar_kit_moment(answerbar_kit *kit, uint64_t after) {
    kit->seed++;
    answerbar_moment moment = {.person = ANSWERBAR_KIT_ASH, .now = ANSWERBAR_KIT_START + after, .fresh = answerbar_kit_number(kit->seed)};
    memcpy(moment.newest, kit->newest, sizeof moment.newest);
    return moment;
}

void answerbar_kit_version(answerbar_kit *kit, uint32_t version) {
    memcpy(kit->newest, &version, sizeof version);
}

bool answerbar_kit_start(answerbar_kit *kit, answerbar_kit_kind kind) {
    memset(kit, 0, sizeof *kit);
    kit->decision = answerbar_kit_decision(kind);
    memcpy(kit->newest, kit->decision.shown, sizeof kit->newest);
    answerbar_init(&kit->bar, &kit->book);
    return answerbar_kit_show(kit, 0);
}

bool answerbar_kit_show(answerbar_kit *kit, uint64_t after) {
    answerbar_moment moment = answerbar_kit_moment(kit, after);
    return answerbar_show(&kit->bar, &kit->decision, &moment);
}

static answerbar_told kit_press(answerbar_kit *kit, const answerbar_press *press, uint64_t after) {
    answerbar_moment moment = answerbar_kit_moment(kit, after);
    return answerbar_take(&kit->bar, press, &moment, &kit->given);
}

answerbar_told answerbar_kit_choose(answerbar_kit *kit, uint32_t slot, uint64_t after) {
    answerbar_press press = {.number = kit->bar.number, .slot = slot, .remarks = kit->bar.remarks};
    return kit_press(kit, &press, after);
}

answerbar_told answerbar_kit_give(answerbar_kit *kit, uint32_t slot, uint64_t after) {
    answerbar_press press = {.number = kit->bar.number, .slot = slot, .remarks = kit->bar.remarks, .gives = true};
    return kit_press(kit, &press, after);
}

answerbar_told answerbar_kit_touch(answerbar_kit *kit, uint64_t touched, uint64_t after) {
    answerbar_moment moment = answerbar_kit_moment(kit, after);
    answerbar_touch touch = {.number = kit->bar.number, .touched = ANSWERBAR_KIT_START + touched, .good = true};
    return answerbar_touched(&kit->bar, &touch, &moment, &kit->given);
}

answerbar_told answerbar_kit_stored(answerbar_kit *kit, bool stored, uint64_t after) {
    answerbar_moment moment = answerbar_kit_moment(kit, after);
    return answerbar_stored(&kit->bar, &kit->given.number, stored, &moment);
}

bool answerbar_kit_nothing_given(const answerbar_kit *kit) {
    static const uint8_t none[SCREENASKS_HASH_BYTES];
    const answerbar_given *given = &kit->given;
    bool empty = given->person == 0 && given->work == 0 && given->action == 0 && given->slot == 0;
    return empty && memcmp(given->shown, none, sizeof none) == 0;
}
