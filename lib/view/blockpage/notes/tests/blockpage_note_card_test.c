#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/notes/blockpage_note_card.h"

enum { CARD_DEED_BYTES = 12 };

static char card_test_room[4096];

static const char *card_test_parts(bool pressed) {
    core_buf_t out;
    if (!core_buf_init(&out, card_test_room, sizeof card_test_room - 1u)) return "";
    blockpage_note_card_parts(&out, pressed);
    card_test_room[core_buf_len(&out)] = '\0';
    return card_test_room;
}

static bool card_test_sound(const char *deed) {
    return blockpage_note_deed_sound(core_str_from_cstr(deed), CARD_DEED_BYTES);
}

static void card_test_t_a_place_for_buttons_only_where_one_is(ctest_t *test) {
    CHECK(test, strstr(card_test_parts(false), "\"children\":[\"_note__top\",\"_note__words\"]}") != NULL);
    CHECK(test, strstr(card_test_parts(false), "note.press") == NULL);
    CHECK(test, strstr(card_test_parts(true), "\"children\":[\"_note__top\",\"_note__words\",\"_note__press\"]}") != NULL);
    CHECK(test, strstr(card_test_parts(true), "\"name\":\"note.press\"") != NULL);
}

static void card_test_t_a_deed_is_a_small_name(ctest_t *test) {
    CHECK(test, card_test_sound("post.stop_2"));
    CHECK(test, card_test_sound("twelve_bytes"));
    CHECK(test, !card_test_sound("thirteen_byte"));
    CHECK(test, !card_test_sound(""));
    CHECK(test, !card_test_sound("Post"));
    CHECK(test, !card_test_sound("a\"b"));
}

CTEST_SUITE("blockpage_note_card",
            {"a_place_for_buttons_only_where_one_is", card_test_t_a_place_for_buttons_only_where_one_is},
            {"a_deed_is_a_small_name", card_test_t_a_deed_is_a_small_name})
