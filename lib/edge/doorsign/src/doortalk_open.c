#include <string.h>

#include "lib/base/core/units.h"
#include "lib/edge/doorsign/doortalk.h"

static const int64_t life_us = (int64_t)DOORTALK_MINUTES * CORE_SECONDS_PER_MINUTE * CORE_MICROS_PER_SECOND;

int64_t doortalk_open_end(int64_t now_us) { return now_us > INT64_MAX - life_us ? INT64_MAX : now_us + life_us; }

static bool row_good(const doortalk_open *row, int64_t now_us) {
    return now_us >= 0 && now_us < row->until_us && row->until_us - now_us <= life_us;
}

static bool of_browser(const doortalk_open *row, const uint8_t *browser) {
    uint32_t difference = 0;
    for (size_t index = 0; index < sizeof row->browser; index++) {
        difference |= (uint32_t)(row->browser[index] ^ browser[index]);
    }
    return difference == 0;
}

static void row_out(doortalk_table *table, uint32_t place) {
    for (uint32_t index = place; index + 1u < table->count; index++) {
        table->rows[index] = table->rows[index + 1u];
    }
    table->count--;
    memset(&table->rows[table->count], 0, sizeof table->rows[0]);
}

static void late_out(doortalk_table *table, int64_t now_us) {
    uint32_t place = 0;
    while (place < table->count) {
        if (row_good(&table->rows[place], now_us)) {
            place++;
        } else {
            row_out(table, place);
        }
    }
}

static void oldest_out(doortalk_table *table, const uint8_t *browser) {
    for (uint32_t place = 0; place < table->count; place++) {
        if (of_browser(&table->rows[place], browser)) {
            row_out(table, place);
            return;
        }
    }
}

bool doortalk_open_add(doortalk_table *table, const doortalk_open *row, int64_t now_us) {
    late_out(table, now_us);
    if (table->count >= DOORTALK_OPEN_MOST) {
        oldest_out(table, row->browser);
    }
    if (table->count >= DOORTALK_OPEN_MOST) {
        return false;
    }
    table->rows[table->count] = *row;
    table->count++;
    return true;
}

bool doortalk_open_take(doortalk_table *table, const doortalk_ticket *ticket, doortalk_open *row) {
    memset(row, 0, sizeof *row);
    late_out(table, ticket->now_us);
    for (uint32_t place = 0; place < table->count; place++) {
        const doortalk_open *held = &table->rows[place];
        if (of_browser(held, ticket->browser) &&
            memcmp(held->challenge, ticket->challenge, sizeof held->challenge) == 0) {
            *row = *held;
            row_out(table, place);
            return true;
        }
    }
    return false;
}
