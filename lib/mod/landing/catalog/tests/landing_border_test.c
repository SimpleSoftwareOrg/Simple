#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"

enum { CODE_OF_TOMORROW = 200, CODES = 28, USUAL_LANDING = 2, RECORDS = 46, STORED = 9184, ALIGNED = 8, OVER_THE_LINK = 15 };

typedef struct name_pair {
    const ev_entry *entry;
    const char *field;
} name_pair;

static unsigned char bytes[LANDING_KIT_BYTES];

static const ev_field *field_of(const name_pair *pair) {
    for (uint32_t index = 0; index < pair->entry->field_count; index++) {
        if (strcmp(pair->entry->fields[index].name, pair->field) == 0) return &pair->entry->fields[index];
    }
    return NULL;
}

static const landing_kit_line *first_of(const ev_entry *entry) {
    const landing_kit_log *log = landing_kit_stories();
    for (uint32_t index = 0; index < log->count; index++) {
        if (log->lines[index].kind == LANDING_KIT_RECORD && landing_library.entries[log->lines[index].entry] == entry) return &log->lines[index];
    }
    return NULL;
}

static void t_a_code_of_tomorrow_is_read(ctest_t *test) {
    static const name_pair codes[] = {
        {&landing_offered_entry, "word_kind"}, {&landing_offered_entry, "source"},  {&landing_held_entry, "why"},      {&landing_left_entry, "why"},
        {&landing_left_entry, "refusal"},      {&landing_asked_entry, "form"},      {&landing_asked_entry, "use"},     {&landing_asked_entry, "why"},
        {&landing_told_entry, "verdict"},      {&landing_told_entry, "level"},      {&landing_told_entry, "reason"},   {&landing_dropped_entry, "why"},
        {&landing_said_entry, "program"},      {&landing_said_entry, "result"},     {&landing_said_entry, "refusal"},  {&landing_good_entry, "state"},
        {&landing_door_entry, "reason"},       {&landing_door_entry, "state"},      {&landing_door_entry, "way"},      {&landing_task_wanted_entry, "why"},
        {&landing_offered_entry, "class"},     {&landing_joined_entry, "class"},    {&landing_opened_entry, "line"},   {&landing_offered_entry, "tree_kind"},
        {&landing_asked_entry, "tree_kind"},   {&landing_opened_entry, "tree_kind"}, {&landing_landed_entry, "tree_kind"}, {&landing_good_entry, "tree_kind"},
    };
    CHECK_EQ_U64(test, sizeof codes / sizeof codes[0], CODES);
    for (size_t index = 0; index < CODES; index++) {
        const ev_field *field = field_of(&codes[index]);
        const landing_kit_line *line = first_of(codes[index].entry);
        CHECK(test, field != NULL && line != NULL && landing_kit_crosses(codes[index].entry));
        if (field == NULL || line == NULL) return;
        memcpy(bytes, line->payload.bytes, line->payload.len);
        bytes[field->offset] = CODE_OF_TOMORROW;
        CHECK_EQ_U64(test, field->count, 1);
        CHECK_EQ_U64(test, field->scalar, EV_U8);
        CHECK(test, landing_kit_valid(line->entry, (ev_bytes){.bytes = bytes, .len = line->payload.len}));
    }
}

static void t_each_entry_that_goes_out_names_its_project(ctest_t *test) {
    uint32_t found = 0;
    for (uint32_t place = 0; place < LANDING_KIT_ENTRIES; place++) {
        const name_pair pair = {landing_library.entries[place], "project"};
        if (!landing_kit_crosses(pair.entry)) continue;
        const ev_field *field = field_of(&pair);
        found++;
        CHECK_EQ_STR(test, field != NULL ? pair.entry->name : "no project", pair.entry->name);
        if (field == NULL) continue;
        CHECK_EQ_U64(test, field->scalar, EV_U32);
        CHECK(test, field->bounded && field->low == 1);
    }
    CHECK_EQ_U64(test, found, OVER_THE_LINK);
}

static bool is_listed(const name_pair *pairs, size_t count, const ev_entry *entry, const char *field) {
    for (size_t index = 0; index < count; index++) {
        if (pairs[index].entry == entry && strcmp(pairs[index].field, field) == 0) return true;
    }
    return false;
}

static void t_no_text_of_a_person(ctest_t *test) {
    static const name_pair texts[] = {
        {&landing_brought_entry, "folders_bytes"},    {&landing_offered_entry, "folders_bytes"},   {&landing_agreed_entry, "folders_bytes"},
        {&landing_left_entry, "name_bytes"},          {&landing_left_entry, "folder_bytes"},       {&landing_left_entry, "paths_bytes"},
        {&landing_fitted_entry, "paths_bytes"},       {&landing_fitted_entry, "folders_bytes"},    {&landing_check_named_entry, "name_bytes"},
        {&landing_check_named_entry, "folder_bytes"}, {&landing_asked_entry, "question_bytes"},    {&landing_owed_entry, "folder_bytes"},
        {&landing_copy_wanted_entry, "place_bytes"},  {&landing_copy_wanted_entry, "name_bytes"},  {&landing_copied_entry, "place_bytes"},
        {&landing_task_wanted_entry, "name_bytes"},   {&landing_task_wanted_entry, "folder_bytes"},
    };
    uint32_t found = 0;
    for (uint32_t place = 0; place < LANDING_KIT_ENTRIES; place++) {
        const ev_entry *entry = landing_library.entries[place];
        for (uint32_t index = 0; index < entry->field_count; index++) {
            const ev_field *field = &entry->fields[index];
            CHECK(test, field->scalar != EV_CHAR && (field->count == 1 || field->count == LANDING_DIGEST_BYTES));
            if (field->role != EV_TAIL_PART) continue;
            CHECK(test, is_listed(texts, sizeof texts / sizeof texts[0], entry, field->name));
            found++;
        }
    }
    CHECK_EQ_U64(test, found, sizeof texts / sizeof texts[0]);
}

static void t_the_size_of_one_landing(ctest_t *test) {
    const landing_kit_log *log = landing_kit_stories();
    uint32_t stored = 0;
    uint32_t records = 0;
    for (uint32_t index = 0; index < log->count; index++) {
        const landing_kit_line *line = &log->lines[index];
        if (line->kind != LANDING_KIT_RECORD || line->story != USUAL_LANDING) continue;
        stored += EV_RECORD_EVENT_OVERHEAD + (line->payload.len + ALIGNED - 1) / ALIGNED * ALIGNED;
        records++;
    }
    CHECK_EQ_U64(test, records, RECORDS);
    CHECK_EQ_U64(test, stored, STORED);
}

CTEST_SUITE("landing_border",
            {"a_code_of_tomorrow_is_read", t_a_code_of_tomorrow_is_read},
            {"each_entry_that_goes_out_names_its_project", t_each_entry_that_goes_out_names_its_project},
            {"no_text_of_a_person", t_no_text_of_a_person},
            {"the_size_of_one_landing", t_the_size_of_one_landing})
