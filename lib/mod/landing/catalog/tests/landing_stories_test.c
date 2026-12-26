#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"

enum { STORIES = 22, RECORDS = 1348, SHOWN = 512 };

static char room[SHOWN];
static core_buf_t shown;

static void show(uint64_t number, const char *what) {
    core_buf_put_char(&shown, ' ');
    core_buf_put_u64(&shown, number);
    core_buf_put_str(&shown, core_str_from_cstr(what));
}

static void t_every_line_of_the_stories_is_read(ctest_t *test) {
    const landing_kit_log *log = landing_kit_stories();
    uint32_t records = 0;
    CHECK(test, log->count < LANDING_KIT_LINES);
    CHECK_EQ_U64(test, log->lines[log->count].text.len, 0);
    for (uint32_t index = 0; index < log->count; index++) records += log->lines[index].kind == LANDING_KIT_RECORD;
    CHECK_EQ_U64(test, records, RECORDS);
    CHECK_EQ_U64(test, log->lines[log->count - 1].story, STORIES);
}

static void t_every_record_is_one_a_writer_may_write(ctest_t *test) {
    const landing_kit_log *log = landing_kit_stories();
    CHECK(test, core_buf_init(&shown, room, sizeof room));
    for (uint32_t index = 0; index < log->count; index++) {
        const landing_kit_line *line = &log->lines[index];
        if (line->kind != LANDING_KIT_RECORD) continue;
        if (!landing_kit_valid(line->entry, line->payload)) show(line->number, " is not valid");
        if (!landing_kit_sound(line->entry, line->payload)) show(line->number, " is not sound");
    }
    CHECK_EQ_STR(test, core_buf_cstr(&shown), "");
}

static void t_every_entry_is_in_a_story(ctest_t *test) {
    const landing_kit_log *log = landing_kit_stories();
    bool seen[LANDING_KIT_ENTRIES] = {false};
    for (uint32_t index = 0; index < log->count; index++) {
        if (log->lines[index].kind == LANDING_KIT_RECORD) seen[log->lines[index].entry] = true;
    }
    for (uint32_t index = 0; index < LANDING_KIT_ENTRIES; index++) CHECK(test, seen[index]);
}

CTEST_SUITE("landing_stories",
            {"every_line_of_the_stories_is_read", t_every_line_of_the_stories_is_read},
            {"every_record_is_one_a_writer_may_write", t_every_record_is_one_a_writer_may_write},
            {"every_entry_is_in_a_story", t_every_entry_is_in_a_story})
