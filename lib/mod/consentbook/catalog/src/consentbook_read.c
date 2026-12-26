#include <string.h>

#include "lib/mod/consentbook/catalog/src/consentbook_inner.h"

static const uint8_t no_digest[CONSENTBOOK_DIGEST_BYTES];

static bool same_digest(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, CONSENTBOOK_DIGEST_BYTES) == 0;
}

static bool is_checked(const consentbook_switched *given) {
    return given->checked_day != 0 && !same_digest(given->reference, no_digest);
}

consentbook_switched consentbook_switch_of(const consentbook_settings *settings, uint8_t person_class) {
    consentbook_switched given = {.person_class = person_class};
    const consentbook_switch *line = person_class == CONSENTBOOK_STAFF ? &settings->staff : &settings->guest;
    if (person_class != CONSENTBOOK_STAFF && person_class != CONSENTBOOK_GUEST) return given;
    if (line->checked_day <= CONSENTBOOK_DAY_LAST) given.checked_day = line->checked_day;
    memcpy(given.reference, line->reference, sizeof given.reference);
    memcpy(given.text, settings->text, sizeof given.text);
    if (line->word > CONSENTBOOK_ON) return given;
    if (person_class == CONSENTBOOK_STAFF || is_checked(&given)) given.word = line->word;
    return given;
}

bool consentbook_person_known(const consentbook_person *person) {
    return person->number != 0 && (person->person_class == CONSENTBOOK_STAFF || person->person_class == CONSENTBOOK_GUEST);
}

uint32_t consentbook_place(const consentbook_book *book, const consentbook_person *person) {
    uint32_t slot = slotindex_first(&book->index, slotindex_of_number(person->number));
    for (uint32_t steps = 0; slot != SLOTINDEX_NONE && steps < CONSENTBOOK_PERSONS_MOST; steps++) {
        const consentbook_person *other = &book->entries[slot].person;
        if (other->number == person->number && other->person_class == person->person_class) return slot;
        slot = slotindex_next(&book->index, slot);
    }
    return CONSENTBOOK_PERSONS_MOST;
}

static bool has_place(const consentbook_settings *settings, const consentbook_book *book, const consentbook_person *person) {
    if (!consentbook_person_known(person)) return false;
    if (consentbook_place(book, person) < CONSENTBOOK_PERSONS_MOST) return true;
    return book->count < settings->persons_most && book->count < CONSENTBOOK_PERSONS_MOST;
}

static consentbook_answer answer_of(const consentbook_book *book, const consentbook_person *person, uint8_t sort) {
    uint32_t place = consentbook_place(book, person);
    if (place == CONSENTBOOK_PERSONS_MOST) return (consentbook_answer){0};
    return book->entries[place].answers[sort == CONSENTBOOK_USE ? 0 : 1];
}

static bool yes_holds(const consentbook_reading *from, const consentbook_answer *given, uint8_t sort) {
    const consentbook_lists *lists = &from->lists;
    if (same_digest(given->text, from->settings->text)) return true;
    return consentbook_same_words(given, lists->answered[sort == CONSENTBOOK_USE ? 0 : 1], from->settings->text, lists->in_force);
}

uint8_t consentbook_word(const consentbook_reading *from, const consentbook_person *person, uint8_t sort) {
    consentbook_answer given;
    uint8_t word;
    if (sort != CONSENTBOOK_USE && sort != CONSENTBOOK_TAPS) return CONSENTBOOK_OFF;
    if (!has_place(from->settings, from->book, person)) return CONSENTBOOK_OFF;
    given = answer_of(from->book, person, sort);
    if (given.answer == CONSENTBOOK_NO) return CONSENTBOOK_OFF;
    word = consentbook_switch_of(from->settings, person->person_class).word;
    if (word != CONSENTBOOK_ASK || given.answer != CONSENTBOOK_YES) return word;
    return yes_holds(from, &given, sort) ? CONSENTBOOK_ON : CONSENTBOOK_ASK;
}

void consentbook_look(const consentbook_reading *from, const consentbook_person *person, consentbook_view *view) {
    static const uint8_t sorts[CONSENTBOOK_SORTS] = {CONSENTBOOK_USE, CONSENTBOOK_TAPS};
    memset(view, 0, sizeof *view);
    view->switch_word = consentbook_switch_of(from->settings, person->person_class).word;
    for (uint32_t index = 0; index < CONSENTBOOK_SORTS; index++) {
        view->answers[index] = answer_of(from->book, person, sorts[index]);
        view->words[index] = consentbook_word(from, person, sorts[index]);
    }
}

static bool is_small_letter(uint8_t sign) {
    return sign >= 0x61 && sign <= 0x7A;
}

bool consentbook_is_language(const char *signs) {
    uint8_t letters[CONSENTBOOK_LANGUAGE_BYTES];
    memcpy(letters, signs, sizeof letters);
    return is_small_letter(letters[0]) && is_small_letter(letters[1]);
}

void consentbook_put_language(char *kept, const char *given) {
    memset(kept, 0, CONSENTBOOK_LANGUAGE_BYTES);
    if (consentbook_is_language(given)) memcpy(kept, given, CONSENTBOOK_LANGUAGE_BYTES);
}

bool consentbook_wanted_of(const consentbook_person *signed_in, const consentbook_wanted *content, consentbook_wanted *event) {
    *event = (consentbook_wanted){.person = signed_in->number, .person_class = signed_in->person_class, .sorts = content->sorts,
                                  .answer = content->answer};
    memcpy(event->text, content->text, sizeof event->text);
    consentbook_put_language(event->language, content->language);
    if (signed_in->person_class != CONSENTBOOK_STAFF && signed_in->person_class != CONSENTBOOK_GUEST) return false;
    if (content->sorts < CONSENTBOOK_USE || content->sorts > CONSENTBOOK_USE_AND_TAPS) return false;
    return content->answer == CONSENTBOOK_YES || content->answer == CONSENTBOOK_NO;
}

consentbook_answered consentbook_answered_of(const consentbook_wanted *event) {
    consentbook_answered answered = {.person = event->person, .person_class = event->person_class, .sorts = event->sorts,
                                     .answer = event->answer};
    memcpy(answered.text, event->text, sizeof answered.text);
    consentbook_put_language(answered.language, event->language);
    return answered;
}

uint8_t consentbook_judge(const consentbook_settings *settings, const consentbook_book *book, const consentbook_wanted *event) {
    const consentbook_person person = {.number = event->person, .person_class = event->person_class};
    if (!consentbook_person_known(&person)) return CONSENTBOOK_UNKNOWN_PERSON;
    if (event->answer != CONSENTBOOK_NO) {
        if (consentbook_switch_of(settings, event->person_class).word == CONSENTBOOK_OFF) return CONSENTBOOK_SWITCH_OFF;
        if (same_digest(settings->text, no_digest)) return CONSENTBOOK_TEXT_NOT_IN_FORCE;
        if (!same_digest(event->text, settings->text)) return CONSENTBOOK_TEXT_NOT_IN_FORCE;
    }
    return has_place(settings, book, &person) ? CONSENTBOOK_TAKEN : CONSENTBOOK_FULL;
}
