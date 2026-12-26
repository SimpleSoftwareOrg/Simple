#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "lib/sim/nastyserve/tests/nastyserve_kit.h"

enum { HEAD = 5, NEST = 8, TEXT_BYTES = 4096, RAW = 0x80, SMALL_ROOM = 256 };

static const char *const texts[] = {"", "tea", "a]}\\\"", ",{[:", "\u0429\u044a"};
static char written[TEXT_BYTES];

typedef struct fuzz_writer {
    json_writer_t json;
    bool object[NEST];
    uint32_t depth;
} fuzz_writer;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void open_nest(fuzz_writer *writer, bool object) {
    if (writer->depth == NEST) {
        json_w_null(&writer->json);
        return;
    }
    if (object) json_w_begin_object(&writer->json);
    else json_w_begin_array(&writer->json);
    writer->object[writer->depth] = object;
    writer->depth++;
}

static void close_nest(fuzz_writer *writer) {
    writer->depth--;
    if (writer->object[writer->depth]) json_w_end_object(&writer->json);
    else json_w_end_array(&writer->json);
}

static core_str_t text_at(uint8_t sign) {
    return core_str_from_cstr(texts[sign % (sizeof texts / sizeof texts[0])]);
}

static void write_value(fuzz_writer *writer, uint8_t sign) {
    if (writer->object[writer->depth - 1u]) json_w_key(&writer->json, text_at(sign >> 5u));
    switch (sign % 6u) {
        case 0: open_nest(writer, true); return;
        case 1: open_nest(writer, false); return;
        case 2: json_w_i64(&writer->json, (int64_t)sign - 100); return;
        case 3: json_w_bool(&writer->json, sign > 100); return;
        case 4: json_w_null(&writer->json); return;
        default: json_w_string(&writer->json, text_at(sign >> 4u)); return;
    }
}

static core_str_t written_json(const uint8_t *data, size_t size) {
    fuzz_writer writer = {.depth = 0};
    core_buf_t text;
    (void)core_buf_init(&text, written, sizeof written);
    (void)json_w_init(&writer.json, &text);
    open_nest(&writer, size % 2u == 0);
    for (size_t index = 0; index < size && index < SMALL_ROOM && writer.depth > 0; index++) {
        if (data[index] % 7u == 0) close_nest(&writer);
        else write_value(&writer, data[index]);
    }
    while (writer.depth > 0) close_nest(&writer);
    require(json_w_done(&writer.json));
    return core_buf_str(&text);
}

static nastykit_got answer_of(const nastyserve_order *order, core_str_t good, size_t capacity) {
    require(nastykit_open(order, 1));
    nastykit_shop.answer = good;
    return nastykit_send(&(nastykit_ask){.method = "POST", .host = NASTYKIT_SHOP, .path = "/orders", .body = "{}",
                                         .capacity = capacity});
}

static void check(const nastyserve_order *order, core_str_t good, size_t capacity) {
    static char first[NASTYKIT_ROOM];
    const nastyserve_order *noted;
    nastyserve_order again;
    nastykit_got got = answer_of(order, good, capacity);
    require(got.outcome == HTTPS_ANSWERED && got.body.len <= capacity);
    require(nastykit_nasty.counts.passed_over + nastykit_nasty.counts.spoiled == 1);
    noted = nastyserve_log_at(&nastykit_nasty, 0);
    if (noted == NULL) {
        require(core_str_eq(got.body, good));
        return;
    }
    if (nastyserve_keeps_json(order->kind)) require(nastykit_is_json(got.body));
    if (order->kind <= NASTYSERVE_MISSING_FIELD) require(got.body.len < good.len);
    memcpy(first, got.body.ptr, got.body.len);
    again = *noted;
    good = (core_str_t){.ptr = first, .len = got.body.len};
    got = answer_of(&again, nastykit_shop.answer, capacity);
    require(core_str_eq(got.body, good));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    nastyserve_order order = {.host = NASTYKIT_SHOP, .number = 1};
    core_str_t good;
    size_t capacity = NASTYKIT_ROOM;
    if (size < HEAD) return 0;
    order.kind = NASTYSERVE_CUT + data[0] % (NASTYSERVE_FOREIGN_LETTERS - NASTYSERVE_CUT + 1u);
    order.value = data[1] | (uint32_t)data[2] << 8u;
    good = (core_str_t){.ptr = (const char *)data + HEAD, .len = size - HEAD};
    if ((data[3] & RAW) == 0) good = written_json(data + HEAD, size - HEAD);
    if (good.len > TEXT_BYTES) return 0;
    if ((data[3] & 1u) != 0) capacity = good.len + 2u + data[4];
    if ((data[3] & 2u) != 0) capacity += NASTYSERVE_LETTERS;
    if (capacity > NASTYKIT_ROOM) capacity = NASTYKIT_ROOM;
    check(&order, good, capacity);
    return 0;
}
