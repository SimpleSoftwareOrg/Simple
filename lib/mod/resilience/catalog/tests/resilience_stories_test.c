#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/mod/resilience/catalog/resilience_stories.h"
#include "lib/mod/resilience/catalog/tests/resilience_kit.h"

enum { STORIES = 23, RECORDS = 447, WARNINGS = 22, LINE_ROOM = 256 };

typedef struct tally {
    uint32_t stories;
    uint32_t records;
    uint32_t entries;
    uint32_t warned;
    uint32_t over;
    uint64_t last;
} tally;

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static bool of_another_catalog(core_str_t line) {
    return core_str_starts_with(line, word("rt.")) || core_str_starts_with(line, word("clock."));
}

static const char *judge(core_str_t line, tally *seen) {
    resilience_kit_record record;
    if (of_another_catalog(line)) return "";
    if (!resilience_kit_read(line, &record)) return "not read";
    if (!resilience_kit_valid(&record)) return "outside of a range";
    seen->records++;
    seen->entries |= 1u << record.entry;
    if (resilience_library.entries[record.entry] == &resilience_warned_entry) seen->warned |= 1u << record.bytes[offsetof(resilience_warned, what)];
    if (resilience_library.entries[record.entry] == &resilience_over_entry) seen->over |= 1u << record.bytes[offsetof(resilience_over, what)];
    return resilience_kit_sound(&record) ? "" : "not sound";
}

static const char *read_event(core_str_t line, tally *seen) {
    uint64_t number = 0;
    if (!core_parse_u64(resilience_kit_next(&line, " "), &number) || number <= seen->last) return "number";
    seen->last = number;
    if (!core_str_starts_with(resilience_kit_next(&line, " "), word("@"))) return "second";
    return judge(line, seen);
}

static const char *read_line(core_str_t line, tally *seen) {
    if (core_str_starts_with(line, word("## "))) {
        seen->last = 0;
        seen->stories++;
        return "";
    }
    if (core_str_starts_with(line, word("# ")) || core_str_starts_with(line, word("= ")) || core_str_starts_with(line, word("! "))) return "";
    return read_event(line, seen);
}

static void t_every_line_of_the_stories_is_one_a_writer_may_write(ctest_t *test) {
    core_str_t rest = {(const char *)resilience_stories, resilience_stories_len};
    tally seen = {0};
    while (rest.len > 0) {
        static char room[LINE_ROOM];
        core_buf_t shown;
        core_str_t line = resilience_kit_next(&rest, "\n");
        const char *fault = read_line(line, &seen);
        if (fault[0] == 0) continue;
        CHECK(test, core_buf_init(&shown, room, sizeof room));
        core_buf_put_str(&shown, line);
        CHECK_EQ_STR(test, core_buf_cstr(&shown), fault);
    }
    CHECK_EQ_U64(test, seen.stories, STORIES + 1);
    CHECK_EQ_U64(test, seen.records, RECORDS);
    CHECK_EQ_U64(test, seen.entries, (1u << RESILIENCE_KIT_ENTRIES) - 1);
    CHECK_EQ_U64(test, seen.warned, ((1u << WARNINGS) - 1) << 1);
    CHECK_EQ_U64(test, seen.over, (((1u << WARNINGS) - 1) << 1) - (1u << RESILIENCE_WARNS_RESTORE_LATE));
}

CTEST_SUITE("resilience_stories",
            {"every_line_of_the_stories_is_one_a_writer_may_write", t_every_line_of_the_stories_is_one_a_writer_may_write})
