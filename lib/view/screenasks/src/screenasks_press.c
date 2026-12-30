#include <stddef.h>

#include "lib/view/screenasks/src/screenasks_internal.h"

static screenasks_entry *press_entry(screenasks_book *book, const screenasks_press *press) {
    uint32_t place = screenasks_place(book, &press->number, press->person);
    if (place == SCREENASKS_NOWHERE) return NULL;
    if (screenasks_alive(&book->entries[place], press->now)) return &book->entries[place];
    book->entries[place] = (screenasks_entry){0};
    return NULL;
}

static bool press_early(screenasks_entry *entry, uint64_t now) {
    if (now - entry->since >= SCREENASKS_WAIT_MS) return false;
    entry->since = now;
    return true;
}

static screenasks_answer press_done(screenasks_entry *entry, screenasks_question *held) {
    *held = entry->question;
    *entry = (screenasks_entry){0};
    return SCREENASKS_DONE;
}

bool screenasks_look(const screenasks_book *book, const screenasks_press *press, screenasks_question *held) {
    uint32_t place = screenasks_place(book, &press->number, press->person);
    *held = (screenasks_question){0};
    if (place == SCREENASKS_NOWHERE || !screenasks_alive(&book->entries[place], press->now)) return false;
    *held = book->entries[place].question;
    return true;
}

screenasks_answer screenasks_yes(screenasks_book *book, const screenasks_press *press, screenasks_question *held) {
    screenasks_entry *entry = press_entry(book, press);
    *held = (screenasks_question){0};
    if (entry == NULL) return SCREENASKS_GONE;
    if (!entry->question.offers_yes || entry->question.part != entry->question.parts) {
        *entry = (screenasks_entry){0};
        return SCREENASKS_GONE;
    }
    return press_early(entry, press->now) ? SCREENASKS_EARLY : press_done(entry, held);
}

screenasks_answer screenasks_next(screenasks_book *book, const screenasks_press *press, const screenasks_number *fresh, screenasks_question *held) {
    screenasks_entry *entry = press_entry(book, press);
    *held = (screenasks_question){0};
    if (entry == NULL) return SCREENASKS_GONE;
    if (entry->question.part >= entry->question.parts || !screenasks_usable(book, fresh)) {
        *entry = (screenasks_entry){0};
        return SCREENASKS_GONE;
    }
    if (press_early(entry, press->now)) return SCREENASKS_EARLY;
    entry->question.part++;
    screenasks_begin(book, entry, fresh, press->now);
    *held = entry->question;
    return SCREENASKS_DONE;
}

screenasks_answer screenasks_no(screenasks_book *book, const screenasks_press *press, screenasks_question *held) {
    screenasks_entry *entry = press_entry(book, press);
    *held = (screenasks_question){0};
    return entry == NULL ? SCREENASKS_GONE : press_done(entry, held);
}

void screenasks_close(screenasks_book *book, const screenasks_press *press) {
    screenasks_entry *entry = press_entry(book, press);
    if (entry != NULL) *entry = (screenasks_entry){0};
}
