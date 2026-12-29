#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/fmt/nameno/nameno.h"
#include "systems/factory_checks/book/catalog/checks_book_stories.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

enum { STORIES = 16, SHOWN = 80, LINE_ROOM = 512, NAME_ROOM = 200 };

typedef struct walk {
    uint64_t before;
    uint32_t counts[BOOK_KIT_ENTRIES];
} walk;

typedef struct repeated {
    core_str_t rest;
    uint64_t times;
    uint64_t stride;
    uint64_t first;
} repeated;

static book_kit_record record;
static char shown[SHOWN];
static char line_room[LINE_ROOM];
static char name_room[NAME_ROOM];

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static void expect(ctest_t *test, core_str_t line, bool holds) {
    size_t length = line.len < SHOWN - 1 ? line.len : SHOWN - 1;
    memset(shown, 0, sizeof shown);
    if (!holds) memcpy(shown, line.ptr, length);
    CHECK_EQ_STR(test, shown, "");
}

static bool number_is_of_the_name(void) {
    core_buf_t whole;
    uint64_t number = 0;
    uint64_t check = 0;
    if (record.entry != BOOK_KIT_KNOWN) return true;
    memcpy(&check, record.bytes, sizeof check);
    if (!core_buf_init(&whole, name_room, sizeof name_room)) return false;
    core_buf_put_str(&whole, word("shop:"));
    core_buf_put_str(&whole, (core_str_t){(const char *)record.bytes + BOOK_KNOWN_BYTES, record.length - BOOK_KNOWN_BYTES});
    return nameno_check(core_buf_str(&whole), &number) && number == check;
}

static void take(ctest_t *test, walk *story, core_str_t line) {
    bool good = book_kit_read(line, &record);
    if (good) story->counts[record.entry]++;
    good = good && book_kit_is_valid(&record) && book_kit_is_sound(&record) && number_is_of_the_name();
    expect(test, line, good && record.number > story->before);
    story->before = record.number;
}

static bool next_number(core_str_t *rest, uint64_t *number) {
    core_str_t part;
    (void)core_str_split_once(*rest, word(" "), &part, rest);
    return core_parse_u64(part, number);
}

static size_t digits_at_end(core_str_t text) {
    size_t digits = 0;
    while (digits < text.len && text.ptr[text.len - 1 - digits] >= '0' && text.ptr[text.len - 1 - digits] <= '9') digits++;
    return digits;
}

static void put_word(core_buf_t *into, core_str_t text, uint64_t turn) {
    core_str_t head;
    core_str_t step;
    uint64_t first = 0;
    uint64_t each = 0;
    core_buf_put_char(into, ' ');
    if (!core_str_split_once(text, word("+"), &head, &step) || !core_parse_u64(step, &each)) {
        core_buf_put_str(into, text);
        return;
    }
    size_t digits = digits_at_end(head);
    (void)core_parse_u64((core_str_t){head.ptr + head.len - digits, digits}, &first);
    core_buf_put_str(into, (core_str_t){head.ptr, head.len - digits});
    core_buf_put_u64(into, first + turn * each);
}

static core_str_t line_of(const repeated *from, uint64_t turn) {
    core_buf_t into;
    core_str_t rest = from->rest;
    if (!core_buf_init(&into, line_room, sizeof line_room)) return (core_str_t){0};
    core_buf_put_u64(&into, from->first + turn * from->stride);
    while (rest.len > 0) {
        core_str_t part;
        (void)core_str_split_once(rest, word(" "), &part, &rest);
        put_word(&into, part, turn);
    }
    return core_buf_overflow(&into) ? (core_str_t){0} : core_buf_str(&into);
}

static void take_repeated(ctest_t *test, walk *story, core_str_t line) {
    repeated from = {.rest = line};
    CHECK(test, next_number(&from.rest, &from.times) && next_number(&from.rest, &from.stride) && next_number(&from.rest, &from.first));
    for (uint64_t turn = 0; turn < from.times; turn++) take(test, story, line_of(&from, turn));
}

static void t_every_record_of_the_stories_passes_layout_values_and_rules(ctest_t *test) {
    static const uint32_t wanted[BOOK_KIT_ENTRIES] = {1272, 21, 518, 23, 3, 15, 3, 2, 87, 103, 88, 21};
    walk story = {0};
    uint32_t stories = 0;
    core_str_t line;
    core_str_t rest = {(const char *)checks_book_stories, checks_book_stories_len};
    while (core_str_split_once(rest, word("\n"), &line, &rest)) {
        if (core_str_starts_with(line, word("## "))) {
            stories++;
            story.before = 0;
        }
        if (line.len > 0 && line.ptr[0] >= '0' && line.ptr[0] <= '9') take(test, &story, line);
        if (core_str_starts_with(line, word("repeat "))) take_repeated(test, &story, (core_str_t){line.ptr + 7, line.len - 7});
    }
    CHECK_EQ_U64(test, rest.len, 0);
    CHECK_EQ_U64(test, stories, STORIES);
    for (size_t index = 0; index < BOOK_KIT_ENTRIES; index++) CHECK_EQ_U64(test, story.counts[index], wanted[index]);
}

static void t_a_repeated_line_goes_up(ctest_t *test) {
    repeated from = {.rest = word("part_taken first=1+64 part=9+1 parts=18 check=n:c98+1 | check:c98+1"), .times = 3, .stride = 2, .first = 80};
    CHECK(test, core_str_eq(line_of(&from, 0), word("80 part_taken first=1 part=9 parts=18 check=n:c98 | check:c98")));
    CHECK(test, core_str_eq(line_of(&from, 2), word("84 part_taken first=129 part=11 parts=18 check=n:c100 | check:c100")));
}

static void t_a_line_becomes_these_bytes(ctest_t *test) {
    static const unsigned char want[BOOK_LOOKED_BYTES + BOOK_HELD_ROW_BYTES] = {
        0x1C, 0x2F, 0, 0, 0, 0, 0, 0, 0xA4, 0x51, 0, 0, 7, 0, 0, 0,
        4, 0, 0, 0, 2, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0xFF, 1, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0,
    };
    CHECK(test, book_kit_read(word("12130 looked list=12060 day=20900 next=7 looked=4 moved=2 held=1 rule=1 | check=511 corner=2"), &record));
    CHECK_EQ_U64(test, record.number, 12130);
    CHECK_EQ_MEM(test, record.bytes, record.length, want, sizeof want);
}

static void t_a_wrong_line_is_no_record(ctest_t *test) {
    static const char *const lines[] = {
        "looked list=1",
        "1 looks list=1",
        "1 looked lists=1",
        "1 looked list",
        "1 looked list=1x",
        "1 looked list=n:a rule=n:b",
        "1 looked held=65536",
        "1 looked held=1 | corners=1",
        "1 missed tree=5",
        "1 noisy why=1 | check=1",
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) CHECK(test, !book_kit_read(word(lines[index]), &record));
    CHECK(test, book_kit_read(word("1 looked list=1 day=1 rule=1 held=1"), &record));
    CHECK(test, !book_kit_is_valid(&record));
}

CTEST_SUITE("book_stories",
            {"every_record_of_the_stories_passes_layout_values_and_rules", t_every_record_of_the_stories_passes_layout_values_and_rules},
            {"a_repeated_line_goes_up", t_a_repeated_line_goes_up},
            {"a_line_becomes_these_bytes", t_a_line_becomes_these_bytes},
            {"a_wrong_line_is_no_record", t_a_wrong_line_is_no_record})
