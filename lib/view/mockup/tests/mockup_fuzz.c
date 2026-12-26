#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/mockup/tests/mockup_kit.h"

enum { FUZZ_PARTS_MAX = 90, FUZZ_BYTES = 65536 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *const fuzz_kinds[] = {
    "{\"id\":\"p#\",\"component\":\"Text\",\"text\":{\"@path\":\"/sum\"}}",
    "{\"id\":\"p#\",\"component\":\"Button\",\"child\":\"w#\",\"action\":{\"event\":{\"name\":\"order.pay\"}}},"
    "{\"id\":\"w#\",\"component\":\"Text\",\"text\":\"root\"}",
    "{\"id\":\"p#\",\"component\":\"List\",\"children\":{\"path\":\"rows\",\"componentId\":\"w#\"}},"
    "{\"id\":\"w#\",\"component\":\"Text\",\"text\":{\"@path\":\"name\"}}",
    "{\"id\":\"p#\",\"component\":\"TextField\",\"label\":\"/sum\",\"value\":{\"@path\":\"note\"}}",
    "{\"id\":\"p#\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"a ${/sum} ${note}\"}}}",
    "{\"id\":\"p#\",\"component\":\"Text\",\"text\":\"p1\",\"@accessibility\":{\"label\":{\"@path\":\"/note\"}}}",
};

static void fuzz_put(core_buf_t *text, const char *words, uint32_t number) {
    for (const char *sign = words; *sign != '\0'; sign++) {
        if (*sign == '#') core_buf_put_u64(text, number);
        else core_buf_put_char(text, *sign);
    }
}

static const char *fuzz_page(const uint8_t *data, uint32_t count) {
    static char bytes[FUZZ_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) abort();
    fuzz_put(&text, "{\"id\":\"root\",\"component\":\"Column\",\"children\":[", 0);
    for (uint32_t index = 0; index < count; index++) fuzz_put(&text, index == 0 ? "\"p#\"" : ",\"p#\"", index);
    fuzz_put(&text, "]}", 0);
    for (uint32_t index = 0; index < count; index++) {
        fuzz_put(&text, ",", 0);
        fuzz_put(&text, fuzz_kinds[data[index] % (sizeof fuzz_kinds / sizeof *fuzz_kinds)], index);
    }
    return core_buf_cstr(&text);
}

static void fuzz_every(const char *text, const char *before, const char *after, const char *other) {
    for (const char *place = strstr(text, before); place != NULL; place = strstr(place + 1, before)) {
        const char *next = place + strlen(before);
        if (strncmp(next, after, strlen(after)) != 0 && (other == NULL || strncmp(next, other, strlen(other)) != 0)) abort();
    }
}

static void fuzz_drawn(void) {
    const char *sent = mockup_kit_sent();
    if (mockup_kit_show(1, 0) != A2UI_VIEW_OK) abort();
    fuzz_every(sent, "{\"id\":\"", "m1", "root\"");
    fuzz_every(sent, "\"child\":\"", "m1_", NULL);
    fuzz_every(sent, "\"children\":[\"", "m1", NULL);
    fuzz_every(sent, "\"componentId\":\"", "m1_", NULL);
    fuzz_every(sent, "\"path\":\"", "/m1/", NULL);
    fuzz_every(sent, "\"@path\":\"", "/m1/", "name\"");
    fuzz_every(sent, "${", "/m1/", NULL);
    fuzz_every(sent, "{\"event\":{\"name\":\"", "mock.tap\"", NULL);
}

static void fuzz_raw(const uint8_t *data, size_t size) {
    mockup_kit_begin();
    mockup_kit_file("about.json", core_str_from_cstr(mockup_kit_about));
    mockup_kit_file("1/cart.jsonl", (core_str_t){.ptr = (const char *)data, .len = size});
    if (mockup_kit_read() && mockup_kit_show(1, 0) != A2UI_VIEW_OK) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t count = 0;
    while (count < size && count < FUZZ_PARTS_MAX) count++;
    if (!mockup_kit_one(fuzz_page(data, count), "\"sum\":\"12\",\"note\":\"a\",\"rows\":[{\"name\":\"b\"}]")) abort();
    fuzz_drawn();
    fuzz_raw(data, size);
    return 0;
}
