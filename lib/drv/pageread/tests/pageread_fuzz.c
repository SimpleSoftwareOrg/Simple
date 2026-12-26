#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/pageread/tests/kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static unsigned char wire[PAGEREAD_WANTED_MOST + 8u];

static void fuzz_check(bool holds) {
    if (!holds) {
        abort();
    }
}

static void fuzz_start(void) {
    static uint32_t inputs;
    if (inputs % 64u == 0u) {
        if (inputs > 0u) {
            evhost_close(&pageread_kit.host);
        }
        pageread_kit_reset();
        fuzz_check(pageread_kit_start() && pageread_kit_run());
    }
    inputs++;
}

static void fuzz_settle(void) {
    pageread_kit_turn();
    fuzz_check(pageread_kit_run());
}

static void fuzz_wanted(const uint8_t *data, size_t size, uint64_t request_num) {
    kit_ask ask = pageread_kit_question(1u + data[0] % 5u, data[1] % PAGETREE_ROLE_COUNT, "Title");
    ask.mark = "My page";
    ask.has_at = (data[2] & 1u) != 0u;
    ask.needs_focus = (data[2] & 2u) != 0u;
    ask.at_x = data[3];
    ask.at_y = data[4];
    uint32_t len = pageread_kit_wire(&ask, request_num, wire);
    size_t changes = data[5] % 8u;
    for (size_t index = 0u; index < changes && 7u + index * 3u < size; index++) {
        size_t offset = 8u + ((size_t)data[6u + index * 3u] + (size_t)data[7u + index * 3u] * 256u) % (len - 8u);
        wire[offset] = data[6u + index * 3u + 2u < size ? 6u + index * 3u + 2u : 0u];
    }
    fuzz_check(pageread_kit_deliver(KIT_OUT_WANTED, wire, len, false));
}

static void fuzz_answer(const uint8_t *data, size_t size) {
    pageread_kit_turn();
    if (size > 0u && (data[0] & 1u) != 0u) {
        fuzz_check(pageread_kit_say_page(pageread_kit_number(), "https://form.test.example/new", ""));
    }
    fuzz_check(readsim_say(&pageread_kit.reader, (const char *)data, size));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint64_t request_num;
    if (size < 32u || size > 60000u) {
        return 0;
    }
    fuzz_start();
    pageread_kit_clear_panel();
    readsim_reset(&pageread_kit.reader);
    pageread_kit.reader.recv_chunk = data[8] % 64u;
    request_num++;
    fuzz_wanted(data, size, request_num);
    fuzz_answer(data + 32u, size - 32u);
    for (uint32_t turns = 0u; turns < 4u; turns++) {
        fuzz_settle();
    }
    simclock_advance(&pageread_kit.clock, KIT_LIMIT_MS);
    fuzz_settle();
    fuzz_check(pageread_kit_state()->count == 1u && !pageread_asking(&pageread_kit.driver));
    fuzz_check(pageread_kit_last()->outcome >= PAGEREAD_YES && pageread_kit_last()->outcome <= PAGEREAD_UNFOCUSED);
    return 0;
}
