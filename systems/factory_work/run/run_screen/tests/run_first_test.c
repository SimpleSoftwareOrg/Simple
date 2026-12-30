#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/said/said.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum { STORED = 4096, SAID = 512, LONG = 2000, LONG_MOST = 260 };

typedef struct sentence_pair {
    const char *message;
    const char *wanted;
} sentence_pair;

static char stored_room[STORED];
static char said_room[SAID];

static const char *first_of(const char *message, uint8_t kind) {
    said_facts facts = {.mark = said_facts_mark, .message = kind, .whole = 1};
    core_buf_t stored;
    core_buf_t line;
    facts.message_bytes = strlen(message) & UINT16_MAX;
    facts.message_shown = facts.message_bytes;
    (void)core_buf_init(&stored, stored_room, sizeof stored_room);
    (void)core_buf_init(&line, said_room, sizeof said_room);
    said_put_facts(&stored, &facts, message);
    run_screen_say_first(&line, core_buf_str(&stored));
    return core_buf_cstr(&line);
}

static void t_the_first_sentence_that_tells_something(ctest_t *test) {
    static const sentence_pair pairs[] = {
        {"The clock shows seconds. Tests added. More.", "The clock shows seconds. Tests added."},
        {"The clock shows the seconds, the minutes and the hours. Tests added.", "The clock shows the seconds, the minutes and the hours."},
        {"Not done. The clock shows no seconds.", "Not done. The clock shows no seconds."},
        {"It failed.\n\n## Why\n\nThe clock stands still. More.", "It failed. The clock stands still."},
        {"Done.", "Done."},
        {"These points are not met:\n- The clock shows seconds.", "These points are not met: The clock shows seconds."},
        {"`clock.c` does not build.\nAll other tests pass.", "clock.c does not build. All other tests pass."},
        {"Not done. `clock.c` does not build.\nAll other tests pass.", "Not done. clock.c does not build."},
        {"## Summary\n\nThe clock shows seconds.", "The clock shows seconds."},
        {"What changed:\n- **Clock**: it shows `seconds` now\n- more", "What changed: Clock: it shows seconds now"},
        {"```c\n| a | b |\n> It works again!", "It works again!"},
        {"Version 1.2 of the clock is out", "Version 1.2 of the clock is out"},
        {"Updated [table.md](file:///work/docs/table.md#L92), and [`clock.c`](clock.c).", "Updated table.md, and clock.c."},
        {"See [the clock](clock_(new).md) now.", "See the clock now."},
        {"It holds a[2] and [x] and [half](open now", "It holds a[2] and [x] and [half](open now"},
        {"\n \n", ""}, {"# Only a heading", ""}, {"Only this:", "Only this:"}, {"", ""}};
    for (size_t index = 0; index < sizeof pairs / sizeof pairs[0]; index++) {
        CHECK_EQ_STR(test, first_of(pairs[index].message, SAID_MESSAGE), pairs[index].wanted);
    }
}

static void t_a_key_in_the_sentence_is_hidden(ctest_t *test) {
    const char *line = first_of("The key ghp_0123456789abcdefghijABCDEFGHIJ012345 was in the file.", SAID_MESSAGE);
    CHECK(test, strstr(line, "0123456789") == NULL);
    CHECK(test, strstr(line, "The key ") != NULL && strstr(line, "***") != NULL);
    CHECK_EQ_STR(test, first_of("KEY=\"ab. cdefghij\" is what I used.", SAID_MESSAGE), "KEY=\"***\" is what I used.");
    CHECK_EQ_STR(test, first_of("Done with\nPASSWORD=\"ab\ncd. efghij\" now.", SAID_MESSAGE), "Done with. PASSWORD=\"***");
    CHECK(test, strstr(first_of("See [ghp_0123456789abcdefghijABCDEFGHIJ012345](x) here.", SAID_MESSAGE), "0123456789") == NULL);
}

static void t_a_long_sentence_is_cut_and_other_words_are_none(ctest_t *test) {
    static char message[LONG + 1];
    memset(message, 'W', LONG);
    CHECK(test, strlen(first_of(message, SAID_MESSAGE)) < LONG_MOST);
    CHECK(test, strlen(first_of(message, SAID_MESSAGE)) > 0);
    CHECK_EQ_STR(test, first_of("The clock shows seconds.", SAID_NO_MESSAGE), "");
}

static void t_what_is_not_stored_says_nothing(ctest_t *test) {
    static const char broken[] = "not a record";
    core_buf_t line;
    (void)core_buf_init(&line, said_room, sizeof said_room);
    run_screen_say_first(&line, (core_str_t){0});
    run_screen_say_first(&line, core_str_from_cstr(broken));
    CHECK_EQ_U64(test, core_buf_len(&line), 0);
}

CTEST_SUITE("run_first",
            {"the_first_sentence_that_tells_something", t_the_first_sentence_that_tells_something},
            {"a_key_in_the_sentence_is_hidden", t_a_key_in_the_sentence_is_hidden},
            {"a_long_sentence_is_cut_and_other_words_are_none", t_a_long_sentence_is_cut_and_other_words_are_none},
            {"what_is_not_stored_says_nothing", t_what_is_not_stored_says_nothing})
