#include "lib/ds/pursebook/tests/pursebook_kit.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/pursebook/pursebook.h"

static pursebook g_book;
static pursebook g_before;

pursebook *pursebook_kit_begin(void) {
    memset(&g_book, 0, sizeof g_book);
    return &g_book;
}

pursebook *pursebook_kit_open(pursebook_period period) {
    pursebook *book = pursebook_kit_begin();
    bool opened = pursebook_name(book, KIT_KEY, 0) == PURSEBOOK_APPLIED &&
                  pursebook_kit_say(KIT_KEY, KIT_LIMIT, period, KIT_NOW) == PURSEBOOK_APPLIED;
    return opened ? book : NULL;
}

pursebook *pursebook_kit_family(uint64_t above, uint64_t each) {
    pursebook *book = pursebook_kit_begin();
    bool named = pursebook_name(book, KIT_ABOVE, 0) == PURSEBOOK_APPLIED && pursebook_name(book, KIT_KEY, KIT_ABOVE) == PURSEBOOK_APPLIED &&
                 pursebook_name(book, KIT_OTHER, KIT_ABOVE) == PURSEBOOK_APPLIED;
    bool said = named && pursebook_kit_say(KIT_ABOVE, above, PURSEBOOK_MONTH, KIT_NOW) == PURSEBOOK_APPLIED &&
                pursebook_kit_say(KIT_KEY, each, PURSEBOOK_MONTH, KIT_NOW) == PURSEBOOK_APPLIED &&
                pursebook_kit_say(KIT_OTHER, each, PURSEBOOK_MONTH, KIT_NOW) == PURSEBOOK_APPLIED;
    return said ? book : NULL;
}

pursebook_rc pursebook_kit_say(uint64_t purse, uint64_t limit, pursebook_period period, uint64_t time_s) {
    pursebook_word word = {.purse = purse, .limit = limit, .time_s = time_s, .person = KIT_PERSON, .period = period};
    return pursebook_limit(&g_book, &word);
}

pursebook_rc pursebook_kit_reserve(uint64_t run, uint64_t purse, uint64_t most) {
    return pursebook_kit_reserve_at(run, purse, most, KIT_NOW);
}

pursebook_rc pursebook_kit_reserve_at(uint64_t run, uint64_t purse, uint64_t most, uint64_t time_s) {
    return pursebook_reserve(&g_book, &(pursebook_wish){.run = run, .purse = purse, .most = most, .time_s = time_s});
}

pursebook_rc pursebook_kit_use(uint64_t run, uint64_t number, uint64_t amount) {
    return pursebook_kit_use_at(run, number, amount, KIT_NOW);
}

pursebook_rc pursebook_kit_use_at(uint64_t run, uint64_t number, uint64_t amount, uint64_t time_s) {
    return pursebook_use(&g_book, &(pursebook_answer){.run = run, .number = number, .amount = amount, .time_s = time_s});
}

pursebook_rc pursebook_kit_whole_at(uint64_t run, uint64_t amount, uint64_t time_s) {
    return pursebook_kit_use_at(run, PURSEBOOK_WHOLE_RUN, amount, time_s);
}

pursebook_rc pursebook_kit_whole(uint64_t run, uint64_t amount) {
    return pursebook_kit_whole_at(run, amount, KIT_NOW);
}

pursebook_rc pursebook_kit_end(uint64_t run) {
    return pursebook_release(&g_book, &(pursebook_end){.run = run, .time_s = KIT_NOW});
}

pursebook_rc pursebook_kit_end_job_at(uint64_t run, uint64_t time_s) {
    return pursebook_release(&g_book, &(pursebook_end){.run = run, .time_s = time_s, .had_job = true});
}

pursebook_rc pursebook_kit_note(uint64_t purse, uint64_t number, uint64_t amount) {
    pursebook_bill bill = {.purse = purse, .number = number, .amount = amount, .time_s = KIT_NOW};
    return pursebook_note(&g_book, &bill);
}

pursebook_rc pursebook_kit_note_at(uint64_t number, uint64_t amount, uint64_t until_us, uint64_t time_s) {
    pursebook_bill bill = {KIT_KEY, number, amount, until_us, time_s};
    return pursebook_note(&g_book, &bill);
}

pursebook_view pursebook_kit_look(uint64_t purse) {
    return pursebook_kit_look_at(purse, KIT_NOW);
}

pursebook_view pursebook_kit_look_at(uint64_t purse, uint64_t time_s) {
    return pursebook_look(&g_book, purse, time_s);
}

void pursebook_kit_remember(void) {
    memcpy(&g_before, &g_book, sizeof g_before);
}

bool pursebook_kit_unchanged(void) {
    return memcmp(&g_before, &g_book, sizeof g_before) == 0;
}
