#include "tools/e2e/golden/golden_schema.h"

#include <string.h>

static const char ending[] = ",\"additionalProperties\":false}";

const char *golden_schema_whole(const char *schema) {
    static char whole[GOLDEN_SCHEMA_BYTES];
    size_t length = strlen(schema);
    if (length == 0 || schema[length - 1] != '}' || length - 1 + sizeof ending > sizeof whole) return "";
    memcpy(whole, schema, length - 1);
    memcpy(whole + length - 1, ending, sizeof ending);
    return whole;
}
