#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/drawnsigns/tests/drawnsigns_kit.h"

enum {
    DT_ARENA = 1048576,
    DT_BUF = 64,
    DT_SKIN_FIRST = 0x1F3FB,
    DT_SKIN_COUNT = 5,
    DT_PLAIN_BIT = 0x10,
    DT_DIFF_BIT = 0x20,
    DT_POS_MASK = 0x0F,
    DT_HOSTILE_BYTES = 8192
};

static const char dt_post_font_json[] =
    "{\"version\":1,\"faces\":[{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":["
    "{\"first\":32,\"advances\":[250,250,500,500,500,500,500,250,500,500,500,500,250,500,250,500,500,500,500,500,"
    "500,500,500,500,500,500,250,250,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,1000,"
    "500,500,500,500,500,500,500,500,500,1000,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,"
    "500,250,500,500,250,1000,500,500,500,500,500,500,500,500,500,1000,500,500,500,500,250,500,500]},"
    "{\"first\":169,\"advances\":[600]},"
    "{\"first\":174,\"advances\":[600]},"
    "{\"first\":1040,\"advances\":[600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,"
    "600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600]},"
    "{\"first\":1105,\"advances\":[600]},"
    "{\"first\":8482,\"advances\":[700]},"
    "{\"first\":9633,\"advances\":[600]}],"
    "\"maxKerning\":[]}],\"drawnAsSpace\":[],\"drawnAsNothing\":[[0,31],[127,159],[65024,65039]],\"drawnOnlyAtBreaks\":[]}";

static const char dt_empty_font_json[] =
    "{\"version\":1,\"faces\":[{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":["
    "{\"first\":65,\"advances\":[500]}],"
    "\"maxKerning\":[]}],\"drawnAsSpace\":[],\"drawnAsNothing\":[[0,31],[127,159],[65024,65039]],\"drawnOnlyAtBreaks\":[]}";

static screenframe_signs dt_post_signs;
static screenframe_letters dt_post_face;
static screenframe_signs dt_empty_signs;
static screenframe_letters dt_empty_face;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char dt_post_mem[DT_ARENA];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char dt_empty_mem[DT_ARENA];

static const screenframe_letters *dt_empty_letters(void) {
    core_arena_t arena;
    if (dt_empty_signs.face_count == 0) {
        (void)core_arena_init(&arena, dt_empty_mem, sizeof dt_empty_mem);
        (void)screenframe_signs_read(&dt_empty_signs, core_str_from_cstr(dt_empty_font_json), &arena);
        dt_empty_face = (screenframe_letters){
            .signs = &dt_empty_signs,
            .family = core_str_from_cstr("plain"),
            .weight = core_str_from_cstr("regular"),
            .of_this_page = true,
            .as_they_stand = true,
        };
    }
    return &dt_empty_face;
}

static const screenframe_letters *dt_post_letters(void) {
    core_arena_t arena;
    if (dt_post_signs.face_count == 0) {
        (void)core_arena_init(&arena, dt_post_mem, sizeof dt_post_mem);
        (void)screenframe_signs_read(&dt_post_signs, core_str_from_cstr(dt_post_font_json), &arena);
        dt_post_face = (screenframe_letters){
            .signs = &dt_post_signs,
            .family = core_str_from_cstr("plain"),
            .weight = core_str_from_cstr("regular"),
            .of_this_page = true,
            .as_they_stand = true,
        };
    }
    return &dt_post_face;
}

static void dt_put_utf8(core_buf_t *out, uint32_t point) {
    if (point < 0x80) {
        core_buf_put_char(out, (char)point);
    } else if (point < 0x800) {
        core_buf_put_char(out, (char)(unsigned char)(0xC0 | (point >> 6)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | (point & 0x3F)));
    } else if (point < 0x10000) {
        core_buf_put_char(out, (char)(unsigned char)(0xE0 | (point >> 12)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | ((point >> 6) & 0x3F)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | (point & 0x3F)));
    } else {
        core_buf_put_char(out, (char)(unsigned char)(0xF0 | (point >> 18)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | ((point >> 12) & 0x3F)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | ((point >> 6) & 0x3F)));
        core_buf_put_char(out, (char)(unsigned char)(0x80 | (point & 0x3F)));
    }
}

static void dt_expect_browser(ctest_t *test, core_str_t text) {
    const screenframe_letters *letters = dt_empty_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    drawnsigns_sign sign = {0};
    CHECK(test, drawnsigns_kit_walk_one(text, letters, bundle, &sign));
    CHECK_EQ_U64(test, sign.bytes, text.len);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_BROWSER);
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count(text, letters, bundle), 1);
    CHECK(test, drawnsigns_kit_table_knows(text));
}

static void dt_build_join(core_buf_t *out, const uint32_t *parts, uint8_t count, const uint32_t *tones) {
    for (uint8_t index = 0; index < count; index++) {
        if (index > 0) dt_put_utf8(out, 0x200D);
        dt_put_utf8(out, parts[index]);
        if (tones != NULL && tones[index] != 0) dt_put_utf8(out, tones[index]);
    }
}

static uint32_t dt_check_join_one(ctest_t *test, const uint32_t *parts, uint8_t count, uint8_t slot) {
    char mem[DT_BUF];
    core_buf_t out;
    for (uint32_t tone = 0; tone < DT_SKIN_COUNT; tone++) {
        uint32_t tones[DRAWNSIGNS_JOIN_PARTS_MAX] = {0};
        tones[slot] = DT_SKIN_FIRST + tone;
        CHECK(test, core_buf_init(&out, mem, sizeof mem));
        dt_build_join(&out, parts, count, tones);
        dt_expect_browser(test, core_buf_str(&out));
    }
    return DT_SKIN_COUNT;
}

static uint32_t dt_check_join_two(ctest_t *test, const uint32_t *parts, uint8_t count, uint8_t flags) {
    char mem[DT_BUF];
    core_buf_t out;
    uint32_t built = 0;
    uint8_t first_slot = 0;
    uint8_t second_slot = 0;
    for (uint8_t bit = 0; bit < count; bit++) {
        if ((flags & (1U << bit)) == 0) continue;
        if (built == 0) first_slot = bit;
        else second_slot = bit;
        built++;
    }
    built = 0;
    for (uint32_t one = 0; one < DT_SKIN_COUNT; one++) {
        for (uint32_t two = 0; two < DT_SKIN_COUNT; two++) {
            if ((flags & DT_DIFF_BIT) != 0 && one == two) continue;
            uint32_t tones[DRAWNSIGNS_JOIN_PARTS_MAX] = {0};
            tones[first_slot] = DT_SKIN_FIRST + one;
            tones[second_slot] = DT_SKIN_FIRST + two;
            CHECK(test, core_buf_init(&out, mem, sizeof mem));
            dt_build_join(&out, parts, count, tones);
            dt_expect_browser(test, core_buf_str(&out));
            built++;
        }
    }
    return built;
}

static uint32_t dt_check_join_row(ctest_t *test, const uint32_t *parts, uint8_t count, uint8_t flags) {
    char mem[DT_BUF];
    core_buf_t out;
    uint32_t built = 0;
    uint8_t mask = flags & DT_POS_MASK;
    if ((flags & DT_PLAIN_BIT) != 0) {
        CHECK(test, core_buf_init(&out, mem, sizeof mem));
        dt_build_join(&out, parts, count, NULL);
        dt_expect_browser(test, core_buf_str(&out));
        built++;
    }
    uint8_t slot_count = 0;
    uint8_t only_slot = 0;
    for (uint8_t bit = 0; bit < count; bit++) {
        if ((mask & (1U << bit)) == 0) continue;
        only_slot = bit;
        slot_count++;
    }
    if (slot_count == 1) return built + dt_check_join_one(test, parts, count, only_slot);
    if (slot_count == 2) return built + dt_check_join_two(test, parts, count, flags);
    return built;
}

static void dt_test_all_singles(ctest_t *test) {
    drawnsigns_kit_counts counts = {0};
    char mem[DT_BUF];
    core_buf_t out;
    uint32_t point = 0;
    uint32_t built = 0;
    drawnsigns_kit_table_counts(&counts);
    CHECK_EQ_U64(test, counts.singles, 1830);
    for (uint32_t index = 0; drawnsigns_kit_table_single_at(index, &point); index++) {
        CHECK(test, core_buf_init(&out, mem, sizeof mem));
        dt_put_utf8(&out, point);
        dt_expect_browser(test, core_buf_str(&out));
        built++;
    }
    CHECK_EQ_U64(test, built, 1830);
}

static void dt_test_all_toned(ctest_t *test) {
    drawnsigns_kit_counts counts = {0};
    char mem[DT_BUF];
    core_buf_t out;
    uint32_t point = 0;
    uint32_t built = 0;
    drawnsigns_kit_table_counts(&counts);
    CHECK_EQ_U64(test, counts.toned, 129);
    for (uint32_t index = 0; drawnsigns_kit_table_toned_at(index, &point); index++) {
        for (uint32_t tone = 0; tone < DT_SKIN_COUNT; tone++) {
            CHECK(test, core_buf_init(&out, mem, sizeof mem));
            dt_put_utf8(&out, point);
            dt_put_utf8(&out, DT_SKIN_FIRST + tone);
            dt_expect_browser(test, core_buf_str(&out));
            built++;
        }
    }
    CHECK_EQ_U64(test, built, 645);
}

static void dt_test_all_flags(ctest_t *test) {
    drawnsigns_kit_counts counts = {0};
    char mem[DT_BUF];
    core_buf_t out;
    uint32_t first = 0;
    uint32_t second = 0;
    uint32_t built = 0;
    drawnsigns_kit_table_counts(&counts);
    CHECK_EQ_U64(test, counts.flags, 258);
    for (uint32_t index = 0; drawnsigns_kit_table_flag_at(index, &first, &second); index++) {
        CHECK(test, core_buf_init(&out, mem, sizeof mem));
        dt_put_utf8(&out, first);
        dt_put_utf8(&out, second);
        dt_expect_browser(test, core_buf_str(&out));
        built++;
    }
    CHECK_EQ_U64(test, built, 258);
}

static void dt_test_all_joins(ctest_t *test) {
    drawnsigns_kit_counts counts = {0};
    uint32_t parts[DRAWNSIGNS_JOIN_PARTS_MAX] = {0};
    uint8_t count = 0;
    uint8_t flags = 0;
    uint32_t built = 0;
    drawnsigns_kit_table_counts(&counts);
    CHECK_EQ_U64(test, counts.joined, 225);
    for (uint32_t index = 0; drawnsigns_kit_table_join_at(index, parts, &count, &flags); index++) {
        built += dt_check_join_row(test, parts, count, flags);
    }
    CHECK_EQ_U64(test, built, 1349);
}

static const char *const dt_not_shown_cases[] = {
    "\U0001fae9",
    "\U0001f6d8",
    "\U0001f3c3\u200d\u27a1",
    "\U0001f3c3\u200d\u27a1\ufe0f",
    "\U0001faff",
    "\U0001f02b",
    "\u2b96",
    "\U0001f1fd\U0001f1fd",
    "\U0001f600\u200d\U0001f600",
    "\U0001f600\U0001f3fb",
    "\U0001f468\U0001f3fb\u200d\U0001f469\u200d\U0001f467",
    "\u2800",
    "\U0001faf1\u200d\U0001faf2",
    "\U0001faf1\U0001f3fb\u200d\U0001faf2\U0001f3fb",
    "\U0001f468\u200d\U0001f469\u200d\U0001f467\u200d\U0001f466\u200d\U0001f466",
};

static void dt_test_not_shown_cases(ctest_t *test) {
    const screenframe_letters *letters = dt_post_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    for (size_t index = 0; index < sizeof dt_not_shown_cases / sizeof dt_not_shown_cases[0]; index++) {
        core_str_t text = core_str_from_cstr(dt_not_shown_cases[index]);
        drawnsigns_sign sign = {0};
        CHECK(test, drawnsigns_kit_walk_one(text, letters, bundle, &sign));
        CHECK_EQ_U64(test, sign.bytes, text.len);
        CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
        CHECK_EQ_U64(test, drawnsigns_kit_walk_count(text, letters, bundle), 1);
        CHECK(test, !drawnsigns_kit_table_knows(text));
    }
    dt_expect_browser(test, core_str_from_cstr("\U0001f468\u200d\U0001f469\u200d\U0001f467\u200d\U0001f466"));
    dt_expect_browser(test, core_str_from_cstr("\U0001f004"));
    dt_expect_browser(test, core_str_from_cstr("\U0001faf6"));
    dt_expect_browser(test, core_str_from_cstr("\U0001faf1\U0001f3fb\u200d\U0001faf2\U0001f3fc"));
}

static void dt_test_half_flags(ctest_t *test) {
    const screenframe_letters *letters = dt_post_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    drawnsigns_walk_begin(&walk, core_str_from_cstr("\U0001f1faa"), letters, bundle);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.bytes, 4);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.first, 'a');
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK(test, !drawnsigns_walk_next(&walk, &sign));
    drawnsigns_walk_begin(&walk, core_str_from_cstr("\U0001f1e7\U0001f1ec\U0001f1faz"), letters, bundle);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.bytes, 8);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_BROWSER);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.bytes, 4);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.first, 'z');
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK(test, !drawnsigns_walk_next(&walk, &sign));
}

static void dt_test_no_usable_letters(ctest_t *test) {
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    const screenframe_letters *known = dt_post_letters();
    screenframe_letters no_signs = *known;
    screenframe_letters bad_family = *known;
    no_signs.signs = NULL;
    bad_family.family = core_str_from_cstr("nobody");
    const screenframe_letters *cases[] = {NULL, &no_signs, &bad_family};
    core_str_t sample = core_str_from_cstr("a\n\U0001f346\U0001f1e7\U0001f1ec\u2192");
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        drawnsigns_walk walk;
        drawnsigns_sign sign;
        drawnsigns_walk_begin(&walk, sample, cases[index], bundle);
        CHECK(test, drawnsigns_walk_next(&walk, &sign));
        CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
        CHECK(test, drawnsigns_walk_next(&walk, &sign));
        CHECK(test, sign.line_break);
        while (drawnsigns_walk_next(&walk, &sign)) CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    }
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count(core_str_from_cstr("\U0001f468\u200d\U0001f469\U0001f1fa\U0001f1f8"), NULL, NULL), 2);
}

static void dt_check_post(ctest_t *test, const char *text) {
    const screenframe_letters *letters = dt_post_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    size_t count = 0;
    drawnsigns_walk_begin(&walk, core_str_from_cstr(text), letters, bundle);
    while (drawnsigns_walk_next(&walk, &sign)) {
        CHECK(test, sign.valid);
        CHECK(test, sign.kind != DRAWNSIGNS_NOT_SHOWN);
        count++;
    }
    CHECK(test, count > 200);
}

static void dt_test_ordinary_posts(ctest_t *test) {
    const char *english =
        "Welcome to the evening concert at the hall. Doors open early and every seat is ready for guests. "
        "Please bring friends, stay comfortable, and enjoy the lights, the sound, and the quiet garden outside. "
        "Music keeps the whole room warm until late at night while everyone talks and laughs together. "
        "\U0001f600\U0001f602\U0001f60d\U0001f389\U0001f525\U0001f3b5\U0001f3b6\U0001f37a\U0001f37b\U0001f355\U0001f680\u2b50 "
        "\U0001f1e7\U0001f1ec \U0001f1ec\U0001f1e7 \U0001f44d\U0001f3fb \U0001f44f\U0001f3fd "
        "\U0001f3f3\ufe0f\u200d\U0001f308 \U0001f3f4\u200d\u2620\ufe0f \U0001f3f3\ufe0f\u200d\u26a7\ufe0f "
        "\u2190\u2192\u2605\u2728 \u00a9 \u00a9\ufe0f \u00ae \u00ae\ufe0f \u2122 \u2122\ufe0f \u2764 \u2764\ufe0f";
    const char *bulgarian =
        "\u0414\u043e\u0431\u0440\u0435 \u0434\u043e\u0448\u043b\u0438 \u043d\u0430 \u0432\u0435\u0447\u0435\u0440\u043d\u0438\u044f "
        "\u043a\u043e\u043d\u0446\u0435\u0440\u0442 \u0432 \u0437\u0430\u043b\u0430\u0442\u0430. \u0412\u0440\u0430\u0442\u0438\u0442\u0435 "
        "\u043e\u0442\u0432\u0430\u0440\u044f\u0442 \u0440\u0430\u043d\u043e \u0438 \u0432\u0441\u044f\u043a\u043e \u043c\u044f\u0441\u0442\u043e "
        "\u0435 \u0433\u043e\u0442\u043e\u0432\u043e \u0437\u0430 \u0433\u043e\u0441\u0442\u0438. \u041c\u0443\u0437\u0438\u043a\u0430\u0442\u0430 "
        "\u0437\u0432\u0443\u0447\u0438 \u0434\u043e \u043a\u044a\u0441\u043d\u043e, \u0430 \u0433\u0440\u0430\u0434\u0438\u043d\u0430\u0442\u0430 "
        "\u043e\u0442\u0432\u044a\u043d \u0435 \u0442\u0438\u0445\u0430 \u0438 \u0441\u0432\u0435\u0442\u043b\u0430 "
        "\u0437\u0430 \u0432\u0441\u0438\u0447\u043a\u0438. "
        "\U0001f600\U0001f602\U0001f60d\U0001f389\U0001f525\U0001f3b5\U0001f3b6\U0001f37a\U0001f37b\U0001f355\U0001f680\u2b50 "
        "\U0001f1e7\U0001f1ec \U0001f1ec\U0001f1e7 \U0001f44d\U0001f3fb \U0001f44f\U0001f3fd "
        "\U0001f3f3\ufe0f\u200d\U0001f308 \U0001f3f4\u200d\u2620\ufe0f \U0001f3f3\ufe0f\u200d\u26a7\ufe0f "
        "\u2190\u2192\u2605\u2728 \u00a9 \u00a9\ufe0f \u00ae \u00ae\ufe0f \u2122 \u2122\ufe0f \u2764 \u2764\ufe0f";
    dt_check_post(test, english);
    dt_check_post(test, bulgarian);
}

static void dt_test_hostile_opening_marks(ctest_t *test) {
    static char raw[DT_HOSTILE_BYTES];
    const screenframe_letters *letters = dt_post_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    size_t used = 0;
    while (used + 4 <= sizeof raw) {
        memcpy(raw + used, "\U0001f1fa", 4);
        used += 4;
    }
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count((core_str_t){.ptr = raw, .len = used}, letters, bundle), used / 8);
    used = 0;
    while (used + 7 <= sizeof raw) {
        memcpy(raw + used, "\U0001f468\u200d", 7);
        used += 7;
    }
    CHECK(test, drawnsigns_kit_walk_count((core_str_t){.ptr = raw, .len = used}, letters, bundle) <= used / 7 + 1);
}

static void dt_test_composing_needs_the_letter(ctest_t *test) {
    char bytes[DT_BUF] = {0};
    core_buf_t out;
    core_str_t apart = core_str_from_cstr("\u0438\u0306");
    core_str_t two_marks = core_str_from_cstr("\u0435\u0308\u0301");
    drawnsigns_sign sign = {0};
    CHECK(test, core_buf_init(&out, bytes, sizeof bytes));
    CHECK(test, !drawnsigns_compose_sign(dt_empty_letters(), apart, &out));
    CHECK(test, !drawnsigns_compose_sign(NULL, apart, &out));
    CHECK_EQ_U64(test, core_buf_str(&out).len, 0);
    CHECK(test, drawnsigns_compose_sign(dt_post_letters(), apart, &out));
    CHECK_EQ_MEM(test, bytes, core_buf_str(&out).len, "\u0439", 2);
    CHECK(test, core_buf_init(&out, bytes, sizeof bytes));
    CHECK(test, drawnsigns_compose_sign(dt_post_letters(), core_str_from_cstr("\u0435\u0308"), &out));
    CHECK_EQ_MEM(test, bytes, core_buf_str(&out).len, "\u0451", 2);
    CHECK(test, core_buf_init(&out, bytes, sizeof bytes));
    CHECK(test, !drawnsigns_compose_sign(dt_post_letters(), two_marks, &out));
    CHECK_EQ_U64(test, core_buf_str(&out).len, 0);
    CHECK(test, drawnsigns_kit_walk_one(two_marks, dt_post_letters(), drawnsigns_kit_bundle(), &sign));
    CHECK_EQ_U64(test, sign.bytes, 6);
    CHECK_EQ_U64(test, sign.first, 0x0435);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count(two_marks, dt_post_letters(), drawnsigns_kit_bundle()), 1);
}

static void drawnsigns_table_test_symbol_ranges(ctest_t *test) {
    const screenframe_letters *letters = dt_empty_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    const char *refused[] = {"\u2200", "\u237f", "\u2400", "\u2500", "\u2801", "\u27f6", "\u249c"};
    const char *kept[] = {
        "\u2190", "\u21ff", "\u2460", "\u2473", "\u24ea", "\u24fe",
        "\u25a0", "\u25ff", "\u2600", "\u27be", "\u27bf",
        "\u2328", "\u23f0", "\u24c2", "\u2934", "\u2b50",
    };
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        core_str_t text = core_str_from_cstr(refused[index]);
        drawnsigns_sign sign = {0};
        CHECK(test, drawnsigns_kit_walk_one(text, letters, bundle, &sign));
        CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
        CHECK(test, !drawnsigns_kit_table_knows(text));
    }
    for (size_t index = 0; index < sizeof kept / sizeof kept[0]; index++) {
        dt_expect_browser(test, core_str_from_cstr(kept[index]));
    }
}

static void drawnsigns_table_test_join_one_tone_refused(ctest_t *test) {
    const screenframe_letters *letters = dt_empty_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    const char *cases[] = {
        "\U0001f9d1\U0001f3fb\u200d\U0001f91d\u200d\U0001f9d1",
        "\U0001f9d1\u200d\U0001f91d\u200d\U0001f9d1\U0001f3fb",
        "\U0001f468\U0001f3fb\u200d\u2764\ufe0f\u200d\U0001f468",
        "\U0001f468\u200d\u2764\ufe0f\u200d\U0001f468\U0001f3fb",
        "\U0001faf1\U0001f3fb\u200d\U0001faf2",
        "\U0001faf1\u200d\U0001faf2\U0001f3fb",
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        core_str_t text = core_str_from_cstr(cases[index]);
        drawnsigns_sign sign = {0};
        CHECK(test, drawnsigns_kit_walk_one(text, letters, bundle, &sign));
        CHECK_EQ_U64(test, sign.bytes, text.len);
        CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
        CHECK_EQ_U64(test, drawnsigns_kit_walk_count(text, letters, bundle), 1);
        CHECK(test, !drawnsigns_kit_table_knows(text));
    }
}

CTEST_SUITE(
    "drawnsigns_table",
    {"all_singles", dt_test_all_singles},
    {"all_toned", dt_test_all_toned},
    {"all_flags", dt_test_all_flags},
    {"all_joins", dt_test_all_joins},
    {"not_shown_cases", dt_test_not_shown_cases},
    {"half_flags", dt_test_half_flags},
    {"no_usable_letters", dt_test_no_usable_letters},
    {"ordinary_posts", dt_test_ordinary_posts},
    {"hostile_opening_marks", dt_test_hostile_opening_marks},
    {"composing_needs_the_letter", dt_test_composing_needs_the_letter},
    {"symbol_ranges", drawnsigns_table_test_symbol_ranges},
    {"join_one_tone_refused", drawnsigns_table_test_join_one_tone_refused}
)
