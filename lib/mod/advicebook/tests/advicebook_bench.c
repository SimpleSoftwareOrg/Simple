#include <stdio.h>
#include <string.h>

#include "lib/mod/advicebook/tests/advicebook_bench.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 1048576, STEP_BYTES = 32768, NAMES = 1024, SHORT_NAME = 12 };

const int64_t advicebook_bench_t0 = 1798106400000000;
const int64_t advicebook_bench_day_us = 86400000000;

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static char numbered[NAMES][SHORT_NAME];
static advicebook_state bench_state;
static evtest_kit kit;

static const ev_entry *const bench_entries[] = {&advicebook_found_entry, &advicebook_made_entry, &advicebook_answered_entry,
                                                &advicebook_gone_entry};
static const ev_catalog *const bench_libraries[] = {&advicebook_library};
static const ev_catalog bench_catalog = {
    .name = "demo.shop", .scope = 1, .entries = bench_entries, .entry_count = 4, .libraries = bench_libraries, .library_count = 1};
static const ev_instance bench_instances[] = {
    {.module = &advicebook_module, .state = &bench_state, .state_bytes = sizeof bench_state}};
static const ev_subsystem bench_subsystem = {
    .name = "shop", .catalog = &bench_catalog, .instances = bench_instances, .instance_count = 1};
static const ev_kind_ref bench_inputs[] = {
    {.kind = ADVICEBOOK_BENCH_FOUND, .entry = &advicebook_found_entry},
    {.kind = ADVICEBOOK_BENCH_ANSWERED, .entry = &advicebook_answered_entry},
    {.kind = ADVICEBOOK_BENCH_GONE, .entry = &advicebook_gone_entry},
};

bool advicebook_bench_open(void) {
    evtest_config config = {.system_name = "demo", .subsystem = &bench_subsystem, .module = "advicebook.keep",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = 3};
    memset(&bench_state, 0, sizeof bench_state);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK &&
           evtest_kit_start(&kit, 1, advicebook_bench_t0) == EVTEST_OK;
}

bool advicebook_bench_restart(int64_t time_us) {
    return evtest_kit_refold(&kit) == EVTEST_OK && evtest_kit_start(&kit, 2, time_us) == EVTEST_OK;
}

evtest_kit *advicebook_bench_kit(void) {
    return &kit;
}

const advicebook_book *advicebook_bench_book(void) {
    return &bench_state.book;
}

advicebook_bench_advice advicebook_bench_usual(const char *screen, const char *element) {
    return (advicebook_bench_advice){
        .figures = {.opens = 1000, .sessions = 60, .uses = 10, .most_people_on_one_day = 12, .first_day = 20800,
                    .last_day = 20827, .days_used = 4, .kind = ADVICEBOOK_NOT_USED, .uses_known = ADVICEBOOK_USES_COUNTED,
                    .people_known = ADVICEBOOK_PEOPLE_COUNTED, .project = ADVICEBOOK_BENCH_PROJECT, .version = 41},
        .screen = screen,
        .element = element,
        .sentence = "990 of 1,000 opens did not need it. At most 12 people used it on one day, on 4 days."};
}

advicebook_bench_advice advicebook_bench_numbered(uint32_t index) {
    char *name = numbered[index % NAMES];
    (void)snprintf(name, SHORT_NAME, "button_%u", (unsigned)(index % NAMES));
    return advicebook_bench_usual("orders", name);
}

static uint32_t put_text(unsigned char *place, uint32_t used, const char *text, uint16_t *bytes) {
    uint16_t length = 0;
    while (used + length <= ADVICEBOOK_TEXT_MOST && text[length] != '\0') {
        memcpy(place + used + length, text + length, 1);
        length++;
    }
    *bytes = length;
    return used + length;
}

static uint32_t put_texts(unsigned char *tail, const advicebook_bench_advice *advice, advicebook_figures *figures) {
    uint32_t used;
    *figures = advice->figures;
    used = put_text(tail, 0, advice->screen, &figures->screen_bytes);
    used = put_text(tail, used, advice->element, &figures->element_bytes);
    return put_text(tail, used, advice->sentence, &figures->sentence_bytes);
}

advicebook_asking advicebook_bench_may_ask(const advicebook_bench_advice *advice, int64_t time_us) {
    static unsigned char text[ADVICEBOOK_TEXT_MOST + 1];
    advicebook_found event;
    ev_bytes tail = {.bytes = text};
    tail.len = put_texts(text, advice, &event.figures);
    return advicebook_may_ask(&bench_state.book, &event, tail, time_us);
}

static evtest_rc step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us};
    return evtest_kit_step(&kit, &event);
}

evtest_rc advicebook_bench_find(const advicebook_bench_advice *advice, int64_t time_us) {
    static _Alignas(8) unsigned char payload[ADVICEBOOK_FOUND_BYTES + ADVICEBOOK_TEXT_MOST + 1];
    advicebook_found event;
    uint32_t bytes = put_texts(payload + sizeof event, advice, &event.figures);
    memcpy(payload, &event, sizeof event);
    return step(ADVICEBOOK_BENCH_FOUND, payload, ADVICEBOOK_FOUND_BYTES + bytes, time_us);
}

evtest_rc advicebook_bench_fold_made(const advicebook_bench_advice *advice, uint64_t number) {
    static _Alignas(8) unsigned char payload[ADVICEBOOK_MADE_BYTES + ADVICEBOOK_TEXT_MOST + 1];
    evtest_event record = {.kind = ADVICEBOOK_BENCH_MADE, .payload = payload, .time_us = advicebook_bench_t0};
    ev_bytes tail = {.bytes = payload + ADVICEBOOK_MADE_BYTES};
    advicebook_found found;
    advicebook_made made;
    tail.len = put_texts(payload + ADVICEBOOK_MADE_BYTES, advice, &found.figures);
    made = advicebook_made_of(&found, tail, number);
    memcpy(payload, &made, sizeof made);
    record.len = ADVICEBOOK_MADE_BYTES + tail.len;
    return evtest_kit_fold(&kit, &record);
}

uint64_t advicebook_bench_made(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    advicebook_made made = {0};
    if (evtest_output_count(&kit.bench) != 1 || !evtest_output(&kit.bench, 0, &head, &payload)) return 0;
    if (head.kind != ADVICEBOOK_BENCH_MADE || head.len < sizeof made) return 0;
    memcpy(&made, payload, sizeof made);
    return made.number;
}

uint64_t advicebook_bench_ask(const advicebook_bench_advice *advice, int64_t time_us) {
    return advicebook_bench_find(advice, time_us) == EVTEST_OK ? advicebook_bench_made() : UINT64_MAX;
}

advicebook_answered advicebook_bench_word(uint64_t number, uint8_t answer) {
    return (advicebook_answered){.number = number, .person = ADVICEBOOK_BENCH_PERSON, .answer = answer};
}

evtest_rc advicebook_bench_send_answer(const advicebook_answered *event, int64_t time_us) {
    return step(ADVICEBOOK_BENCH_ANSWERED, event, ADVICEBOOK_ANSWERED_BYTES, time_us);
}

bool advicebook_bench_answer(uint64_t number, uint8_t answer, int64_t time_us) {
    const advicebook_answered event = advicebook_bench_word(number, answer);
    uint32_t refused = bench_state.book.refused;
    return advicebook_bench_send_answer(&event, time_us) == EVTEST_OK && bench_state.book.refused == refused;
}

bool advicebook_bench_gone(uint64_t number, uint8_t why) {
    const advicebook_gone event = {.number = number, .why = why};
    uint32_t refused = bench_state.book.refused;
    return step(ADVICEBOOK_BENCH_GONE, &event, ADVICEBOOK_GONE_BYTES, advicebook_bench_t0) == EVTEST_OK &&
           bench_state.book.refused == refused;
}

uint32_t advicebook_bench_count(uint8_t state) {
    static const advicebook_entry *list[ADVICEBOOK_KNOWN_MOST];
    return advicebook_list(&bench_state.book, state, list, ADVICEBOOK_KNOWN_MOST);
}
