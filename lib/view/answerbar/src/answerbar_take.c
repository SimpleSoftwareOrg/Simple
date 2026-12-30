#include <string.h>

#include "lib/view/answerbar/src/answerbar_internal.h"

static answerbar_told take_stale(answerbar_bar *bar) {
    bar->phase = ANSWERBAR_STALE;
    bar->notice = ANSWERBAR_WORK_CHANGED;
    return ANSWERBAR_CHANGED;
}

static answerbar_told take_again(answerbar_bar *bar, const answerbar_moment *moment, answerbar_notice notice) {
    answerbar_again(bar, moment, notice);
    return ANSWERBAR_AGAIN;
}

static answerbar_told take_give(answerbar_bar *bar, answerbar_given *given) {
    bar->phase = ANSWERBAR_STORING;
    *given = bar->given;
    return ANSWERBAR_GIVEN;
}

static void take_note(answerbar_bar *bar, const screenasks_question *held, uint32_t slot) {
    bar->given = (answerbar_given){.number = bar->number,
                                   .person = held->person,
                                   .work = bar->work,
                                   .action = bar->actions[slot - 1],
                                   .slot = slot,
                                   .remarks = bar->remarks,
                                   .kind = bar->kinds[slot - 1]};
    memcpy(bar->given.shown, held->shown, sizeof bar->given.shown);
}

static answerbar_told take_choice(answerbar_bar *bar, uint32_t slot, const answerbar_moment *moment) {
    bar->chosen = slot;
    answerbar_again(bar, moment, ANSWERBAR_NO_NOTICE);
    return ANSWERBAR_CHOSEN;
}

static answerbar_told take_main(answerbar_bar *bar, uint32_t slot, const answerbar_moment *moment, answerbar_given *given) {
    screenasks_press yes = {.number = bar->number, .person = moment->person, .now = moment->now};
    screenasks_question held;
    screenasks_answer answer = screenasks_yes(bar->book, &yes, &held);
    if (answer == SCREENASKS_EARLY) return take_again(bar, moment, ANSWERBAR_TOO_QUICK);
    if (answer == SCREENASKS_GONE) return take_again(bar, moment, ANSWERBAR_TOO_LATE);
    if (!answerbar_same_hash(held.shown, moment->newest)) return take_stale(bar);
    take_note(bar, &held, slot);
    bar->pressed = moment->now;
    bar->notice = ANSWERBAR_NO_NOTICE;
    if (!bar->touches[slot - 1]) return take_give(bar, given);
    bar->phase = ANSWERBAR_TOUCHING;
    return ANSWERBAR_TOUCH;
}

static bool take_rested(const answerbar_bar *bar, const answerbar_moment *moment) {
    if (bar->phase != ANSWERBAR_ASKING || bar->person != moment->person) return false;
    return moment->now >= bar->since && moment->now - bar->since >= ANSWERBAR_REST_MS;
}

answerbar_told answerbar_take(answerbar_bar *bar, const answerbar_press *press, const answerbar_moment *moment, answerbar_given *given) {
    *given = (answerbar_given){0};
    if (!take_rested(bar, moment) || !answerbar_same_number(&press->number, &bar->number)) return ANSWERBAR_NOTHING;
    if (!answerbar_offers(bar, press->slot)) return ANSWERBAR_REFUSED;
    if (!press->gives) return take_choice(bar, press->slot, moment);
    if (press->slot != answerbar_choice(bar)) return ANSWERBAR_REFUSED;
    if (press->remarks != bar->remarks) return ANSWERBAR_NOTHING;
    return take_main(bar, press->slot, moment, given);
}

static bool take_fresh(const answerbar_bar *bar, const answerbar_touch *touch, uint64_t now) {
    bool after = touch->touched >= bar->pressed && touch->touched <= now;
    return touch->good && after && now - bar->pressed <= ANSWERBAR_TOUCH_MS;
}

answerbar_told answerbar_touched(answerbar_bar *bar, const answerbar_touch *touch, const answerbar_moment *moment, answerbar_given *given) {
    *given = (answerbar_given){0};
    if (bar->phase != ANSWERBAR_TOUCHING || bar->person != moment->person) return ANSWERBAR_NOTHING;
    if (!answerbar_same_number(&touch->number, &bar->number)) return ANSWERBAR_NOTHING;
    if (!take_fresh(bar, touch, moment->now)) return take_again(bar, moment, ANSWERBAR_NOT_TOUCHED);
    if (!answerbar_same_hash(bar->given.shown, moment->newest)) return take_stale(bar);
    bar->given.touched = touch->touched;
    return take_give(bar, given);
}

answerbar_told answerbar_stored(answerbar_bar *bar, const screenasks_number *number, bool stored, const answerbar_moment *moment) {
    if (bar->phase != ANSWERBAR_STORING || !answerbar_same_number(number, &bar->number)) return ANSWERBAR_NOTHING;
    if (!stored) return take_again(bar, moment, ANSWERBAR_NOT_STORED);
    bar->phase = ANSWERBAR_DONE;
    return ANSWERBAR_GIVEN;
}
