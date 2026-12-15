#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_store/tests/knowhow_store_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FIELDS = 6, STEPS_MAX = 160, PART_STEP = 235 };

static knowhow_store_state state;
static _Alignas(8) unsigned char payload[sizeof(knowhow_article_set) + 4u * 65536u];

static void do_set(const uint8_t *field) {
    knowhow_article_set event = {.article = field[1] % 8u, .version = field[2] % 80u, .editor = field[3] & 1u, .access = 1,
                                 .flags = field[3] >> 7, .title_bytes = field[4], .body_bytes = (uint16_t)(field[5] * PART_STEP)};
    uint32_t tail = (uint32_t)event.title_bytes + event.body_bytes;
    uint32_t given = (field[3] & 0x40u) != 0u && tail > 0u ? tail - 1u : tail;
    memcpy(payload, &event, sizeof event);
    memset(payload + sizeof event, field[2], given);
    store_kit_fold(&state, KNOWHOW_ARTICLE_SET, payload, (uint32_t)sizeof event + given);
}

static void do_stored(const uint8_t *field) {
    uint32_t place = field[1] % KNOWHOW_STORE_ROWS;
    const knowhow_store_row *row = &state.texts.rows[place];
    if ((field[2] & 1u) != 0u) {
        store_kit_stored(&state, row->article, row->version, row->bytes);
    } else {
        store_kit_stored(&state, field[3] % 8u, field[4] % 80u, field[5]);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&state, 0, sizeof state);
    for (uint32_t step = 0; step < STEPS_MAX && (size_t)(step + 1u) * FIELDS <= size; step++) {
        const uint8_t *field = data + (size_t)step * FIELDS;
        if (field[0] % 3u == 0u) {
            do_stored(field);
        } else {
            do_set(field);
        }
        if (!store_kit_sound(&state)) abort();
    }
    return 0;
}
