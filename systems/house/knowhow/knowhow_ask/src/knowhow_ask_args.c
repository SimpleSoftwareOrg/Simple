#include <stdbool.h>
#include <stdint.h>
#include "lib/base/core/narrow.h"
#include "lib/base/core/str.h"
#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

static const args_field article_field = {.name = "article", .missing = "article is required",
                                         .wrong = "article must be an article number such as 1234567",
                                         .bad = "article must be an article number such as 1234567", .low = 1, .high = UINT32_MAX};
static const args_field version_field = {.name = "version", .missing = "version is required",
                                         .wrong = "version must be a version number such as 2",
                                         .bad = "version must be a version number such as 2", .low = 1, .high = UINT32_MAX};
static const args_field target_field = {.name = "target", .missing = "target is required",
                                        .wrong = "target must be an article number such as 1234567",
                                        .bad = "target must be an article number such as 1234567", .low = 1, .high = UINT32_MAX};
static const args_field offset_field = {.name = "offset", .wrong = "offset must be a number from 0 to 60000",
                                        .bad = "offset must be a number from 0 to 60000", .low = 0, .high = KNOWHOW_TEXT_MAX};
static const args_field piece_field = {.name = "piece", .wrong = "piece must be a number from 0 to 4095",
                                       .bad = "piece must be a number from 0 to 4095", .low = 0,
                                       .high = KNOWHOW_COLUMNS_PIECE_MAX};

static args_field id_field(const char *name) {
    if (core_str_same(name, "version")) return version_field;
    if (core_str_same(name, "target")) return target_field;
    return article_field;
}

uint32_t knowhow_ask_id(args_reader *reader, const char *name, bool required) {
    args_field field = id_field(name);
    uint64_t read = 0;
    uint32_t value = 0;
    if (!required) field.missing = NULL;
    if (args_u64(reader, &field, &read) != ARGS_GIVEN) return 0u;
    if (!core_narrow_u32(read, &value)) {
        args_fail(reader, field.wrong);
        return 0u;
    }
    return value;
}

uint32_t knowhow_ask_offset(args_reader *reader) {
    return core_at_most_u32(args_u64_or(reader, &offset_field, 0u), KNOWHOW_TEXT_MAX);
}

args_rc knowhow_ask_piece(args_reader *reader, uint32_t *value) {
    uint64_t read = 0;
    args_rc result = args_u64(reader, &piece_field, &read);
    *value = result == ARGS_GIVEN ? core_at_most_u32(read, KNOWHOW_COLUMNS_PIECE_MAX) : 0u;
    return result;
}
