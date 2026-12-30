#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendiff/tests/screendiff_kit.h"

enum { MANY_TEXT_BYTES = 8192, MANY_LONG_BYTES = 400, ROOM_BYTES = 32768 };

static char many_texts[2][MANY_TEXT_BYTES];
static char many_long[MANY_LONG_BYTES + 1];

static const char *many_buttons(uint32_t side, uint32_t buttons, uint32_t words) {
    core_buf_t out;
    CORE_BUF_START(&out, many_texts[side]);
    core_buf_put_str(&out, core_str_from_cstr("{'document':[{'id':'z','component':'Row'}"));
    for (uint32_t index = 0; index < buttons + words; index++) {
        core_buf_put_str(&out, core_str_from_cstr(index < buttons ? ",{'id':'b" : ",{'id':'w"));
        core_buf_put_u64(&out, index);
        core_buf_put_str(&out, core_str_from_cstr(index < buttons ? "','action':{'event':{'name':'post." : "','text':'"));
        core_buf_put_str(&out, core_str_from_cstr(side == 0 ? "one" : "two"));
        core_buf_put_str(&out, core_str_from_cstr(index < buttons ? "'}}}" : "'}"));
    }
    core_buf_put_str(&out, core_str_from_cstr("]}"));
    return core_buf_overflow(&out) ? "" : core_buf_cstr(&out);
}

static const char *many_more(uint32_t buttons, uint32_t words) {
    static char more[128];
    core_buf_t out;
    CORE_BUF_START(&out, more);
    const char *before = many_buttons(0, buttons, words);
    const char *told = screendiff_kit_told(false, before, many_buttons(1, buttons, words));
    screendiff_more(&screendiff_kit_found, screendiff_shown(&screendiff_kit_found), &out);
    return strstr(told, core_buf_cstr(&out)) == NULL ? "not told" : core_buf_cstr(&out);
}

static void t_the_rest_is_counted(ctest_t *test) {
    CHECK_EQ_STR(test, many_more(0, SCREENDIFF_LINES), "");
    CHECK_EQ_STR(test, many_more(0, SCREENDIFF_LINES + 1), "And 1 more change.");
    CHECK_EQ_STR(test, many_more(2, SCREENDIFF_LINES + 2), "And 4 more changes.");
    CHECK_EQ_U64(test, screendiff_kit_found.weighty, 2);
    CHECK_EQ_STR(test, many_more(SCREENDIFF_LINES + 1, 3), "And 4 more changes, 1 of them in what its buttons do, when they are shown or what it reads.");
    CHECK_EQ_STR(test, many_more(SCREENDIFF_LINES + 3, 0), "And 3 more changes, all in what its buttons do, when they are shown or what it reads.");
    CHECK_EQ_STR(test, many_more(SCREENDIFF_LINES + 1, 0), "And 1 more change, in what its buttons do, when they are shown or what it reads.");
}

static const char *long_told(char sign, char last) {
    static char texts[2][MANY_LONG_BYTES + 40];
    for (uint32_t side = 0; side < 2; side++) {
        core_buf_t out;
        CORE_BUF_START(&out, texts[side]);
        memset(many_long, sign, MANY_LONG_BYTES);
        if (side == 1) many_long[MANY_LONG_BYTES - 1] = last;
        core_buf_put_str(&out, core_str_from_cstr("{'title':'"));
        core_buf_put_str(&out, core_str_from_cstr(many_long));
        core_buf_put_str(&out, core_str_from_cstr("'}"));
    }
    return screendiff_kit_told(false, texts[0], texts[1]);
}

static void t_long_words_are_cut(ctest_t *test) {
    const char *told = long_told('a', 'b');
    CHECK(test, strstr(told, "\n- The block is called \"aaaa") != NULL && strstr(told, "a\xE2\x80\xA6\", before \"aaa") != NULL);
    CHECK(test, strlen(told) < 200);
}

static void t_only_what_differs_of_a_long_text(ctest_t *test) {
    static const char before[] = "{'says':'One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen'}";
    static const char after[] = "{'says':'One two three four five six seven eight nine TEN eleven twelve thirteen fourteen fifteen sixteen seventeen'}";
    CHECK_EQ_STR(test, screendiff_kit_told(false, before, after), "\n- Its description is \"TEN\", before \"ten\".");
}

static void t_too_little_room_is_no_answer(ctest_t *test) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char small[64];
    core_arena_t arena;
    const screendiff_ask ask = {.before = core_str_from_cstr("{\"title\":\"a\"}"), .after = core_str_from_cstr("{\"title\":\"b\"}")};
    CORE_ARENA_START(&arena, small);
    CHECK(test, !screendiff_read(&ask, &arena, &screendiff_kit_found));
    CHECK_EQ_U64(test, core_arena_used(&arena), 0);
    CHECK_EQ_U64(test, screendiff_kit_found.count, 0);
}

static uint32_t room_told(size_t bytes, char *told, size_t room) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char whole[ROOM_BYTES];
    core_arena_t arena;
    core_buf_t out;
    const screendiff_ask ask = {.before = core_str_from_cstr(many_texts[0]), .after = core_str_from_cstr(many_texts[1])};
    if (!core_arena_init(&arena, whole, bytes) || !core_buf_init(&out, told, room)) return 0;
    if (!screendiff_read(&ask, &arena, &screendiff_kit_found)) return 0;
    screendiff_tell(&screendiff_kit_found, &out);
    return screendiff_kit_found.count;
}

static void t_with_less_room_the_answer_is_whole_or_none(ctest_t *test) {
    static char wanted[MANY_TEXT_BYTES];
    static char told[MANY_TEXT_BYTES];
    uint32_t none = 0;
    for (uint32_t side = 0; side < 2; side++) {
        (void)snprintf(many_texts[side], MANY_TEXT_BYTES,
                       "{\"document\":[{\"id\":\"a\",\"action\":{\"event\":{\"name\":\"some.deed\",\"context\":{\"how_many\":%u}}},\"child\":\"b\"},"
                       "{\"id\":\"b\",\"juiShown\":{\"@path\":\"due_%u\"},\"text\":{\"@call\":\"f\",\"args\":{\"then\":\"Go %u\",\"n\":%u}}}],"
                       "\"narrow\":[{\"id\":\"b\",\"text\":\"Go %u\"}]}",
                       side, side, side, side, side);
    }
    uint32_t count = room_told(ROOM_BYTES, wanted, sizeof wanted);
    CHECK(test, count >= 5);
    for (size_t bytes = 0; bytes < ROOM_BYTES; bytes += 8) {
        if (room_told(bytes, told, sizeof told) == 0) none++;
        else CHECK_EQ_STR(test, told, wanted);
    }
    CHECK(test, none > 0 && none < ROOM_BYTES / 8);
}

CTEST_SUITE("screendiff", {"the_rest_is_counted", t_the_rest_is_counted}, {"long_words_are_cut", t_long_words_are_cut},
            {"only_what_differs_of_a_long_text", t_only_what_differs_of_a_long_text}, {"too_little_room_is_no_answer", t_too_little_room_is_no_answer},
            {"with_less_room_the_answer_is_whole_or_none", t_with_less_room_the_answer_is_whole_or_none})
