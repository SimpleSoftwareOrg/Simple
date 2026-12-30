#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/verbook/tests/verbook_model.h"
#include "lib/ds/verbook/verbook.h"

enum { ANY_TEXT = 0, ONE_BYTE, WAYS = 4, CHANGE = 4 };

static char g_text[VERBOOK_TEXT_MOST];
static verbook g_read;
static verbook g_tried;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static core_str_t text_of(const verbook *book) {
    core_buf_t into;
    require(core_buf_init(&into, g_text, sizeof g_text));
    require(verbook_write(book, &into));
    return core_buf_str(&into);
}

static void require_that_it_is_read_again(void) {
    static verbook again;
    require(verbook_read(text_of(&g_tried), &again));
    require(memcmp(&again, &g_tried, sizeof again) == 0);
}

static void try_each_row(void) {
    for (uint32_t place = 0; place < g_read.count; place++) {
        verbook_digest digest = g_read.rows[place].digest;
        memcpy(&g_tried, &g_read, sizeof g_tried);
        (void)verbook_go_back(&g_tried, &digest, 1);
        require_that_it_is_read_again();
        (void)verbook_bar(&g_tried, &digest, 1);
        (void)verbook_lift_hold(&g_tried, 1);
        require_that_it_is_read_again();
    }
}

static void read_any(core_str_t text) {
    if (!verbook_read(text, &g_read)) {
        require(g_read.count == 0 && g_read.last == 0);
        return;
    }
    require(verbook_model_same_text(&g_read, text));
    try_each_row();
}

static void change_one_byte(const uint8_t *data) {
    static char changed[VERBOOK_TEXT_MOST];
    core_str_t text = text_of(verbook_model_book());
    memcpy(changed, text.ptr, text.len);
    memcpy(&changed[(data[0] + 256u * data[1]) % text.len], &data[2], 1);
    read_any((core_str_t){changed, text.len});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < CHANGE + 1) return 0;
    if (data[0] % WAYS == ANY_TEXT) {
        static char given[VERBOOK_TEXT_MOST];
        size_t len = size - 1u < sizeof given ? size - 1u : sizeof given;
        memcpy(given, data + 1, len);
        read_any((core_str_t){given, len});
        return 0;
    }
    verbook_model_begin();
    for (size_t place = CHANGE + 1; place + VERBOOK_MODEL_RECORD <= size; place += VERBOOK_MODEL_RECORD) {
        require(verbook_model_step(data + place));
        require(verbook_model_can_go_back());
    }
    require(verbook_model_text_holds());
    if (data[0] % WAYS == ONE_BYTE) change_one_byte(data + 1);
    return 0;
}
