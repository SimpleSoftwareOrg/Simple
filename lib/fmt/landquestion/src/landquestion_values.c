#include "lib/fmt/landquestion/src/landquestion_values.h"

#include <stdbool.h>
#include <string.h>

#include "lib/base/core/parse.h"

#define LANDQUESTION_COUNT(list) (sizeof(list) / sizeof((list)[0]))

enum { LANDQUESTION_HEX_BYTES = 2 * LANDQUESTION_DIGEST_BYTES, LANDQUESTION_HEX_DIGITS = 16 };

typedef struct landquestion_tree_kind {
    const char *mark;
    size_t hex_digits;
} landquestion_tree_kind;

static const char landquestion_hex[] = "0123456789abcdef";
static const char *const landquestion_uses[] = {"latest", "good", "one"};
static const landquestion_tree_kind landquestion_tree_kinds[] = {{"git:", 40}};

static uint32_t landquestion_nibble(char digit) {
    uint32_t value = 0;
    while (value < LANDQUESTION_HEX_DIGITS && landquestion_hex[value] != digit) {
        value++;
    }
    return value;
}

static bool landquestion_is_hex(core_str_t text) {
    for (size_t place = 0; place < text.len; place++) {
        if (landquestion_nibble(text.ptr[place]) == LANDQUESTION_HEX_DIGITS) {
            return false;
        }
    }
    return true;
}

static bool landquestion_is_tree(core_str_t name) {
    for (size_t kind = 0; kind < LANDQUESTION_COUNT(landquestion_tree_kinds); kind++) {
        core_str_t mark = core_str_from_cstr(landquestion_tree_kinds[kind].mark);
        if (core_str_starts_with(name, mark)) {
            core_str_t digits = {name.ptr + mark.len, name.len - mark.len};
            return digits.len == landquestion_tree_kinds[kind].hex_digits && landquestion_is_hex(digits);
        }
    }
    return false;
}

static bool landquestion_is_set(const landquestion_digest *digest) {
    static const landquestion_digest zeros;
    return memcmp(digest->bytes, zeros.bytes, sizeof zeros.bytes) != 0;
}

static bool landquestion_made_with(const landquestion *question) {
    return landquestion_is_set(&question->rules_ahead) && landquestion_is_set(&question->image_ahead)
        && landquestion_is_set(&question->program_ahead) && landquestion_is_set(&question->judge);
}

landquestion_refusal landquestion_values_check(const landquestion *question) {
    if (question->use == 0u || question->use > LANDQUESTION_COUNT(landquestion_uses)) {
        return LANDQUESTION_NO_USE;
    }
    if (!landquestion_is_tree(question->tree) || !landquestion_is_tree(question->tree_ahead)) {
        return LANDQUESTION_NO_TREE;
    }
    if (landquestion_is_set(&question->targets) != (question->target_count > 0u)
        || landquestion_is_set(&question->gone) != (question->gone_count > 0u)) {
        return LANDQUESTION_COUNT_AND_DIGEST_DIFFER;
    }
    return landquestion_made_with(question) ? LANDQUESTION_FINE : LANDQUESTION_NO_DIGEST;
}

static void landquestion_put_digest(core_buf_t *into, const void *from) {
    landquestion_digest digest;
    memcpy(&digest, from, sizeof digest);
    for (size_t place = 0; place < sizeof digest.bytes; place++) {
        core_buf_put_char(into, landquestion_hex[digest.bytes[place] / LANDQUESTION_HEX_DIGITS]);
        core_buf_put_char(into, landquestion_hex[digest.bytes[place] % LANDQUESTION_HEX_DIGITS]);
    }
}

static void landquestion_put_number(core_buf_t *into, const void *from) {
    uint64_t number;
    memcpy(&number, from, sizeof number);
    core_buf_put_u64(into, number);
}

static void landquestion_put_tree(core_buf_t *into, const void *from) {
    core_str_t name;
    memcpy(&name, from, sizeof name);
    core_buf_put_str(into, name);
}

void landquestion_value_put(core_buf_t *into, const landquestion *question, landquestion_part part) {
    const char *from = (const char *)question + part.offset;
    switch (part.shape) {
        case LANDQUESTION_AS_USE:
            core_buf_put_str(into, core_str_from_cstr(landquestion_uses[question->use - 1u]));
            break;
        case LANDQUESTION_AS_TREE:
            landquestion_put_tree(into, from);
            break;
        case LANDQUESTION_AS_NUMBER:
            landquestion_put_number(into, from);
            break;
        case LANDQUESTION_AS_DIGEST:
            landquestion_put_digest(into, from);
            break;
        case LANDQUESTION_AS_NOTHING:
        default:
            break;
    }
}

static bool landquestion_take_use(core_str_t value, void *into) {
    for (uint32_t use = 0; use < LANDQUESTION_COUNT(landquestion_uses); use++) {
        if (core_str_eq(value, core_str_from_cstr(landquestion_uses[use]))) {
            uint32_t found = use + 1u;
            memcpy(into, &found, sizeof found);
            return true;
        }
    }
    return false;
}

static bool landquestion_take_number(core_str_t value, void *into) {
    uint64_t number;
    if (!core_parse_u64(value, &number) || (value.len > 1u && value.ptr[0] == '0')) {
        return false;
    }
    memcpy(into, &number, sizeof number);
    return true;
}

static bool landquestion_take_digest(core_str_t value, void *into) {
    landquestion_digest digest;
    if (value.len != LANDQUESTION_HEX_BYTES || !landquestion_is_hex(value)) {
        return false;
    }
    for (size_t place = 0; place < sizeof digest.bytes; place++) {
        uint32_t high = landquestion_nibble(value.ptr[2u * place]);
        uint32_t low = landquestion_nibble(value.ptr[2u * place + 1u]);
        digest.bytes[place] = (high * LANDQUESTION_HEX_DIGITS + low) & UINT8_MAX;
    }
    memcpy(into, &digest, sizeof digest);
    return true;
}

landquestion_refusal landquestion_value_take(core_str_t value, landquestion *question, landquestion_part part) {
    char *into = (char *)question + part.offset;
    switch (part.shape) {
        case LANDQUESTION_AS_USE:
            return landquestion_take_use(value, into) ? LANDQUESTION_FINE : LANDQUESTION_NO_USE;
        case LANDQUESTION_AS_TREE:
            memcpy(into, &value, sizeof value);
            return landquestion_is_tree(value) ? LANDQUESTION_FINE : LANDQUESTION_NO_TREE;
        case LANDQUESTION_AS_NUMBER:
            return landquestion_take_number(value, into) ? LANDQUESTION_FINE : LANDQUESTION_NO_NUMBER;
        case LANDQUESTION_AS_DIGEST:
        case LANDQUESTION_AS_NOTHING:
        default:
            return landquestion_take_digest(value, into) ? LANDQUESTION_FINE : LANDQUESTION_NO_DIGEST;
    }
}
