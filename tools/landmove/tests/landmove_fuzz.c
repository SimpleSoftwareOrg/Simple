#include <stdlib.h>
#include <string.h>

#include "tools/landmove/tests/landmove_kit.h"

enum { EDIT_BYTES = 3 };

static landmove_kit kit;
static landmark_mark mark;
static char text[LANDORDER_STORE_BYTES];
static size_t length;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void read_answers_of_git(core_str_t input) {
    landmove_row row;
    uint32_t number = 0;
    (void)landmove_parse_version(input, &number);
    (void)landmove_parse_newest(input, &mark, &number);
    while (landmove_parse_row(&input, &row)) {
        if (row.path.len == 0) abort();
    }
}

static void order_with_other_bytes(const uint8_t *data, size_t size) {
    memcpy(kit.text, text, length);
    for (size_t place = 0; place + EDIT_BYTES <= size; place += EDIT_BYTES) {
        size_t where = ((size_t)data[place] << 8u | data[place + 1u]) % length;
        memcpy(kit.text + where, &data[place + 2u], 1);
    }
    kit.place = LANDMOVE_KIT_OLD;
    kit.moves = 0;
    if (!landmove_read(&kit.room, (core_str_t){kit.text, length}) || !landmove_run(&kit.room, landmove_kit_ops(), &kit)) abort();
    bool moved = kit.room.answer.content.moved.result == LANDORDER_MOVED_MOVED;
    if (moved != (kit.moves == 1) || moved != (kit.place == LANDMOVE_KIT_TWO)) abort();
    if (memcmp(text, kit.text, length) == 0 && !moved) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (length == 0) {
        landmove_kit_good(&kit);
        if (!landmove_kit_run(&kit)) abort();
        length = strlen(kit.text);
        memcpy(text, kit.text, length);
    }
    read_answers_of_git((core_str_t){(const char *)data, size});
    order_with_other_bytes(data, size);
    return 0;
}
