#include "lib/view/screenasks/src/screenasks_internal.h"

static bool open_sound(const screenasks_question *question) {
    if (question->person == 0 || question->argument_bytes > SCREENASKS_ARGUMENT_MAX) return false;
    return question->part == 1 && question->parts >= 1 && question->parts <= SCREENASKS_PARTS_MAX;
}

static void open_sweep(screenasks_book *book, uint64_t now) {
    for (uint32_t index = 0; index < SCREENASKS_OPEN_MAX; index++) {
        if (!screenasks_alive(&book->entries[index], now)) book->entries[index] = (screenasks_entry){0};
    }
}

static uint32_t open_room(const screenasks_book *book, uint64_t person) {
    uint32_t oldest = SCREENASKS_NOWHERE;
    uint32_t empty = SCREENASKS_NOWHERE;
    uint32_t own = 0;
    for (uint32_t index = 0; index < SCREENASKS_OPEN_MAX; index++) {
        const screenasks_entry *entry = &book->entries[index];
        if (entry->question.person == 0) empty = index;
        if (entry->question.person != person) continue;
        if (oldest == SCREENASKS_NOWHERE || entry->order < book->entries[oldest].order) oldest = index;
        own++;
    }
    return own < SCREENASKS_PERSON_MAX && empty != SCREENASKS_NOWHERE ? empty : oldest;
}

screenasks_opened screenasks_open(screenasks_book *book, const screenasks_question *question, const screenasks_number *number, uint64_t now) {
    if (!open_sound(question) || !screenasks_usable(book, number)) return SCREENASKS_UNSOUND;
    open_sweep(book, now);
    uint32_t place = open_room(book, question->person);
    if (place == SCREENASKS_NOWHERE) return SCREENASKS_FULL;
    book->entries[place].question = *question;
    screenasks_begin(book, &book->entries[place], number, now);
    return SCREENASKS_OPENED;
}
