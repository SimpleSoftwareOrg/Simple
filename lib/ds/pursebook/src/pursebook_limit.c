#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/src/pursebook_internal.h"

static pursebook_rc parent_fits(const pursebook *book, uint64_t parent) {
    uint32_t slot = pursebook_slot(book, parent);
    if (parent == 0) return PURSEBOOK_APPLIED;
    if (slot == PURSEBOOK_NONE) return PURSEBOOK_NO_SUCH_PARENT;
    return book->purses[slot].parent == 0 ? PURSEBOOK_APPLIED : PURSEBOOK_PARENT_HAS_PARENT;
}

pursebook_rc pursebook_name(pursebook *book, uint64_t purse, uint64_t parent) {
    pursebook_rc fits = parent_fits(book, parent);
    if (purse == 0) return PURSEBOOK_INCOMPLETE;
    if (pursebook_slot(book, purse) != PURSEBOOK_NONE) return PURSEBOOK_PURSE_KNOWN;
    if (fits != PURSEBOOK_APPLIED) return fits;
    if (book->purse_count == PURSEBOOK_PURSES) return PURSEBOOK_PURSES_FULL;
    book->purses[book->purse_count] = (pursebook_purse){.purse = purse, .parent = parent};
    book->purse_count++;
    return PURSEBOOK_APPLIED;
}

static pursebook_rc word_fits(const pursebook_word *word) {
    if (word->person == 0) return PURSEBOOK_NO_PERSON;
    if (word->period != PURSEBOOK_MONTH && word->period != PURSEBOOK_ONCE) return PURSEBOOK_NO_SUCH_PERIOD;
    if (word->limit > INT64_MAX) return PURSEBOOK_NO_SUCH_LIMIT;
    return pursebook_month_of(word->time_s) == 0 ? PURSEBOOK_NO_SUCH_TIME : PURSEBOOK_APPLIED;
}

static bool ends_overrun(const pursebook_purse *purse, uint64_t limit) {
    return limit >= purse->limit && limit > purse->used;
}

pursebook_rc pursebook_limit(pursebook *book, const pursebook_word *word) {
    uint32_t slot = pursebook_slot(book, word->purse);
    pursebook_rc fits = word_fits(word);
    if (slot == PURSEBOOK_NONE) return PURSEBOOK_NO_SUCH_PURSE;
    if (fits != PURSEBOOK_APPLIED) return fits;
    pursebook_turn(book, word->time_s);
    if (ends_overrun(&book->purses[slot], word->limit)) book->purses[slot].overrun = 0;
    book->purses[slot].limit = word->limit;
    book->purses[slot].period = word->period;
    return pursebook_is_open(book, word->purse) ? PURSEBOOK_APPLIED : PURSEBOOK_APPLIED_AND_CLOSED;
}
