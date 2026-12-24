#include <stdbool.h>
#include <string.h>

#include "lib/mod/switches/tests/switches_closed.h"

static void switch_off(switches_book *book, const switches_row *row) {
    ev_head head = {.time_us = INT64_MIN};
    switches_set event = {.state = SWITCHES_OFF, .name_bytes = row->name_bytes};
    ev_bytes tail = {.bytes = (const unsigned char *)row->name, .len = row->name_bytes};
    switches_book_on_set(book, &head, &event, tail);
}

static bool same(const switches_app *app, const switches_example *example, uint32_t *byte) {
    const unsigned char *before = example->answer;
    uint32_t bytes = app->run(app, example);
    uint32_t shorter = bytes < example->answer_bytes ? bytes : example->answer_bytes;
    *byte = 0;
    if (bytes > app->room) return false;
    while (*byte < shorter && app->answer[*byte] == before[*byte]) (*byte)++;
    return *byte == bytes && *byte == example->answer_bytes;
}

switches_proof switches_closed(const switches_app *app, core_str_t name, const switches_examples *examples,
                               switches_difference *difference) {
    const switches_entry *entry = switches_find(app->book, name);
    *difference = (switches_difference){0};
    if (entry == NULL || entry->absent) return SWITCHES_CLOSED_UNKNOWN_NAME;
    if (entry->row.starts != SWITCHES_STARTS_OFF) return SWITCHES_CLOSED_STARTS_ON;
    if (examples->count == 0) return SWITCHES_CLOSED_NO_EXAMPLE;
    switch_off(app->book, &entry->row);
    for (uint32_t index = 0; index < examples->count; index++) {
        difference->example = index;
        if (!same(app, &examples->list[index], &difference->byte)) return SWITCHES_CLOSED_DIFFERS;
    }
    *difference = (switches_difference){0};
    return SWITCHES_CLOSED_PROVEN;
}
