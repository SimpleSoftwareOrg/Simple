#include <stdlib.h>
#include <string.h>

#include "lib/mod/consentbook/tests/consentbook_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { NUMBERS = 24, SORTS = 2, OP_BYTES = 6, OPS_MOST = 60, GUARD = 0xA5, TEXTS = 3, PEOPLE = 3 * NUMBERS };

typedef struct model {
    int64_t time_us;
    uint8_t answer;
    uint8_t text;
    char language[2];
} model;

typedef struct guarded {
    unsigned char before[8];
    consentbook_book book;
    unsigned char after[8];
} guarded;

static const char languages[4][2] = {{'b', 'g'}, {'e', 'n'}, {'B', '1'}, {'a', '\0'}};
static const uint8_t table[3][3] = {{0, 0, 0}, {1, 2, 0}, {2, 2, 0}};
static model models[PEOPLE][SORTS];
static bool known[PEOPLE];
static uint32_t people;
static uint32_t refused[CONSENTBOOK_REASONS];
static consentbook_settings settings;
static uint8_t text_in_force;
static guarded box;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t person_at(uint32_t number, uint8_t person_class) {
    return number * 3u + person_class;
}

static uint8_t wanted_switch(uint8_t person_class) {
    const consentbook_switch *line = person_class == CONSENTBOOK_GUEST ? &settings.guest : &settings.staff;
    bool checked = line->checked_day >= 1 && line->checked_day <= 2932896 && line->reference[0] != 0;
    if (person_class == 0 || line->word > 2) return 0;
    return person_class == CONSENTBOOK_GUEST && !checked ? 0 : line->word;
}

static bool may_enter(uint32_t number, uint8_t person_class) {
    if (number == 0 || person_class == 0) return false;
    return known[person_at(number, person_class)] || people < settings.persons_most;
}

static uint8_t wanted_word(uint32_t number, uint8_t person_class, uint32_t sort) {
    const model *said = &models[person_at(number, person_class)][sort];
    uint8_t column = said->answer;
    if (column == CONSENTBOOK_YES && said->text != text_in_force) column = 0;
    return may_enter(number, person_class) ? table[wanted_switch(person_class)][column] : CONSENTBOOK_OFF;
}

static uint8_t wanted_reason(const consentbook_wanted *event) {
    if (event->person == 0 || event->person_class == 0) return CONSENTBOOK_UNKNOWN_PERSON;
    if (event->answer == CONSENTBOOK_YES && wanted_switch(event->person_class) == 0) return CONSENTBOOK_SWITCH_OFF;
    if (event->answer == CONSENTBOOK_YES && (text_in_force == 0 || event->text[0] != text_in_force)) {
        return CONSENTBOOK_TEXT_NOT_IN_FORCE;
    }
    return may_enter(event->person, event->person_class) ? CONSENTBOOK_TAKEN : CONSENTBOOK_FULL;
}

static void keep(const consentbook_wanted *event, int64_t time_us, uint32_t language) {
    uint32_t place = person_at(event->person, event->person_class);
    people += known[place] ? 0u : 1u;
    known[place] = true;
    for (uint32_t sort = 0; sort < SORTS; sort++) {
        if ((event->sorts >> sort & 1u) == 0) continue;
        models[place][sort] = (model){.time_us = time_us, .answer = event->answer, .text = event->text[0]};
        if (language < 2) memcpy(models[place][sort].language, languages[language], 2);
    }
}

static void answer(const uint8_t *code, const ev_head *head) {
    const uint32_t language = code[0] / 4u % 4u;
    const consentbook_person person = {.number = code[1] % NUMBERS, .person_class = code[2] % 3u};
    consentbook_wanted content = consentbook_bench_asked(&consentbook_bench_waiter, code[3] % 5u, code[4] % 4u, code[5] % TEXTS);
    consentbook_wanted event;
    consentbook_answered answered;
    consentbook_refused reason = {0};
    bool good = person.person_class != 0 && content.sorts >= 1 && content.sorts <= 3 && content.answer >= 1 && content.answer <= 2;
    memcpy(content.language, languages[language], 2);
    require(consentbook_wanted_of(&person, &content, &event) == good);
    require(event.person == person.number && event.person_class == person.person_class);
    if (!good) return;
    reason.why = consentbook_judge(&settings, &box.book, &event);
    require(reason.why == wanted_reason(&event));
    if (reason.why != CONSENTBOOK_TAKEN) {
        consentbook_book_on_refused(&box.book, head, &reason);
        refused[reason.why - 1]++;
        return;
    }
    answered = consentbook_answered_of(&event);
    require(memcmp(&answered, &event, sizeof answered) == 0);
    consentbook_book_on_answered(&box.book, head, &answered);
    keep(&event, head->time_us, language);
}

static void change_settings(const uint8_t *code) {
    static const uint32_t days[] = {0, 1, 2932896, 2932897};
    text_in_force = code[1] % TEXTS;
    memset(settings.text, text_in_force, sizeof settings.text);
    settings.persons_most = code[2] % 60u;
    settings.staff.word = code[3] % 5u;
    settings.guest.word = code[4] % 5u;
    settings.guest.checked_day = days[code[5] % 4u];
    settings.guest.reference[0] = code[5] / 4u % 4u;
}

static void check_person(uint32_t number, uint8_t person_class) {
    static const uint8_t sorts[SORTS] = {CONSENTBOOK_USE, CONSENTBOOK_TAPS};
    const consentbook_person person = {.number = number, .person_class = person_class};
    consentbook_view view;
    consentbook_look(&settings, &box.book, &person, &view);
    require(view.switch_word == wanted_switch(person_class));
    for (uint32_t sort = 0; sort < SORTS; sort++) {
        const model *said = &models[person_at(number, person_class)][sort];
        require(view.answers[sort].answer == said->answer && view.answers[sort].time_us == said->time_us);
        require(view.answers[sort].text[31] == said->text);
        require(memcmp(view.answers[sort].language, said->language, 2) == 0);
        require(view.words[sort] == wanted_word(number, person_class, sort));
        require(consentbook_word(&settings, &box.book, &person, sorts[sort]) == view.words[sort]);
    }
}

static void check_book(void) {
    for (uint32_t number = 0; number < NUMBERS; number++) {
        for (uint8_t person_class = 0; person_class < 3; person_class++) check_person(number, person_class);
    }
    require(box.book.count == people && box.book.ignored == 0);
    require(memcmp(box.book.refused, refused, sizeof refused) == 0);
}

static void fold_wild(const uint8_t *data, size_t size, const ev_head *head) {
    consentbook_answered answered;
    consentbook_switched switched;
    consentbook_refused reason;
    consentbook_view view;
    consentbook_person person;
    if (size < sizeof switched) return;
    memcpy(&answered, data, sizeof answered);
    memcpy(&switched, data, sizeof switched);
    memcpy(&reason, data, sizeof reason);
    memcpy(&person, data, sizeof person);
    consentbook_book_on_answered(&box.book, head, &answered);
    consentbook_book_on_switched(&box.book, head, &switched);
    consentbook_book_on_refused(&box.book, head, &reason);
    consentbook_look(&settings, &box.book, &person, &view);
    require(view.words[0] <= CONSENTBOOK_ON && view.words[1] <= CONSENTBOOK_ON);
    require(box.book.count <= people + 1u);
}

static void clear_all(void) {
    uint32_t used = box.book.count < PEOPLE + 1u ? box.book.count : CONSENTBOOK_PERSONS_MOST;
    memset(box.book.entries, 0, used * sizeof box.book.entries[0]);
    memset(&box.book, 0, offsetof(consentbook_book, entries));
    memset(box.before, GUARD, sizeof box.before);
    memset(box.after, GUARD, sizeof box.after);
    memset(models, 0, sizeof models);
    memset(known, 0, sizeof known);
    memset(refused, 0, sizeof refused);
    memset(&settings, 0, sizeof settings);
    text_in_force = 0;
    people = 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ev_head head = {.time_us = consentbook_bench_t0};
    clear_all();
    for (size_t place = 0; place + OP_BYTES <= size && place < (size_t)OPS_MOST * OP_BYTES; place += OP_BYTES) {
        head.time_us++;
        if (data[place] % 4u == 0) change_settings(data + place);
        if (data[place] % 4u != 0) answer(data + place, &head);
        check_book();
    }
    fold_wild(data, size, &head);
    for (size_t index = 0; index < sizeof box.before; index++) require(box.before[index] == GUARD && box.after[index] == GUARD);
    return 0;
}
