#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum { LINES_PLACE_ROOM = 512, LINES_PLACE_FROM = 8 };

static char lines_place_text[LINES_PLACE_ROOM];

static posting_route_ids lines_place_ids(uint8_t kind, const char *number) {
    posting_route_ids ids = {.present = 1, .count = 1, .channel = 1};
    size_t len = strlen(number);
    ids.items[0].kind = kind;
    memcpy(&ids.items[0].len, &len, sizeof ids.items[0].len);
    if (len <= sizeof ids.items[0].value) memcpy(ids.items[0].value, number, len);
    return ids;
}

static posting_lines_place lines_place_chat(const char *number, uint8_t is_test) {
    const posting_route_ids ids = lines_place_ids(1, number);
    return posting_lines_place_of(&ids, 1, is_test);
}

static bool lines_place_says(const posting_lines_moved *moved, const char *name, const char *expected) {
    posting_view_buf buf = {.data = lines_place_text, .cap = sizeof lines_place_text};
    posting_lines_put_moved(&buf, moved, core_str_from_cstr(name));
    return !buf.overflow && core_str_eq((core_str_t){lines_place_text, buf.used}, core_str_from_cstr(expected));
}

static void t_only_the_last_four_of_a_long_number_are_kept(ctest_t *test) {
    static const char number[] = "-1009998887776";
    for (size_t from = 0; from < sizeof number - 1u; from++) {
        const posting_lines_place place = lines_place_chat(number + from, 0);
        const bool is_long = sizeof number - 1u - from >= LINES_PLACE_FROM;
        CHECK_EQ_U64(test, place.kind, 1);
        CHECK_EQ_U64(test, place.ending_bytes, is_long ? POSTING_LINES_ENDING : 0);
        CHECK_EQ_MEM(test, place.ending, sizeof place.ending, is_long ? "7776" : "\0\0\0\0", sizeof place.ending);
    }
}

static void t_every_kind_of_place_has_its_name(ctest_t *test) {
    static const char *const names[POSTING_ROUTE_PLACE_KINDS] = {" Now it goes to chat ending in 0042.", " Now it goes to page ending in 0042.",
                                                                 " Now it goes to account ending in 0042.", " Now it goes to location ending in 0042.",
                                                                 " Now it goes to member ending in 0042.", " Now it goes to channel ending in 0042.",
                                                                 " Now it goes to user ending in 0042."};
    for (uint8_t kind = 1; kind <= POSTING_ROUTE_PLACE_KINDS; kind++) {
        const posting_route_ids ids = lines_place_ids(kind, "1000000042");
        const posting_lines_moved moved = {.now = posting_lines_place_of(&ids, kind, 0)};
        CHECK(test, lines_place_says(&moved, "", names[kind - 1u]));
        CHECK_EQ_U64(test, posting_lines_place_of(&ids, 8, 0).kind, 0);
        CHECK_EQ_U64(test, posting_lines_place_of(&ids, kind == 1 ? 2 : 1, 0).kind, 0);
    }
    CHECK_EQ_U64(test, posting_lines_place_of(NULL, 1, 1).kind, 0);
}

static void t_the_old_place_the_new_one_and_the_bot_are_named(ctest_t *test) {
    posting_lines_moved moved = {.now = lines_place_chat("-1001111115678", 0), .shown = lines_place_chat("-1001111111234", 1)};
    CHECK(test, lines_place_says(&moved, "Test room", " It was shown for chat ending in 1234 with the TEST bot. Now it goes to chat ending in"
                                                      " 5678, channel \"Test room\"."));
    moved.shown = lines_place_chat("-1002222225678", 0);
    CHECK(test, lines_place_says(&moved, "", " It was shown for chat ending in 5678. Now it goes to another chat ending in 5678."));
    moved.now.is_test = 1;
    CHECK(test, lines_place_says(&moved, "", " It was shown for chat ending in 5678. Now it goes to chat ending in 5678 with the TEST bot."));
    moved.shown = lines_place_chat("-42", 0);
    CHECK(test, lines_place_says(&moved, "", " It was shown for chat with a short number. Now it goes to chat ending in 5678 with the TEST bot."));
    moved.has_new_words = true;
    CHECK(test, lines_place_says(&moved, "", " It was shown for chat with a short number. Now it goes to chat ending in 5678 with the TEST bot."
                                             " Something else on the sheet changed too."));
    moved = (posting_lines_moved){.now = {0}, .shown = moved.now};
    CHECK(test, lines_place_says(&moved, "Test room", ""));
}

static void t_what_is_packed_is_read_again(ctest_t *test) {
    static const char *const numbers[3] = {"", "-42", "-1001111111234"};
    for (uint32_t index = 0; index < 12u; index++) {
        const posting_lines_moved moved = {.has_new_words = index % 3u == 0, .now = lines_place_chat("-1001111115678", (index & 1u) != 0 ? 1u : 0u),
                                           .shown = lines_place_chat(numbers[index / 4u], (index & 2u) != 0 && index >= 4u ? 1u : 0u)};
        char packed[POSTING_LINES_MOVED_BYTES + 1] = {0};
        posting_lines_moved back;
        const size_t len = posting_lines_pack_moved(&moved, packed);
        CHECK(test, len >= 6u && len <= POSTING_LINES_MOVED_BYTES);
        CHECK(test, posting_lines_read_moved((core_str_t){packed, len}, &back));
        if (moved.shown.kind == 0) back.shown.is_test = moved.shown.is_test;
        CHECK_EQ_MEM(test, &back, sizeof back, &moved, sizeof moved);
    }
    CHECK_EQ_U64(test, posting_lines_pack_moved(&(posting_lines_moved){.has_new_words = true}, lines_place_text), 0);
}

static void t_other_bytes_are_no_place(ctest_t *test) {
    static const char *const texts[] = {"", " ", "1", "0L", "8L", "1X", "1L123", "1L12345", "1L1234 ", "1L1234  ", "1L1234 0L", "1L1234 1L5678 ",
                                        "1L1234 1L5678 1", "-1001111111234", "+", " +", "1L1234 +", "1L1234++"};
    posting_lines_moved moved;
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        CHECK(test, !posting_lines_read_moved(core_str_from_cstr(texts[index]), &moved));
    }
    CHECK(test, !posting_lines_read_moved((core_str_t){NULL, 0}, &moved));
}

CTEST_SUITE("posting_lines_place",
            {"only_the_last_four_of_a_long_number_are_kept", t_only_the_last_four_of_a_long_number_are_kept},
            {"every_kind_of_place_has_its_name", t_every_kind_of_place_has_its_name},
            {"the_old_place_the_new_one_and_the_bot_are_named", t_the_old_place_the_new_one_and_the_bot_are_named},
            {"what_is_packed_is_read_again", t_what_is_packed_is_read_again},
            {"other_bytes_are_no_place", t_other_bytes_are_no_place})
