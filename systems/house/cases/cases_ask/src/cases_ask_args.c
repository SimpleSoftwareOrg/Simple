#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { CONTROL_LAST = 0x1F, DELETE_BYTE = 0x7F, DAY_TEXT_BYTES = 10 };

static const args_field case_field = {.name = "case", .missing = "case is required",
                                      .wrong = "case must be a case number such as 1234567",
                                      .bad = "case must be a case number such as 1234567", .low = 1, .high = UINT32_MAX};
static const args_field person_field = {.name = "person", .missing = "person is required",
                                        .wrong = "person must be a directory person number such as 12",
                                        .bad = "person must be a directory person number such as 12", .low = 1, .high = UINT32_MAX};
static const args_field assignee_field = {.name = "assignee", .wrong = "assignee must be a directory person number such as 12",
                                          .bad = "assignee must be a directory person number such as 12", .low = 1,
                                          .high = UINT32_MAX};
static const args_field offset_field = {.name = "offset", .wrong = "offset must be a number from 0 to 1024",
                                        .bad = "offset must be a number from 0 to 1024", .low = 0, .high = CASES_KEEP_CASES};

static const args_field night_field = {.name = "night", .wrong = "night must be a day written YYYY-MM-DD"};
static const args_field until_field = {.name = "until", .wrong = "until must be a day written YYYY-MM-DD"};

static bool byte_allowed(unsigned char byte, bool long_text) {
    if (byte == '\n' || byte == '\t') return long_text;
    return byte > CONTROL_LAST && byte != DELETE_BYTE;
}

bool cases_ask_text_holds(core_str_t text, bool long_text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    if (text.ptr == NULL) return text.len == 0u;
    while (place < text.len) {
        size_t length = json_utf8_seq_len(bytes + place, text.len - place);
        if (length == 0u) return false;
        if (length == 1u && !byte_allowed(bytes[place], long_text)) return false;
        place += length;
    }
    return true;
}

static args_field id_field(const char *name) {
    if (strcmp(name, "person") == 0) return person_field;
    if (strcmp(name, "assignee") == 0) return assignee_field;
    return case_field;
}

args_rc cases_ask_id(args_reader *reader, const char *name, bool required, uint32_t *value) {
    args_field field = id_field(name);
    uint64_t read = 0;
    args_rc result = ARGS_ABSENT;
    if (!required) field.missing = NULL;
    result = args_u64(reader, &field, &read);
    if (result == ARGS_GIVEN) *value = read & UINT32_MAX;
    return result;
}

args_rc cases_ask_offset(args_reader *reader, uint32_t *value) {
    uint64_t read = 0;
    args_rc result = args_u64(reader, &offset_field, &read);
    *value = result == ARGS_GIVEN ? (read & UINT32_MAX) : 0u;
    return result;
}

static void fail_day(args_reader *reader, const char *name) {
    args_fail_named(reader, name, " must be a day from 2000-01-01 to 2099-12-31 written YYYY-MM-DD");
}

args_rc cases_ask_day(const cases_ask_run *run, const char *name, int32_t *day) {
    const args_field *field = strcmp(name, "until") == 0 ? &until_field : &night_field;
    core_str_t text = {0};
    int32_t read = 0;
    args_rc result = args_string(run->reader, field, &text);
    if (result != ARGS_GIVEN) return result;
    if (text.len != DAY_TEXT_BYTES || !eutime_day_from_text(text, &read) || read < CASES_DAY_MIN || read > CASES_DAY_MAX) {
        fail_day(run->reader, name);
        return ARGS_FAILED;
    }
    *day = read;
    return ARGS_GIVEN;
}

uint8_t cases_ask_pick(args_reader *reader, const cases_ask_choice *choice) {
    args_field field = {.name = choice->name, .wrong = choice->wrong};
    core_str_t text = {0};
    if (args_string(reader, &field, &text) != ARGS_GIVEN) return 0;
    for (uint8_t index = 0; index < choice->count; index++) {
        const char *word = choice->words[index];
        if (strlen(word) == text.len && memcmp(word, text.ptr, text.len) == 0) return choice->first + index;
    }
    args_fail(reader, choice->wrong);
    return 0;
}
