#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/relroute/relroute.h"

enum { ROWS = 3, FIELDS = RELROUTE_PROPERTIES + 1, KINDS = 4, ROOM = 64, NEAR = 72, WIDTHS = 12, BYTE_BITS = 8 };

typedef struct fuzz_input {
    uint64_t release;
    uint64_t always;
    uint64_t value;
    uint32_t property;
    uint32_t parts;
    uint32_t switches;
    uint16_t kinds[ROWS + 1];
    uint16_t offsets[ROWS][FIELDS];
    uint16_t widths[ROWS][FIELDS];
} fuzz_input;

static fuzz_input g_input;
static unsigned char g_room[ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static relroute_field field_of(uint32_t row, uint32_t place) {
    bool wild = (g_input.switches & 1u) != 0;
    uint16_t offset = g_input.offsets[row][place];
    uint16_t width = g_input.widths[row][place];
    if (wild) return (relroute_field){offset, width};
    return (relroute_field){(uint16_t)(offset % NEAR), (uint16_t)(width % WIDTHS)};
}

static relroute_row row_of(uint32_t row) {
    relroute_row made = {.kind = (uint16_t)(g_input.kinds[row] % KINDS), .customer = field_of(row, 0)};
    for (uint32_t index = 0; index < RELROUTE_PROPERTIES; index++) made.properties[index] = field_of(row, index + 1);
    return made;
}

static bool plain_field(relroute_field field, const relroute_event *event, uint64_t *number) {
    uint64_t worth = 1;
    *number = 0;
    if (field.width == 0) return true;
    if (field.width != 1 && field.width != 2 && field.width != 4 && field.width != 8) return false;
    if ((uint64_t)field.offset + field.width > event->length) return false;
    for (uint32_t index = 0; index < field.width; index++) {
        *number += event->bytes[field.offset + index] * worth;
        worth <<= BYTE_BITS;
    }
    return true;
}

static relroute_reading plain_key(const relroute_table *table, const relroute_event *event, relroute_known *known) {
    uint32_t found = 0;
    bool right = true;
    memset(known, 0, sizeof *known);
    while (found < table->count && table->rows[found].kind != event->kind) found++;
    if (found == table->count) return RELROUTE_NO_ROW;
    right = plain_field(table->rows[found].customer, event, &known->customer) && right;
    for (uint32_t index = 0; index < RELROUTE_PROPERTIES; index++) {
        right = plain_field(table->rows[found].properties[index], event, &known->properties[index]) && right;
    }
    if (!right) memset(known, 0, sizeof *known);
    return right ? RELROUTE_READ : RELROUTE_REFUSED;
}

static bool is_new(relroute_share share, const relroute_known *known) {
    return relroute_version_of(&share, known) == RELROUTE_NEW;
}

static void require_growth(relroute_share share, const relroute_known *known) {
    bool before = is_new(share, known);
    relroute_share larger = share;
    larger.parts = share.parts + 1u;
    require(!before || is_new(larger, known));
    larger.parts = RELROUTE_WHOLE;
    require(is_new(larger, known) == (share.all || known->customer != 0));
    larger.all = true;
    require(is_new(larger, known));
}

static void require_reasons(relroute_share share, const relroute_known *known) {
    relroute_share parts_only = {.release = share.release, .parts = share.parts};
    bool there = known->customer != 0;
    bool person = there && known->customer == share.always;
    bool country = there && share.value != 0 && share.property < RELROUTE_PROPERTIES;
    country = country && known->properties[share.property] == share.value;
    require(is_new(share, known) == (share.all || person || country || is_new(parts_only, known)));
}

static void route(const relroute_known *known) {
    relroute_share share = {
        .release = g_input.release,
        .always = g_input.always,
        .value = g_input.value,
        .property = g_input.property % FIELDS,
        .parts = g_input.parts % (RELROUTE_WHOLE + 1u),
        .all = (g_input.switches & 2u) != 0,
    };
    if ((g_input.switches & 4u) != 0) share.always = known->customer;
    if ((g_input.switches & 8u) != 0) share.value = known->properties[share.property % RELROUTE_PROPERTIES];
    require_growth(share, known);
    require_reasons(share, known);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t head = size < sizeof g_input ? size : sizeof g_input;
    size_t rest = size - head < ROOM ? size - head : ROOM;
    relroute_row rows[ROWS];
    relroute_table table = {rows, ROWS};
    relroute_event event = {g_room + (ROOM - rest), (uint32_t)rest, 0};
    relroute_known known;
    relroute_known plain;
    memset(&g_input, 0, sizeof g_input);
    if (head > 0) memcpy(&g_input, data, head);
    if (rest > 0) memcpy(g_room + (ROOM - rest), data + head, rest);
    for (uint32_t index = 0; index < ROWS; index++) rows[index] = row_of(index);
    event.kind = (uint16_t)(g_input.kinds[ROWS] % KINDS);
    memset(&known, UINT8_MAX, sizeof known);
    require(relroute_key(&table, &event, &known) == plain_key(&table, &event, &plain));
    require(memcmp(&known, &plain, sizeof known) == 0);
    route(&known);
    return 0;
}
