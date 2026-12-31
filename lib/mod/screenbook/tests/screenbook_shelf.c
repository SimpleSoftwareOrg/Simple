#include <string.h>

#include "lib/mod/screenbook/tests/screenbook_shelf.h"
#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 33554432, STEP_BYTES = 65536, PAYLOAD_BYTES = 40 + 40 + 200 + SCREENBOOK_TEXT_BYTES };

const int64_t shelf_t0 = 1798106400000000;

static _Alignas(8) unsigned char shelf_area[AREA_BYTES];
static _Alignas(8) unsigned char shelf_journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char shelf_payload[PAYLOAD_BYTES];
static screenbook_state shelf_state;
static screenbook_book shelf_before;
static evtest_kit kit;

static const ev_entry *const shelf_entries[] = {&screenbook_tried_entry, &screenbook_kept_entry, &screenbook_dropped_entry};
static const ev_catalog *const shelf_libraries[] = {&screenbook_library};
static const ev_catalog shelf_catalog = {.name = "demo.shelf", .scope = SHELF_SCOPE, .entries = shelf_entries, .entry_count = 3,
                                         .libraries = shelf_libraries, .library_count = 1};
static const ev_instance shelf_instances[] = {
    {.module = &screenbook_module, .state = &shelf_state, .state_bytes = sizeof shelf_state},
};
static const ev_subsystem shelf_subsystem = {
    .name = "shelf", .catalog = &shelf_catalog, .instances = shelf_instances, .instance_count = 1};
static const ev_kind_ref shelf_inputs[] = {
    {SHELF_TRIED, &screenbook_tried_entry}, {SHELF_KEPT, &screenbook_kept_entry}, {SHELF_DROPPED, &screenbook_dropped_entry}};

bool shelf_open(void) {
    evtest_config config = {.system_name = "demo", .subsystem = &shelf_subsystem, .module = "screenbook.keep",
                            .area = shelf_area, .area_bytes = sizeof shelf_area};
    evtest_kit_config extra = {.journal = shelf_journal, .journal_bytes = sizeof shelf_journal, .step_bytes = STEP_BYTES,
                               .inputs = shelf_inputs, .input_count = 3};
    memset(&shelf_state, 0, sizeof shelf_state);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && evtest_kit_start(&kit, 1, shelf_t0) == EVTEST_OK;
}

evtest_kit *shelf_kit(void) {
    return &kit;
}

const screenbook_book *shelf_book(void) {
    return &shelf_state.book;
}

bool shelf_same_again(void) {
    memcpy(&shelf_before, &shelf_state.book, sizeof shelf_before);
    memset(&shelf_state, 0, sizeof shelf_state);
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(&shelf_before, &shelf_state.book, sizeof shelf_before) == 0;
}

static uint32_t put_words(unsigned char *place, const char *words) {
    uint32_t bytes = words == NULL ? 0 : testfit_u32(strlen(words));
    if (bytes != 0) memcpy(place, words, bytes);
    return bytes;
}

uint32_t shelf_put(unsigned char *payload, const void *event, uint32_t bytes, const shelf_words *words) {
    memcpy(payload, event, bytes);
    bytes += put_words(payload + bytes, words->name);
    bytes += put_words(payload + bytes, words->reason);
    return bytes + put_words(payload + bytes, words->text);
}

static uint16_t length_of(const char *words) {
    return words == NULL ? 0 : testfit_u16(strlen(words));
}

static bool step(uint16_t kind, uint32_t bytes) {
    uint32_t refused = shelf_state.book.refused;
    evtest_event event = {.kind = kind, .len = bytes, .payload = shelf_payload, .time_us = shelf_t0 + (int64_t)evtest_next_seq(&kit.bench)};
    return evtest_kit_step(&kit, &event) == EVTEST_OK && shelf_state.book.refused == refused;
}

bool shelf_tried(const screenbook_tried *event, const shelf_words *words) {
    screenbook_tried whole = *event;
    whole.name_bytes = length_of(words->name);
    whole.reason_bytes = length_of(words->reason);
    whole.text_bytes = length_of(words->text);
    return step(SHELF_TRIED, shelf_put(shelf_payload, &whole, sizeof whole, words));
}

bool shelf_kept(const screenbook_kept *event, const shelf_words *words) {
    screenbook_kept whole = *event;
    whole.name_bytes = length_of(words->name);
    whole.reason_bytes = length_of(words->reason);
    whole.text_bytes = length_of(words->text);
    return step(SHELF_KEPT, shelf_put(shelf_payload, &whole, sizeof whole, words));
}

bool shelf_dropped(const screenbook_dropped *event, const shelf_words *words) {
    screenbook_dropped whole = *event;
    whole.name_bytes = length_of(words->name);
    whole.reason_bytes = length_of(words->reason);
    return step(SHELF_DROPPED, shelf_put(shelf_payload, &whole, sizeof whole, words));
}

uint32_t shelf_try(uint8_t kind, const char *name, const char *text) {
    screenbook_tried event = {.standard = 77, .number = screenbook_next_number(shelf_book()), .made_from = shelf_number(kind, name),
                              .person = SHELF_OWNER, .kind = kind, .doer = SCREENBOOK_BY_AGENT};
    return shelf_tried(&event, &(shelf_words){name, "a try", text}) ? event.number : 0;
}

bool shelf_keep(uint8_t kind, const char *name, uint32_t number) {
    static char text[SCREENBOOK_TEXT_BYTES + 1];
    screenbook_found found;
    screenbook_kept event = {.standard = 77, .number = number, .seen = shelf_number(kind, name), .person = SHELF_OWNER, .kind = kind,
                             .doer = SCREENBOOK_BY_AGENT, .how = SCREENBOOK_KEPT_TRY};
    if (!screenbook_a_version(shelf_book(), number, &found)) return false;
    event.how = found.version->kept ? SCREENBOOK_KEPT_AGAIN : SCREENBOOK_KEPT_TRY;
    event.made_from = found.version->made_from;
    memcpy(text, found.text.ptr, found.text.len);
    text[found.text.len] = '\0';
    return shelf_kept(&event, &(shelf_words){name, "it reads better", text});
}

bool shelf_take_out(uint8_t kind, const char *name) {
    screenbook_dropped event = {.number = shelf_number(kind, name), .person = SHELF_OWNER, .kind = kind, .doer = SCREENBOOK_BY_HAND,
                                .what = SCREENBOOK_DROPPED_STORED};
    return shelf_dropped(&event, &(shelf_words){name, "not needed", NULL});
}

bool shelf_forget(uint8_t kind, const char *name, uint32_t number) {
    screenbook_dropped event = {.number = number, .person = SHELF_OWNER, .kind = kind, .doer = SCREENBOOK_BY_HAND, .what = SCREENBOOK_DROPPED_EARLIER};
    return shelf_dropped(&event, &(shelf_words){.name = name});
}

uint32_t shelf_number(uint8_t kind, const char *name) {
    const screenbook_document *document =
        screenbook_document_of(shelf_book(), &(screenbook_name){.name = core_str_from_cstr(name), .kind = kind});
    return document == NULL ? 0 : document->current;
}

bool shelf_shows(uint8_t kind, const char *name, const char *text) {
    screenbook_found found;
    bool stands = screenbook_now(shelf_book(), &(screenbook_name){.name = core_str_from_cstr(name), .kind = kind}, &found);
    return text == NULL ? !stands : stands && core_str_eq(found.text, core_str_from_cstr(text));
}
