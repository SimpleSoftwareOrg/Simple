#include <string.h>

#include "systems/outside/icash/icash_lines/tests/icash_lines_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static icash_lines_receipt first;
static icash_lines_receipt second;
static fuzz_expected expected;
static fuzz_doc doc;

static bool all_zero(const icash_lines_receipt *receipt) {
    static const icash_lines_receipt zero;
    return memcmp(&zero, receipt, sizeof zero) == 0;
}

static bool within(int64_t value, int64_t most) {
    return value <= most && value >= -most;
}

static size_t inventory_bytes(const icash_lines_line *line) {
    size_t bytes = 0;
    while (bytes < sizeof line->inventory && line->inventory[bytes] != 0) bytes++;
    return bytes;
}

static void require_inventory(const icash_lines_line *line) {
    size_t bytes = inventory_bytes(line);
    icash_lines_fuzz_require(bytes > 0 && bytes < sizeof line->inventory);
    for (size_t place = 0; place < sizeof line->inventory; place++) {
        unsigned char byte = (unsigned char)line->inventory[place];
        icash_lines_fuzz_require(place < bytes ? byte >= 0x20u : byte == 0u);
    }
}

static void require_line(const icash_lines_line *line) {
    require_inventory(line);
    icash_lines_fuzz_require(within(line->quantity_milli, 1000000) && within(line->unit_cents, 100000000));
    icash_lines_fuzz_require(within(line->line_cents, 1000000000));
    icash_lines_fuzz_require(line->status >= 1 && line->status <= 5);
}

static void require_head(const icash_lines_receipt *receipt, uint8_t held) {
    icash_lines_fuzz_require(receipt->operation != 0 && receipt->status >= 1 && receipt->status <= 5);
    icash_lines_fuzz_require(receipt->kind >= 1 && receipt->kind <= 3 && within(receipt->total_cents, 1000000000));
    icash_lines_fuzz_require(receipt->more == (receipt->count > ICASH_LINES_MAX));
    icash_lines_fuzz_require(held == (receipt->count > ICASH_LINES_MAX ? ICASH_LINES_MAX : receipt->count));
    icash_lines_fuzz_require(receipt->total_known || receipt->total_cents == 0);
}

static void require_shape(icash_lines_rc result, const icash_lines_receipt *receipt) {
    static const icash_lines_line unused;
    uint8_t held = icash_lines_count(receipt);
    icash_lines_fuzz_require(result <= ICASH_LINES_ARG);
    if (result != ICASH_LINES_OK) {
        icash_lines_fuzz_require(all_zero(receipt));
        return;
    }
    require_head(receipt, held);
    for (uint8_t index = 0; index < ICASH_LINES_MAX; index++) {
        if (index < held) require_line(&receipt->lines[index]);
        else icash_lines_fuzz_require(memcmp(&receipt->lines[index], &unused, sizeof unused) == 0);
    }
}

static icash_lines_rc parse_twice(const uint8_t *body, uint32_t bytes) {
    icash_lines_rc result;
    memset(&first, 0xA5, sizeof first);
    memset(&second, 0x3C, sizeof second);
    result = icash_lines_parse(body, bytes, &first);
    icash_lines_fuzz_require(icash_lines_parse(body, bytes, &second) == result);
    icash_lines_fuzz_require(memcmp(&first, &second, sizeof first) == 0);
    require_shape(result, &first);
    return result;
}

static void run_generated(const uint8_t *data, size_t size) {
    fuzz_source source = {data, size, 0};
    fuzz_generate(&source, &doc, &expected);
    icash_lines_fuzz_require(doc.bytes < FUZZ_BODY_ROOM);
    icash_lines_fuzz_require(parse_twice(doc.body, doc.bytes) == expected.result);
    icash_lines_fuzz_require(memcmp(&first, &expected.receipt, sizeof first) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0 || size > FUZZ_BODY_ROOM) return 0;
    if ((data[0] & 1u) == 0) parse_twice(data + 1, (uint32_t)(size - 1u));
    else run_generated(data + 1, size - 1u);
    return 0;
}
