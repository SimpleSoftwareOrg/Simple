#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/cases/cases_words/cases_words.h"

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
static const args_field profile_field = {.name = "profile", .missing = "profile is required",
                                         .wrong = "profile must be a profile number such as 1234567",
                                         .bad = "profile must be a profile number such as 1234567", .low = 1, .high = UINT32_MAX};
static const args_field other_field = {.name = "other", .missing = "other is required",
                                       .wrong = "other must be a case number such as 1234567",
                                       .bad = "other must be a case number such as 1234567", .low = 1, .high = UINT32_MAX};
static const args_field action_field = {.name = "number", .missing = "number is required",
                                        .wrong = "number must be an action number such as 2",
                                        .bad = "number must be an action number such as 2", .low = 1, .high = UINT32_MAX};
static const args_field offset_field = {.name = "offset", .wrong = "offset must be a number from 0 to 1024",
                                        .bad = "offset must be a number from 0 to 1024", .low = 0, .high = CASES_WORDS_OFFSET_MOST};

static const args_field day_fields[] = {
    {.name = "night", .wrong = "night must be a day written YYYY-MM-DD"},
    {.name = "until", .wrong = "until must be a day written YYYY-MM-DD"},
    {.name = "due", .wrong = "due must be a day written YYYY-MM-DD"},
    {.name = "day", .wrong = "day must be a day written YYYY-MM-DD"},
    {.name = "from", .wrong = "from must be a day written YYYY-MM-DD"},
};

static const args_field id_fields[] = {case_field, person_field, assignee_field, profile_field, other_field, action_field};

static bool byte_allowed(unsigned char byte, bool long_text) {
    if (byte == '\n' || byte == '\t') return long_text;
    return byte > CONTROL_LAST && byte != DELETE_BYTE;
}

bool cases_words_text_holds(core_str_t text, bool long_text) {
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
    for (size_t index = 0; index < sizeof id_fields / sizeof id_fields[0]; index++) {
        if (core_str_same(name, id_fields[index].name)) return id_fields[index];
    }
    return case_field;
}

static const args_field *day_field(const char *name) {
    for (size_t index = 0; index < sizeof day_fields / sizeof day_fields[0]; index++) {
        if (core_str_same(name, day_fields[index].name)) return &day_fields[index];
    }
    return &day_fields[0];
}

args_rc cases_words_id(args_reader *reader, const char *name, bool required, uint32_t *value) {
    args_field field = id_field(name);
    uint64_t read = 0;
    args_rc result = ARGS_ABSENT;
    if (!required) field.missing = NULL;
    result = args_u64(reader, &field, &read);
    if (result == ARGS_GIVEN) *value = read & UINT32_MAX;
    return result;
}

args_rc cases_words_offset(args_reader *reader, uint32_t *value) {
    uint64_t read = 0;
    args_rc result = args_u64(reader, &offset_field, &read);
    *value = result == ARGS_GIVEN ? (read & UINT32_MAX) : 0u;
    return result;
}

static void fail_day(args_reader *reader, const char *name) {
    args_fail_named(reader, name, " must be a day from 2000-01-01 to 2099-12-31 written YYYY-MM-DD");
}

args_rc cases_words_day(args_reader *reader, const char *name, int32_t *day) {
    const args_field *field = day_field(name);
    core_str_t text = {0};
    int32_t read = 0;
    args_rc result = args_string(reader, field, &text);
    if (result != ARGS_GIVEN) return result;
    if (text.len != DAY_TEXT_BYTES || !eutime_day_from_text(text, &read) || read < CASES_WORDS_DAY_MIN || read > CASES_WORDS_DAY_MAX) {
        fail_day(reader, name);
        return ARGS_FAILED;
    }
    *day = read;
    return ARGS_GIVEN;
}

uint8_t cases_words_pick(args_reader *reader, const cases_words_choice *choice) {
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

args_rc cases_words_text(args_reader *reader, const cases_words_text_rule *rule, core_str_t *text) {
    args_field field = {.name = rule->name, .missing = rule->missing, .wrong = rule->wrong};
    args_rc result = args_string(reader, &field, text);
    if (result != ARGS_GIVEN) return result;
    if (text->len < rule->least || text->len > rule->most || !cases_words_text_holds(*text, rule->long_text)) {
        args_fail(reader, rule->wrong);
        return ARGS_FAILED;
    }
    return ARGS_GIVEN;
}

args_rc cases_words_flag(args_reader *reader, const char *name, bool *value) {
    args_field field = {.name = name, .wrong = "related must be true or false"};
    if (core_str_same(name, "done")) field.wrong = "done must be true or false";
    return args_bool(reader, &field, value);
}
