#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 8388608, STEP_BYTES = 32768, CHECKED_DAY = 20800, REFERENCE = 0x33, PERSONS = 100,
       SIGNS_BEFORE = 3 };

const int64_t consentbook_bench_t0 = 1798106400000000;
const consentbook_person consentbook_bench_waiter = {.number = 7, .person_class = CONSENTBOOK_STAFF};
const consentbook_person consentbook_bench_visitor = {.number = 8, .person_class = CONSENTBOOK_GUEST};
const consentbook_lists consentbook_bench_no_lists = {.in_force = {.ptr = NULL}};

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static consentgiven_state bench_initial;
static consentgiven_state bench_given;
static consentbook_state bench_state;
static evtest_kit kit;

static const ev_entry *const bench_entries[] = {&consentbook_wanted_entry, &consentbook_answered_entry, &consentbook_refused_entry,
                                                &consentbook_switched_entry, &consentbook_forgotten_entry};
static const ev_catalog *const bench_libraries[] = {&consentbook_library};
static const ev_catalog bench_catalog = {
    .name = "demo.shop", .scope = 1, .entries = bench_entries, .entry_count = 5, .libraries = bench_libraries, .library_count = 1};
static const ev_instance bench_instances[] = {
    {.module = &consentgiven_module, .state = &bench_given, .initial = &bench_initial, .state_bytes = sizeof bench_given},
    {.module = &consentbook_module, .state = &bench_state, .state_bytes = sizeof bench_state}};
static const ev_subsystem bench_subsystem = {
    .name = "shop", .catalog = &bench_catalog, .instances = bench_instances, .instance_count = 2};
static const ev_kind_ref bench_inputs[] = {{.kind = CONSENTBOOK_BENCH_WANTED, .entry = &consentbook_wanted_entry},
                                           {.kind = CONSENTBOOK_BENCH_FORGOTTEN, .entry = &consentbook_forgotten_entry}};

consentbook_settings consentbook_bench_settings(uint8_t word, uint8_t text) {
    consentbook_settings settings = {.persons_most = PERSONS, .staff = {.word = word}, .guest = {.checked_day = CHECKED_DAY, .word = word}};
    memset(settings.text, text, sizeof settings.text);
    memset(settings.guest.reference, REFERENCE, sizeof settings.guest.reference);
    return settings;
}

bool consentbook_bench_open(const consentbook_settings *settings) {
    evtest_config config = {.system_name = "demo", .subsystem = &bench_subsystem, .module = "consentbook.keep",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = 2};
    bench_initial.settings = *settings;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK &&
           evtest_kit_start(&kit, 1, consentbook_bench_t0) == EVTEST_OK;
}

bool consentbook_bench_restart(const consentbook_settings *settings) {
    bench_initial.settings = *settings;
    return evtest_kit_refold(&kit) == EVTEST_OK && evtest_kit_start(&kit, 2, consentbook_bench_t0) == EVTEST_OK;
}

bool consentbook_bench_resume(const consentbook_settings *settings, const consentbook_book *saved) {
    return consentbook_bench_open(settings) && evtest_kit_preset(&kit, "consentbook.book", saved, sizeof *saved) == EVTEST_OK &&
           evtest_kit_start(&kit, 2, consentbook_bench_t0) == EVTEST_OK;
}

evtest_kit *consentbook_bench_kit(void) {
    return &kit;
}

const consentbook_book *consentbook_bench_book(void) {
    return &bench_state.book;
}

consentbook_wanted consentbook_bench_asked(const consentbook_person *person, uint8_t sorts, uint8_t answer, uint8_t text) {
    consentbook_wanted event = {.person = person->number, .person_class = person->person_class, .sorts = sorts, .answer = answer};
    memset(event.text, text, sizeof event.text);
    return event;
}

static uint8_t outcome(const consentbook_wanted *event) {
    ev_head head;
    const unsigned char *payload = NULL;
    consentbook_refused refused = {0};
    if (evtest_output_count(&kit.bench) != 1 || !evtest_output(&kit.bench, 0, &head, &payload)) return CONSENTBOOK_BENCH_NOTHING;
    if (head.kind == CONSENTBOOK_BENCH_ANSWERED && head.len == sizeof *event) {
        return memcmp(payload, event, sizeof *event) == 0 ? CONSENTBOOK_TAKEN : CONSENTBOOK_BENCH_NOTHING;
    }
    if (head.kind != CONSENTBOOK_BENCH_REFUSED || head.len != sizeof refused) return CONSENTBOOK_BENCH_NOTHING;
    memcpy(&refused, payload, sizeof refused);
    return refused.why == CONSENTBOOK_TAKEN ? CONSENTBOOK_BENCH_NOTHING : refused.why;
}

uint8_t consentbook_bench_send(const consentbook_wanted *event, int64_t time_us) {
    evtest_event record = {.kind = CONSENTBOOK_BENCH_WANTED, .len = sizeof *event, .payload = event, .time_us = time_us};
    return evtest_kit_step(&kit, &record) == EVTEST_OK ? outcome(event) : CONSENTBOOK_BENCH_NOTHING;
}

uint8_t consentbook_bench_say(const consentbook_person *person, uint8_t sorts, uint8_t answer, uint8_t text) {
    const consentbook_wanted event = consentbook_bench_asked(person, sorts, answer, text);
    return consentbook_bench_send(&event, consentbook_bench_t0);
}

uint8_t consentbook_bench_word_with(const consentbook_person *person, uint8_t sort, const consentbook_lists *lists) {
    const consentbook_reading from = {.settings = &bench_given.settings, .book = &bench_state.book, .lists = *lists};
    return consentbook_word(&from, person, sort);
}

uint8_t consentbook_bench_word(const consentbook_person *person, uint8_t sort) {
    return consentbook_bench_word_with(person, sort, &consentbook_bench_no_lists);
}

bool consentbook_bench_forget(const consentbook_person *person) {
    const consentbook_forgotten event = {.person = person->number, .person_class = person->person_class};
    const evtest_event record = {
        .kind = CONSENTBOOK_BENCH_FORGOTTEN, .len = sizeof event, .payload = &event, .time_us = consentbook_bench_t0};
    return evtest_kit_step(&kit, &record) == EVTEST_OK && evtest_output_count(&kit.bench) == 0;
}

void consentbook_bench_seal(consentbook_bench_sheet *sheet) {
    if (!sha256_of(sheet->signs, sheet->length, sheet->digest)) abort();
}

void consentbook_bench_add_line(consentbook_bench_sheet *sheet, const char *language, char digit) {
    char *line = sheet->signs + sheet->length;
    if (sheet->length + CONSENTBOOK_BENCH_LINE_BYTES > CONSENTBOOK_BENCH_SHEET_BYTES) return;
    memcpy(line, language, CONSENTBOOK_LANGUAGE_BYTES);
    line[CONSENTBOOK_LANGUAGE_BYTES] = ' ';
    memset(line + SIGNS_BEFORE, digit, CONSENTBOOK_BENCH_LINE_BYTES - SIGNS_BEFORE - 1);
    line[CONSENTBOOK_BENCH_LINE_BYTES - 1] = '\n';
    sheet->length += CONSENTBOOK_BENCH_LINE_BYTES;
    consentbook_bench_seal(sheet);
}

core_str_t consentbook_bench_list(const consentbook_bench_sheet *sheet) {
    return (core_str_t){.ptr = sheet->signs, .len = sheet->length};
}

uint32_t consentbook_bench_switched(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (evtest_output(&kit.bench, index, &head, &payload) && head.kind == CONSENTBOOK_BENCH_SWITCHED) found++;
    }
    return found;
}
