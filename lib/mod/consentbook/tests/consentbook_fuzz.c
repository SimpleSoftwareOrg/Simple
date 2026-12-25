#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { NUMBERS = 24, SORTS = 2, OP_BYTES = 6, OPS_MOST = 60, GUARD = 0xA5, TEXTS = 5, KINDS = 5, NOT_KNOWN = 2, PEOPLE = 3 * NUMBERS };

typedef struct model {
    int64_t time_us;
    uint8_t answer;
    uint8_t text;
    uint8_t language;
} model;

typedef struct guarded {
    unsigned char before[8];
    consentbook_book book;
    unsigned char after[8];
} guarded;

static const char languages[4][2] = {{'b', 'g'}, {'e', 'n'}, {'B', '1'}, {'a', '\0'}};
static const char words[TEXTS][2] = {{'\0', '\0'}, {'1', '2'}, {'1', '3'}, {'4', '2'}, {'1', '\0'}};
static consentbook_bench_sheet sheets[TEXTS];
static const uint8_t table[3][3] = {{0, 0, 0}, {1, 2, 0}, {2, 2, 0}};
static model models[PEOPLE][SORTS];
static bool known[PEOPLE];
static uint32_t people;
static uint32_t ignored;
static uint32_t refused[CONSENTBOOK_REASONS];
static consentbook_settings settings;
static uint8_t text_in_force;
static uint8_t handed;
static guarded box;
static consentbook_reading wild;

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

static bool words_stay(const model *said) {
    char before;
    if (said->text == text_in_force) return true;
    if (handed != 0 || said->language == NOT_KNOWN) return false;
    before = words[said->text][said->language];
    return before != '\0' && before == words[text_in_force][said->language];
}

static consentbook_lists lists_for(const model *said) {
    const core_str_t none = {.ptr = NULL};
    const core_str_t now = consentbook_bench_list(&sheets[text_in_force]);
    const core_str_t first = consentbook_bench_list(&sheets[said[0].text]);
    const core_str_t second = consentbook_bench_list(&sheets[said[1].text]);
    if (handed == 1) return (consentbook_lists){.in_force = now, .answered = {none, none}};
    if (handed == 2) return (consentbook_lists){.in_force = none, .answered = {first, second}};
    if (handed == 3) return (consentbook_lists){.in_force = first, .answered = {now, now}};
    return (consentbook_lists){.in_force = now, .answered = {first, second}};
}

static uint8_t wanted_word(uint32_t number, uint8_t person_class, uint32_t sort) {
    const model *said = &models[person_at(number, person_class)][sort];
    uint8_t column = said->answer;
    if (column == CONSENTBOOK_YES && !words_stay(said)) column = 0;
    return may_enter(number, person_class) ? table[wanted_switch(person_class)][column] : CONSENTBOOK_OFF;
}

static uint8_t wanted_reason(const consentbook_wanted *event, uint8_t text) {
    if (event->person == 0 || event->person_class == 0) return CONSENTBOOK_UNKNOWN_PERSON;
    if (event->answer == CONSENTBOOK_YES && wanted_switch(event->person_class) == 0) return CONSENTBOOK_SWITCH_OFF;
    if (event->answer == CONSENTBOOK_YES && (text_in_force == 0 || text != text_in_force)) {
        return CONSENTBOOK_TEXT_NOT_IN_FORCE;
    }
    return may_enter(event->person, event->person_class) ? CONSENTBOOK_TAKEN : CONSENTBOOK_FULL;
}

static void keep(const consentbook_wanted *event, const model *said) {
    uint32_t place = person_at(event->person, event->person_class);
    people += known[place] ? 0u : 1u;
    known[place] = true;
    for (uint32_t sort = 0; sort < SORTS; sort++) {
        if ((event->sorts >> sort & 1u) == 0) continue;
        models[place][sort] = *said;
    }
}

static void answer(const uint8_t *code, const ev_head *head) {
    const uint32_t language = code[0] / KINDS % 4u;
    const uint8_t text = code[5] % TEXTS;
    const consentbook_person person = {.number = code[1] % NUMBERS, .person_class = code[2] % 3u};
    consentbook_wanted content = consentbook_bench_asked(&consentbook_bench_waiter, code[3] % 5u, code[4] % 4u, 0);
    model said = {.time_us = head->time_us, .answer = content.answer, .text = text, .language = NOT_KNOWN};
    static consentbook_wanted event;
    static consentbook_answered answered;
    consentbook_refused reason = {0};
    bool good = person.person_class != 0 && content.sorts >= 1 && content.sorts <= 3 && content.answer >= 1 && content.answer <= 2;
    memcpy(content.language, languages[language], 2);
    memcpy(content.text, sheets[text].digest, sizeof content.text);
    if (language < NOT_KNOWN) said.language = language == 0 ? 0 : 1;
    require(consentbook_wanted_of(&person, &content, &event) == good);
    require(event.person == person.number && event.person_class == person.person_class);
    if (!good) return;
    reason.why = consentbook_judge(&settings, &box.book, &event);
    require(reason.why == wanted_reason(&event, text));
    if (reason.why != CONSENTBOOK_TAKEN) {
        consentbook_book_on_refused(&box.book, head, &reason);
        refused[reason.why - 1]++;
        return;
    }
    answered = consentbook_answered_of(&event);
    require(memcmp(&answered, &event, sizeof answered) == 0);
    consentbook_book_on_answered(&box.book, head, &answered);
    keep(&event, &said);
}

static void change_settings(const uint8_t *code) {
    static const uint32_t days[] = {0, 1, 2932896, 2932897};
    text_in_force = code[1] % TEXTS;
    handed = code[0] / KINDS % 4u;
    memcpy(settings.text, sheets[text_in_force].digest, sizeof settings.text);
    settings.persons_most = code[2] % 60u;
    settings.staff.word = code[3] % 5u;
    settings.guest.word = code[4] % 5u;
    settings.guest.checked_day = days[code[5] % 4u];
    settings.guest.reference[0] = code[5] / 4u % 4u;
}

static void forget(const uint8_t *code, const ev_head *head) {
    const consentbook_forgotten event = {.person = code[1] % NUMBERS, .person_class = code[2] % 2u + 1u};
    const uint32_t place = person_at(event.person, event.person_class);
    consentbook_book_on_forgotten(&box.book, head, &event);
    ignored += event.person == 0 ? 1u : 0u;
    people -= known[place] ? 1u : 0u;
    known[place] = false;
    memset(models[place], 0, sizeof models[place]);
}

static bool same_language(const char *kept, const model *said) {
    static const char none[2] = {0};
    const bool named = said->answer != 0 && said->language != NOT_KNOWN;
    return memcmp(kept, named ? languages[said->language] : none, 2) == 0;
}

static void check_person(uint32_t number, uint8_t person_class) {
    static const uint8_t sorts[SORTS] = {CONSENTBOOK_USE, CONSENTBOOK_TAPS};
    const consentbook_person person = {.number = number, .person_class = person_class};
    const consentbook_reading from = {
        .settings = &settings, .book = &box.book, .lists = lists_for(models[person_at(number, person_class)])};
    consentbook_view view;
    consentbook_look(&from, &person, &view);
    require(view.switch_word == wanted_switch(person_class));
    for (uint32_t sort = 0; sort < SORTS; sort++) {
        const model *said = &models[person_at(number, person_class)][sort];
        require(view.answers[sort].answer == said->answer && view.answers[sort].time_us == said->time_us);
        require(memcmp(view.answers[sort].text, sheets[said->text].digest, CONSENTBOOK_DIGEST_BYTES) == 0);
        require(same_language(view.answers[sort].language, said));
        require(view.words[sort] == wanted_word(number, person_class, sort));
        require(consentbook_word(&from, &person, sorts[sort]) == view.words[sort]);
    }
}

static void check_book(void) {
    static const consentbook_entry none[PEOPLE];
    for (uint32_t number = 0; number < NUMBERS; number++) {
        for (uint8_t person_class = 0; person_class < 3; person_class++) check_person(number, person_class);
    }
    require(box.book.count == people && box.book.ignored == ignored);
    require(memcmp(box.book.entries + people, none, (PEOPLE - people) * sizeof none[0]) == 0);
    require(memcmp(box.book.refused, refused, sizeof refused) == 0);
}

static void fold_wild(const uint8_t *data, size_t size, const ev_head *head) {
    static consentbook_answered answered;
    static consentbook_switched switched;
    static consentbook_refused reason;
    static consentbook_forgotten forgotten;
    static consentbook_view view;
    static consentbook_person person;
    wild = (consentbook_reading){.settings = &settings, .book = &box.book};
    if (size < sizeof switched) return;
    memcpy(&answered, data, sizeof answered);
    memcpy(&switched, data, sizeof switched);
    memcpy(&reason, data, sizeof reason);
    memcpy(&person, data, sizeof person);
    memcpy(&forgotten, data + 8, sizeof forgotten);
    consentbook_book_on_answered(&box.book, head, &answered);
    consentbook_book_on_switched(&box.book, head, &switched);
    consentbook_book_on_refused(&box.book, head, &reason);
    consentbook_book_on_forgotten(&box.book, head, &forgotten);
    consentbook_look(&wild, &person, &view);
    require(view.words[0] <= CONSENTBOOK_ON && view.words[1] <= CONSENTBOOK_ON);
    require(box.book.count <= people + 1u);
}

static void read_wild_lists(const uint8_t *data, size_t size, const ev_head *head) {
    const size_t half = size / 2;
    const core_str_t before = {.ptr = (const char *)data, .len = half};
    const core_str_t now = {.ptr = (const char *)data + half, .len = size - half};
    const consentbook_person person = {.number = 1, .person_class = CONSENTBOOK_STAFF};
    static consentbook_answered event = {.person = 1, .person_class = CONSENTBOOK_STAFF, .sorts = CONSENTBOOK_USE_AND_TAPS,
                                         .answer = CONSENTBOOK_YES, .language = {'b', 'g'}};
    wild = (consentbook_reading){.settings = &settings, .book = &box.book, .lists = {.in_force = now, .answered = {before, before}}};
    if (size < 2) return;
    require(sha256_of(before.ptr, before.len, event.text) && sha256_of(now.ptr, now.len, settings.text));
    settings.staff.word = CONSENTBOOK_ASK;
    consentbook_book_on_answered(&box.book, head, &event);
    if (consentbook_word(&wild, &person, CONSENTBOOK_USE) != CONSENTBOOK_ON) return;
    if (memcmp(event.text, settings.text, sizeof event.text) == 0) return;
    require(half % CONSENTBOOK_BENCH_LINE_BYTES == 0 && now.len % CONSENTBOOK_BENCH_LINE_BYTES == 0);
}

static void write_sheets(void) {
    if (sheets[1].length != 0) return;
    for (uint32_t text = 1; text < TEXTS; text++) {
        consentbook_bench_add_line(&sheets[text], "bg", words[text][0]);
        if (text == 2) consentbook_bench_add_line(&sheets[text], "de", '5');
        if (words[text][1] != '\0') consentbook_bench_add_line(&sheets[text], "en", words[text][1]);
    }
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
    handed = 0;
    people = 0;
    ignored = 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ev_head head = {.time_us = consentbook_bench_t0};
    write_sheets();
    clear_all();
    for (size_t place = 0; place + OP_BYTES <= size && place < (size_t)OPS_MOST * OP_BYTES; place += OP_BYTES) {
        head.time_us++;
        if (data[place] % KINDS == 0) change_settings(data + place);
        if (data[place] % KINDS == 1) forget(data + place, &head);
        if (data[place] % KINDS > 1) answer(data + place, &head);
        check_book();
    }
    fold_wild(data, size, &head);
    read_wild_lists(data, size, &head);
    for (size_t index = 0; index < sizeof box.before; index++) require(box.before[index] == GUARD && box.after[index] == GUARD);
    return 0;
}
