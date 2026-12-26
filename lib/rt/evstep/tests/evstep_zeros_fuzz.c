#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    HEAD_BYTES = 8,
    ROW_BYTES = 3,
    ROOM = 6 * EVSTEP_PAGE_BYTES,
    MOST_TOLD = 5,
    SHIFTS = 13,
    PAGES = 3
};

typedef struct teller {
    uint32_t grain;
    uint32_t shift;
    uint32_t most;
    uint32_t skip;
    evstep_stretch found[MOST_TOLD];
} teller;

static _Alignas(8) unsigned char room[ROOM];
static evstep_page pages[PAGES];

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t tell(void *context, const unsigned char *bytes, uint32_t count, const evstep_stretch **found) {
    teller *kept = context;
    uint32_t number = 0;
    for (uint32_t index = kept->shift; index < count && number < kept->most; index += kept->grain) {
        uint32_t left = count - index < kept->grain ? count - index : kept->grain;
        if (!evstep_zero(bytes + index, left)) continue;
        if (kept->skip > 0 && index / kept->grain % kept->skip == 0) continue;
        kept->found[number++] = (evstep_stretch){.offset = index, .bytes = left};
    }
    *found = kept->found;
    return number;
}

static teller teller_of(const uint8_t *head) {
    return (teller){.grain = 1u + (uint32_t)head[0] * 24u, .shift = head[1] % SHIFTS, .most = head[2] % (MOST_TOLD + 1u),
                    .skip = head[3] % 4u};
}

static void write_room(const uint8_t *rows, size_t count) {
    memset(room, 0, sizeof room);
    for (size_t index = 0; index + ROW_BYTES <= count; index += ROW_BYTES) {
        uint32_t place = (uint32_t)rows[index] << 8 | rows[index + 1];
        room[place % ROOM] = rows[index + 2];
    }
}

static evstep_tally tally_with(const evstep_teller *told, const uint8_t *head) {
    evstep_tally tally = {.owned = room + (uint32_t)head[4] * 90u, .owned_bytes = (uint32_t)head[5] * 33u,
                          .whole = head[6] % 2u == 0, .words = head[7], .lifted = true, .teller = told};
    if (head[6] % 4u > 1u) tally.cache = (evstep_cache){.pages = pages, .count = PAGES};
    return tally;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    teller context;
    evstep_teller told = {.zeros = tell, .context = &context};
    evstep_tally plain;
    evstep_tally helped;
    uint32_t from;
    if (size < HEAD_BYTES) return 0;
    context = teller_of(data);
    from = data[7] % SHIFTS;
    write_room(data + HEAD_BYTES, size - HEAD_BYTES);
    memset(pages, 0, sizeof pages);
    plain = tally_with(NULL, data);
    helped = tally_with(&told, data);
    evstep_state_tally(&plain, room + from, ROOM - 2u * from);
    evstep_state_tally(&helped, room + from, ROOM - 2u * from);
    require(plain.kept == helped.kept && plain.owned_terms == helped.owned_terms);
    require(plain.words == helped.words && plain.bytes == helped.bytes);
    return 0;
}
