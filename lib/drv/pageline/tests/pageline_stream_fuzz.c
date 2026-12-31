#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/drv/pageline/tests/pageline_kit.h"

enum { FUZZ_ROUNDS = 32, FUZZ_WAIT_MS = 61000 };

static bool fuzz_ready;
static bool fuzz_greeted;
static bool fuzz_over;
static uint64_t fuzz_last_n;

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool fuzz_read_n(core_str_t text, uint64_t *number) {
    size_t pos = core_str_find(text, core_str_from_cstr("\"n\":"));
    size_t start;
    size_t end;
    if (pos == CORE_NPOS) return false;
    start = pos + 4u;
    end = start;
    while (end < text.len && core_ascii_digit((unsigned char)text.ptr[end])) end++;
    return core_parse_u64((core_str_t){text.ptr + start, end - start}, number);
}

static void fuzz_check_json_frame(const pageline_kit_frame *frame) {
    core_str_t text = {(const char *)frame->payload, frame->payload_len};
    uint64_t number = 0;
    fuzz_require(!fuzz_over);
    fuzz_require(fuzz_read_n(text, &number));
    fuzz_require(number == fuzz_last_n + 1u);
    fuzz_last_n = number;
    if (core_str_find(text, core_str_from_cstr("\"hello\"")) != CORE_NPOS) {
        fuzz_greeted = true;
    } else if (core_str_find(text, core_str_from_cstr("\"over\"")) != CORE_NPOS) {
        fuzz_over = true;
    } else {
        fuzz_require(fuzz_greeted);
    }
    if (core_str_find(text, core_str_from_cstr("\"changed\"")) != CORE_NPOS) {
        fuzz_require(core_str_find(text, core_str_from_cstr("/forbidden")) == CORE_NPOS);
        fuzz_require(core_str_find(text, core_str_from_cstr("/unheld")) == CORE_NPOS);
    }
    if (core_str_find(text, core_str_from_cstr("\"gone\"")) != CORE_NPOS) {
        fuzz_require(core_str_find(text, core_str_from_cstr("/unheld")) == CORE_NPOS);
    }
}

static void fuzz_check_output(const pageline_kit_client *client) {
    size_t offset = pageline_kit_ws_offset(client);
    pageline_kit_frame frame;
    if (offset == 0) return;
    while (pageline_kit_next_frame(client, &offset, &frame)) {
        if (frame.opcode == 1u) fuzz_check_json_frame(&frame);
    }
}

static void fuzz_pump(pageline_kit_client *client, const uint8_t *data, size_t size) {
    size_t step = size == 0 ? 1u : (size_t)(data[0] % 32u) + 1u;
    size_t sent = 0;
    for (uint32_t round = 0; round < FUZZ_ROUNDS && !client->closed; round++) {
        size_t take = size - sent < step ? size - sent : step;
        if (take > 0) fuzz_require(pageline_kit_feed(client, data + sent, take));
        sent += take;
        pageline_kit_turns(1);
        if (sent == size) break;
    }
    pageline_kit_wait(FUZZ_WAIT_MS);
    pageline_kit_turns(3);
}

static void fuzz_feed_mode(pageline_kit_client *client, const uint8_t *data, size_t size) {
    static unsigned char wrapped[PAGELINE_KIT_GIVEN];
    size_t body = size > 1u ? size - 1u : 0u;
    if (size > 0u && (data[0] & 1u) != 0u && body <= 2048u) {
        size_t len = pageline_kit_build_frame(1u, data + 1u, body, (pageline_kit_buf){wrapped, sizeof wrapped});
        fuzz_require(pageline_kit_feed(client, wrapped, len));
        pageline_kit_turns(2);
        return;
    }
    fuzz_pump(client, size > 1u ? data + 1u : data, body);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    pageline_kit_client *client;
    if (!fuzz_ready) {
        fuzz_require(pageline_kit_start());
        fuzz_ready = true;
    }
    fuzz_greeted = false;
    fuzz_over = false;
    fuzz_last_n = 0;
    pageline_kit_net_reset();
    pageline_kit_state.mark = 2u;
    pageline_kit_set_page("/forbidden", 2u, true);
    client = pageline_kit_open("page01");
    fuzz_require(client != NULL);
    fuzz_feed_mode(client, data, size);
    pageline_kit_wait(FUZZ_WAIT_MS);
    pageline_kit_turns(3);
    fuzz_require(client->closed);
    fuzz_require(pageline_kit_slots_clean());
    fuzz_check_output(client);
    return 0;
}
