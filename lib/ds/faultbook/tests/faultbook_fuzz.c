#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_model.h"

enum { FACTS = 256 };

static faultbook g_book;
static faultbook_model g_model;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint64_t bits = 0;
    memset(&g_book, 0, sizeof g_book);
    memset(&g_model, 0, sizeof g_model);
    for (size_t count = 0; count < FACTS && (count + 1u) * sizeof bits <= size; count++) {
        faultbook_fact fact;
        memcpy(&bits, data + count * sizeof bits, sizeof bits);
        fact = faultbook_model_draw(&g_model, bits);
        require(faultbook_model_step(&g_model, &g_book, &fact));
    }
    require(faultbook_model_replays(&g_model, &g_book));
    return 0;
}
