#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/fmt/factname/tests/factname_kit.h"

#define FACTNAME_KIT_EVENT "c1.l3.w12.s2.88413"
#define FACTNAME_KIT_SMALL "c1.l1.w0.s1.1"
#define FACTNAME_KIT_LARGE "c4294967295.l4294967295.w4294967295.s65535.18446744073709551615"

const factname_kit_name factname_kit_names[FACTNAME_KIT_NAMES] = {
    {FACTNAME_KIT_EVENT, "7c79afadb1ccd3642cd1a224e0bc72280b787b198985f684e9fa1107aceb5764",
     {.event = {.number = 88413, .cluster = 1, .list = 3, .writer = 12, .system = 2}}},
    {FACTNAME_KIT_SMALL, "cb86a32457090c74e0195ca31b9f5c2618c7362800abbda5acf469c2041e8684",
     {.event = {.number = 1, .cluster = 1, .list = 1, .writer = 0, .system = 1}}},
    {FACTNAME_KIT_LARGE, "20b04bc02edc2f7a54eba22966ae3bc3a1493f03c043aa4d639990a73614ffd3",
     {.event = {.number = UINT64_MAX, .cluster = UINT32_MAX, .list = UINT32_MAX, .writer = UINT32_MAX, .system = UINT16_MAX}}},
    {FACTNAME_KIT_EVENT "@p4.good.m2.b9f3c0a1", "b981758d266de77c0db6934df63d04e261fe1c7930a18c62d7fabef75a217f9a",
     {.event = {.number = 88413, .cluster = 1, .list = 3, .writer = 12, .system = 2},
      .boot = 166969505, .project = 4, .machine = 2, .line = FACTNAME_GOOD}},
    {FACTNAME_KIT_SMALL "@p1.latest.m0.b0", "83fc9bbbbcf27ae5fe72643d41fbdee806797807e12582427ab0cae987b504ee",
     {.event = {.number = 1, .cluster = 1, .list = 1, .writer = 0, .system = 1}, .project = 1, .line = FACTNAME_LATEST}},
    {FACTNAME_KIT_EVENT "@p4.change77.m23.b10", "bd6cb5430c8884fc5b050c807cf8811088352b06cbfd20ded074ee63159ef075",
     {.event = {.number = 88413, .cluster = 1, .list = 3, .writer = 12, .system = 2},
      .change = 77, .boot = 16, .project = 4, .machine = 23, .line = FACTNAME_CHANGE}},
    {FACTNAME_KIT_LARGE "@p4294967295.change18446744073709551615.m65535.bffffffffffffffff",
     "848104cf8a3396842f95ad1794ec96fe1fd87614e74a4dee6343cd511f156038",
     {.event = {.number = UINT64_MAX, .cluster = UINT32_MAX, .list = UINT32_MAX, .writer = UINT32_MAX, .system = UINT16_MAX},
      .change = UINT64_MAX, .boot = UINT64_MAX, .project = UINT32_MAX, .machine = UINT16_MAX, .line = FACTNAME_CHANGE}},
};

void factname_kit_event_text(char text[FACTNAME_TEXT_BYTES], const factname_event *event) {
    (void)snprintf(text, FACTNAME_TEXT_BYTES, "c%" PRIu32 ".l%" PRIu32 ".w%" PRIu32 ".s%" PRIu32 ".%" PRIu64, event->cluster,
                   event->list, event->writer, event->system, event->number);
}

void factname_kit_run_text(char text[FACTNAME_TEXT_BYTES], const factname_run *run) {
    char line[FACTNAME_KIT_HEX_BYTES] = "latest";
    size_t used;
    if (run->line == FACTNAME_GOOD) (void)snprintf(line, sizeof line, "good");
    if (run->line == FACTNAME_CHANGE) (void)snprintf(line, sizeof line, "change%" PRIu64, run->change);
    factname_kit_event_text(text, &run->event);
    used = strlen(text);
    (void)snprintf(text + used, FACTNAME_TEXT_BYTES - used, "@p%" PRIu32 ".%s.m%" PRIu32 ".b%" PRIx64, run->project, line, run->machine,
                   run->boot);
}

bool factname_kit_event_good(const factname_event *event) {
    return event->cluster > 0u && event->list > 0u && event->system > 0u && event->system < 65536u && event->number > 0u;
}

bool factname_kit_run_good(const factname_run *run) {
    bool change = run->line == FACTNAME_CHANGE && run->change > 0u;
    bool named = (run->line == FACTNAME_LATEST || run->line == FACTNAME_GOOD) && run->change == 0u;
    return factname_kit_event_good(&run->event) && run->project > 0u && run->machine < 65536u && (change || named);
}

bool factname_kit_event_same(const factname_event *left, const factname_event *right) {
    return left->cluster == right->cluster && left->list == right->list && left->writer == right->writer
        && left->system == right->system && left->number == right->number;
}

bool factname_kit_run_same(const factname_run *left, const factname_run *right) {
    return factname_kit_event_same(&left->event, &right->event) && left->project == right->project && left->line == right->line
        && left->change == right->change && left->machine == right->machine && left->boot == right->boot;
}

bool factname_kit_event_refused(core_str_t text) {
    static const factname_event zeros;
    factname_event event = factname_kit_names[0].run.event;
    return !factname_event_read(text, &event) && memcmp(&event, &zeros, sizeof zeros) == 0;
}

bool factname_kit_run_refused(core_str_t text) {
    static const factname_run zeros;
    factname_run run = factname_kit_names[FACTNAME_KIT_EVENTS].run;
    return !factname_run_read(text, &run) && memcmp(&run, &zeros, sizeof zeros) == 0;
}

void factname_kit_hex(char text[FACTNAME_KIT_HEX_BYTES], const uint8_t key[FACTNAME_KEY_BYTES]) {
    for (size_t place = 0; place < FACTNAME_KEY_BYTES; place++) {
        (void)snprintf(text + 2u * place, 3, "%02x", key[place]);
    }
}
