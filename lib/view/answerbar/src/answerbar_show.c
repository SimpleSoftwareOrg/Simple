#include <string.h>

#include "lib/view/answerbar/src/answerbar_internal.h"

void answerbar_init(answerbar_bar *bar, screenasks_book *book) {
    *bar = (answerbar_bar){.book = book};
}

static bool show_open(answerbar_bar *bar, const answerbar_moment *moment) {
    screenasks_question question = {.person = bar->person, .part = 1, .parts = 1, .offers_yes = true, .argument_bytes = SCREENASKS_HASH_BYTES};
    memcpy(question.shown, bar->shown, sizeof question.shown);
    memcpy(question.arguments, bar->offer, sizeof bar->offer);
    if (screenasks_open(bar->book, &question, &moment->fresh, moment->now) != SCREENASKS_OPENED) return false;
    bar->number = moment->fresh;
    return true;
}

bool answerbar_alive(const answerbar_bar *bar, uint64_t now) {
    screenasks_press press = {.number = bar->number, .person = bar->person, .now = now};
    screenasks_question held;
    return screenasks_look(bar->book, &press, &held);
}

answerbar_told answerbar_again(answerbar_bar *bar, const answerbar_moment *moment, answerbar_notice notice) {
    bar->phase = ANSWERBAR_ASKING;
    bar->notice = notice;
    bar->remarks = bar->written;
    if (!answerbar_alive(bar, moment->now)) (void)show_open(bar, moment);
    return ANSWERBAR_AGAIN;
}

static uint32_t show_back(const answerbar_bar *bar) {
    uint32_t back = 0;
    for (uint32_t slot = 1; slot <= bar->count; slot++) {
        if (bar->kinds[slot - 1] == ANSWERBAR_BACK) back = slot;
    }
    return back;
}

bool answerbar_offers(const answerbar_bar *bar, uint32_t slot) {
    if (slot == 0 || slot > bar->count) return false;
    return bar->remarks == 0 || slot == show_back(bar);
}

uint32_t answerbar_choice(const answerbar_bar *bar) {
    return bar->remarks == 0 ? bar->chosen : show_back(bar);
}

static void show_begin(answerbar_bar *bar, const answerbar_decision *decision, const answerbar_moment *moment) {
    *bar = (answerbar_bar){.book = bar->book,
                           .person = moment->person,
                           .work = decision->work,
                           .since = moment->now,
                           .count = decision->count,
                           .remarks = decision->remarks,
                           .written = decision->remarks,
                           .phase = ANSWERBAR_ASKING};
    memcpy(bar->shown, decision->shown, sizeof bar->shown);
    for (uint32_t index = 0; index < decision->count; index++) {
        bar->actions[index] = decision->answers[index].action;
        bar->kinds[index] = decision->answers[index].kind;
        bar->touches[index] = decision->answers[index].touch;
    }
}

static void show_same(answerbar_bar *bar, const answerbar_decision *decision, const answerbar_moment *moment) {
    bar->written = decision->remarks;
    if (bar->phase == ANSWERBAR_TOUCHING && moment->now > bar->pressed + ANSWERBAR_TOUCH_MS) {
        (void)answerbar_again(bar, moment, ANSWERBAR_NOT_TOUCHED);
    }
    if (bar->phase == ANSWERBAR_TOUCHING && bar->remarks != decision->remarks) {
        (void)answerbar_again(bar, moment, ANSWERBAR_REMARKS_CHANGED);
    }
    if (bar->phase != ANSWERBAR_ASKING) return;
    bar->remarks = decision->remarks;
    if (!answerbar_alive(bar, moment->now)) (void)show_open(bar, moment);
}

static bool show_stands(const answerbar_bar *bar, uint64_t person) {
    return bar->phase != ANSWERBAR_EMPTY && bar->phase != ANSWERBAR_STALE && bar->person == person;
}

static bool show_unanswered(const answerbar_bar *bar, uint64_t person) {
    bool open = bar->phase == ANSWERBAR_ASKING || bar->phase == ANSWERBAR_TOUCHING || bar->phase == ANSWERBAR_STALE;
    return open && bar->person == person;
}

bool answerbar_show(answerbar_bar *bar, const answerbar_decision *decision, const answerbar_moment *moment) {
    uint8_t offer[SCREENASKS_HASH_BYTES];
    if (!answerbar_offer_hash(decision, offer)) {
        answerbar_close(bar, moment);
        return false;
    }
    if (show_stands(bar, moment->person) && answerbar_same_hash(bar->offer, offer)) {
        show_same(bar, decision, moment);
        return true;
    }
    bool changed = show_unanswered(bar, moment->person) && bar->work == decision->work;
    answerbar_close(bar, moment);
    show_begin(bar, decision, moment);
    memcpy(bar->offer, offer, sizeof bar->offer);
    if (changed) bar->notice = ANSWERBAR_WORK_CHANGED;
    if (show_open(bar, moment)) return true;
    answerbar_init(bar, bar->book);
    return false;
}

void answerbar_close(answerbar_bar *bar, const answerbar_moment *moment) {
    screenasks_press press = {.number = bar->number, .person = bar->person, .now = moment->now};
    screenasks_question held;
    (void)screenasks_no(bar->book, &press, &held);
    answerbar_init(bar, bar->book);
}
