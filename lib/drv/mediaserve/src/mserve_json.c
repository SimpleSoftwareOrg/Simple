#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/mediaserve/src/mserve_internal.h"
#include "lib/fmt/jnum/jnum.h"
#include "lib/fmt/jpull/jpull.h"

enum { WORD_BYTES = 24, FLAT = 1 };

typedef enum { WISH_KIND = 0, WISH_BYTES = 1, WISH_SCOPE = 2, WISH_CASE = 3, WISH_FIELDS = 4 } wish_field;

typedef struct wish_word {
    core_str_t text;
    uint8_t value;
} wish_word;

typedef struct wish_reader {
    jpull_t pull;
    jpull_tok_t token;
    char word[WORD_BYTES];
} wish_reader;

static const core_str_t KEYS[WISH_FIELDS] = {[WISH_KIND] = {.ptr = "kind", .len = 4}, [WISH_BYTES] = {.ptr = "bytes", .len = 5},
                                             [WISH_SCOPE] = {.ptr = "scope", .len = 5}, [WISH_CASE] = {.ptr = "case", .len = 4}};
static const wish_word KINDS[] = {{{.ptr = "image", .len = 5}, UPLOAD_KIND_IMAGE}, {{.ptr = "video", .len = 5}, UPLOAD_KIND_VIDEO}};
static const wish_word SCOPES[] = {{{.ptr = "staff", .len = 5}, UPLOAD_SCOPE_STAFF},
                                   {{.ptr = "owners", .len = 6}, UPLOAD_SCOPE_OWNERS},
                                   {{.ptr = "case", .len = 4}, UPLOAD_SCOPE_CASE}};

static jpull_kind_t next(wish_reader *reader) {
    return jpull_next(&reader->pull, &reader->token);
}

static bool begin(wish_reader *reader, core_str_t text, const jpull_schema_t *schema) {
    const jpull_limits_t limits = {.max_depth = FLAT, .max_string = WORD_BYTES};
    if (!jpull_init(&reader->pull, reader->word, sizeof reader->word, &limits) || !jpull_feed(&reader->pull, text, true)) return false;
    return next(reader) == JP_BEGIN_OBJ && jpull_schema(&reader->pull, schema);
}

static uint8_t word_value(core_str_t text, const wish_word *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(text, words[index].text)) return words[index].value;
    }
    return 0;
}

static uint32_t field_of(core_str_t key) {
    uint32_t field = 0;
    while (field < WISH_FIELDS && !core_str_eq(key, KEYS[field])) field++;
    return field;
}

static bool number_of(const wish_reader *reader, uint64_t most, uint64_t *value) {
    return reader->token.kind == JP_NUMBER && jnum_to_u64(reader->token.text, value) && *value <= most;
}

static bool word_set(const wish_reader *reader, uint32_t field, mserve_wish *wish) {
    if (reader->token.kind != JP_STRING) return false;
    if (field == WISH_KIND) wish->kind = word_value(reader->token.text, KINDS, sizeof KINDS / sizeof KINDS[0]);
    if (field == WISH_SCOPE) wish->scope = word_value(reader->token.text, SCOPES, sizeof SCOPES / sizeof SCOPES[0]);
    return field == WISH_KIND ? wish->kind != 0 : wish->scope != 0;
}

static bool field_set(wish_reader *reader, mserve_wish *wish) {
    uint32_t field = field_of(reader->token.text);
    uint64_t number = 0;
    if (next(reader) == JP_ERROR) return false;
    if (field == WISH_BYTES) return number_of(reader, UINT64_MAX, &wish->bytes);
    if (field != WISH_CASE) return word_set(reader, field, wish);
    return number_of(reader, UINT32_MAX, &number) && core_narrow_u32(number, &wish->case_id);
}

static core_str_t text_of(const unsigned char *bytes, size_t len) {
    return (core_str_t){.ptr = (const char *)bytes, .len = len};
}

bool mserve_wish_read(const unsigned char *bytes, size_t len, mserve_wish *wish) {
    const jpull_schema_t schema = {.keys = KEYS, .nkeys = WISH_FIELDS};
    wish_reader reader;
    memset(wish, 0, sizeof *wish);
    if (!begin(&reader, text_of(bytes, len), &schema)) return false;
    while (next(&reader) == JP_KEY) {
        if (!field_set(&reader, wish)) return false;
    }
    if (reader.token.kind != JP_END_OBJ || next(&reader) != JP_END) return false;
    return wish->kind != 0 && wish->scope != 0;
}

bool mserve_nothing_read(const unsigned char *bytes, size_t len) {
    const jpull_schema_t schema = {.keys = KEYS, .nkeys = 0};
    wish_reader reader;
    if (!begin(&reader, text_of(bytes, len), &schema)) return false;
    return next(&reader) == JP_END_OBJ && next(&reader) == JP_END;
}
