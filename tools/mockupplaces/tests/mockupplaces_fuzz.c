#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/mockupplaces/tests/mockupplaces_kit.h"

enum { FUZZ_PROPS = 12, FUZZ_BYTES = 8192, FUZZ_WRAPS = 3, FUZZ_LEAVES = 8, FUZZ_COMMON = 6, FUZZ_ARENA = 1048576 };

typedef struct fuzz_plan {
    char schema[FUZZ_BYTES];
    char place[FUZZ_PROPS][64];
    const char *kind[FUZZ_PROPS];
    uint32_t count;
    uint32_t reserved;
} fuzz_plan;

static const struct {
    const char *schema;
    const char *kind;
} fuzz_leaves[FUZZ_LEAVES] = {
    {"{\"$ref\":\"common_types.json#/$defs/Child\"}", "MOCKUP_PART"},
    {"{\"$ref\":\"common_types.json#/$defs/ChildList\"}", "MOCKUP_PARTS"},
    {"{\"$ref\":\"common_types.json#/$defs/Action\"}", "MOCKUP_ACTION"},
    {"{\"$ref\":\"common_types.json#/$defs/DynamicNumber\"}", "MOCKUP_BOUND"},
    {"{\"anyOf\":[{\"type\":\"string\"},{\"$ref\":\"common_types.json#/$defs/DataBinding\"}]}", "MOCKUP_BOUND"},
    {"{\"type\":\"object\",\"properties\":{\"@path\":{\"type\":\"string\"}}}", "MOCKUP_BOUND"},
    {"{\"type\":\"string\",\"enum\":[\"Action\",\"Child\"]}", "MOCKUP_PLAIN"},
    {"{\"type\":[\"number\",\"null\"]}", "MOCKUP_PLAIN"},
};

static const char fuzz_head[] = "#include \"lib/view/mockup/mockup_places.h\"\n";
static fuzz_plan fuzz_now;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void fuzz_property(fuzz_plan *plan, core_buf_t *schema, uint32_t byte) {
    uint32_t leaf = byte % FUZZ_LEAVES;
    uint32_t wraps = byte / FUZZ_LEAVES % (FUZZ_WRAPS + 1);
    core_buf_t place;
    if (!core_buf_init(&place, plan->place[plan->count], sizeof plan->place[0])) abort();
    fuzz_put(&place, "it.p");
    core_buf_put_u64(&place, plan->count);
    fuzz_put(schema, plan->count == 0 ? "\"p" : ",\"p");
    core_buf_put_u64(schema, plan->count);
    fuzz_put(schema, "\":");
    for (uint32_t wrap = 0; wrap < wraps; wrap++) {
        bool list = (byte >> (5 + wrap) & 1) != 0;
        fuzz_put(schema, list ? "{\"type\":\"array\",\"items\":" : "{\"type\":\"object\",\"properties\":{\"in\":");
        fuzz_put(&place, list ? "[]" : ".in");
    }
    fuzz_put(schema, fuzz_leaves[leaf].schema);
    for (uint32_t wrap = wraps; wrap > 0; wrap--) fuzz_put(schema, (byte >> (4 + wrap) & 1) != 0 ? "}" : "}}");
    plan->kind[plan->count] = fuzz_leaves[leaf].kind;
    plan->count++;
}

static uint32_t fuzz_rows(const char *written) {
    uint32_t rows = 0;
    for (const char *place = strstr(written, ".kind = "); place != NULL; place = strstr(place + 1, ".kind = ")) rows++;
    return rows;
}

static void fuzz_compare(const fuzz_plan *plan) {
    const char *written = mockupplaces_kit_in_room(mockupplaces_kit_one(mockupplaces_kit_prop(plan->schema, ""), "{}"), MOCKUPPLACES_KIT_SOURCE, FUZZ_ARENA);
    char bytes[128];
    core_buf_t entry;
    for (uint32_t index = 0; index < plan->count; index++) {
        if (!core_buf_init(&entry, bytes, sizeof bytes)) abort();
        fuzz_put(&entry, "{.name = \"");
        fuzz_put(&entry, plan->place[index]);
        fuzz_put(&entry, "\", .kind = ");
        fuzz_put(&entry, plan->kind[index]);
        fuzz_put(&entry, "},");
        if (strstr(written, core_buf_cstr(&entry)) == NULL) abort();
    }
    if (fuzz_rows(written) != plan->count + FUZZ_COMMON) abort();
}

static void fuzz_any(const uint8_t *data, size_t size) {
    mockupplaces_input input = mockupplaces_kit_one("", "{}");
    core_str_t catalog = {.ptr = (const char *)data, .len = size};
    input.catalogs = &catalog;
    const char *written = mockupplaces_kit_in_room(input, MOCKUPPLACES_KIT_SOURCE, FUZZ_ARENA);
    if (strncmp(written, fuzz_head, sizeof fuzz_head - 1) == 0 && fuzz_rows(written) <= FUZZ_COMMON) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t schema;
    fuzz_any(data, size);
    if (size == 0) return 0;
    fuzz_now.count = 0;
    if (!core_buf_init(&schema, fuzz_now.schema, sizeof fuzz_now.schema)) abort();
    fuzz_put(&schema, "{\"type\":\"object\",\"properties\":{");
    for (size_t index = 0; index < size && index < FUZZ_PROPS; index++) fuzz_property(&fuzz_now, &schema, data[index]);
    fuzz_put(&schema, "}}");
    fuzz_compare(&fuzz_now);
    return 0;
}
