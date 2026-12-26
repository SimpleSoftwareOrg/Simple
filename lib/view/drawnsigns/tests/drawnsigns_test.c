#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/drawnsigns/tests/drawnsigns_kit.h"

enum {
    TEST_MAX_SEQ = 32,
    TEST_HOSTILE_BYTES = 8192,
    TEST_SENTENCE_CAP = 320
};

static void drawnsigns_test_bundle_lookup(ctest_t *test) {
    const drawnsigns_bundle *bundle = drawnsigns_of(core_str_from_cstr("aedb2173ca53"));
    CHECK(test, bundle != NULL);
    CHECK_EQ_U64(test, bundle->places, 100);
    CHECK_EQ_U64(test, bundle->range_count, 2);
    CHECK_EQ_U64(test, bundle->ranges[0].first, 0x2190);
    CHECK_EQ_U64(test, bundle->ranges[0].last, 0x2BFF);
    CHECK_EQ_U64(test, bundle->ranges[1].first, 0x1F000);
    CHECK_EQ_U64(test, bundle->ranges[1].last, 0x1FAFF);
    CHECK(test, drawnsigns_of(core_str_from_cstr("")) == NULL);
    CHECK(test, drawnsigns_of(core_str_from_cstr("aedb2173ca5")) == NULL);
    CHECK(test, drawnsigns_of(core_str_from_cstr("aedb2173ca530")) == NULL);
    CHECK(test, drawnsigns_of(core_str_from_cstr("000000000000")) == NULL);
    CHECK(test, drawnsigns_of((core_str_t){0}) == NULL);
}

static void drawnsigns_test_emoji_sequences(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    const char *cases[] = {
        "\U0001f346",
        "\U0001f44f\U0001f3fd",
        "\U0001f468\u200d\U0001f469\u200d\U0001f467",
        "\u2764",
        "\u2764\ufe0f",
        "\U0001f1fa\U0001f1f8",
        "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e007f",
        "\u2192",
    };
    const uint32_t firsts[] = {0x1F346, 0x1F44F, 0x1F468, 0x2764, 0x2764, 0x1F1FA, 0x1F3F4, 0x2192};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        core_str_t text = core_str_from_cstr(cases[index]);
        drawnsigns_sign sign = {0};
        CHECK(test, drawnsigns_kit_walk_one(text, letters, bundle, &sign));
        CHECK_EQ_U64(test, sign.bytes, text.len);
        CHECK_EQ_U64(test, sign.first, firsts[index]);
        CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_BROWSER);
        CHECK_EQ_U64(test, drawnsigns_kit_walk_count(text, letters, bundle), 1);
    }
}

static void drawnsigns_test_fonts_have_symbols(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters_with_symbols();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    drawnsigns_sign sign = {0};
    CHECK(test, drawnsigns_kit_walk_one(core_str_from_cstr("\u2192"), letters, bundle, &sign));
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK(test, drawnsigns_kit_walk_one(core_str_from_cstr("\u2764"), letters, bundle, &sign));
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK(test, drawnsigns_kit_walk_one(core_str_from_cstr("\u2764\ufe0f"), letters, bundle, &sign));
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK(test, drawnsigns_kit_walk_one(core_str_from_cstr("e\u0301"), letters, bundle, &sign));
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK_EQ_U64(test, sign.bytes, 3);
}

static void drawnsigns_test_keycaps_and_lones(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    const char *keycaps[] = {"1\u20e3", "1\ufe0f\u20e3", "#\u20e3", "#\ufe0f\u20e3", "*\u20e3", "*\ufe0f\u20e3"};
    const uint32_t bases[] = {'1', '1', '#', '#', '*', '*'};
    for (size_t index = 0; index < sizeof keycaps / sizeof keycaps[0]; index++) {
        core_str_t text = core_str_from_cstr(keycaps[index]);
        drawnsigns_sign sign = {0};
        CHECK(test, drawnsigns_kit_walk_one(text, letters, bundle, &sign));
        CHECK_EQ_U64(test, sign.bytes, text.len);
        CHECK_EQ_U64(test, sign.first, bases[index]);
        CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
        CHECK(test, sign.keycap);
        CHECK_EQ_U64(test, drawnsigns_kit_walk_count(text, letters, bundle), 1);
    }
    const char *lones[] = {"\u200d", "\ufe0f", "\U0001f3fd", "\U0001f1fa", "\u200b", "\t"};
    const bool hiddens[] = {true, true, false, false, true, true};
    for (size_t index = 0; index < sizeof lones / sizeof lones[0]; index++) {
        core_str_t text = core_str_from_cstr(lones[index]);
        drawnsigns_sign sign = {0};
        CHECK(test, drawnsigns_kit_walk_one(text, letters, bundle, &sign));
        CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
        CHECK_EQ_U64(test, sign.hidden ? 1 : 0, hiddens[index] ? 1 : 0);
    }
}

static void drawnsigns_test_range_edges(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    const char *cases[] = {"\u218f", "\u2190", "\u2bff", "\u2c00", "\U0001efff", "\U0001f000", "\U0001faff", "\U0001fb00"};
    const uint8_t kinds[] = {
        DRAWNSIGNS_NOT_SHOWN, DRAWNSIGNS_BROWSER, DRAWNSIGNS_NOT_SHOWN, DRAWNSIGNS_NOT_SHOWN,
        DRAWNSIGNS_NOT_SHOWN, DRAWNSIGNS_NOT_SHOWN, DRAWNSIGNS_NOT_SHOWN, DRAWNSIGNS_NOT_SHOWN,
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        drawnsigns_sign sign = {0};
        CHECK(test, drawnsigns_kit_walk_one(core_str_from_cstr(cases[index]), letters, bundle, &sign));
        CHECK_EQ_U64(test, sign.kind, kinds[index]);
    }
}

static void drawnsigns_test_outside_ranges(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    const char *cases[] = {"\u203c", "\u2139", "\U0001d5d5", "\u3299", "\u203c\ufe0f"};
    const uint32_t firsts[] = {0x203C, 0x2139, 0x1D5D5, 0x3299, 0x203C};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        drawnsigns_sign sign = {0};
        CHECK(test, drawnsigns_kit_walk_one(core_str_from_cstr(cases[index]), letters, bundle, &sign));
        CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
        CHECK_EQ_U64(test, sign.first, firsts[index]);
    }
    drawnsigns_sign no_bundle = {0};
    CHECK(test, drawnsigns_kit_walk_one(core_str_from_cstr("\U0001f346"), letters, NULL, &no_bundle));
    CHECK_EQ_U64(test, no_bundle.kind, DRAWNSIGNS_NOT_SHOWN);
}

static void drawnsigns_test_combining_and_numbers(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters_with_symbols();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    const char *text = "\u041f\u0440e\u0301\r\n\U0001f44f\U0001f3fd\u203c";
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    const uint32_t numbers[] = {1, 2, 3, 0, 4, 5};
    const uint8_t kinds[] = {
        DRAWNSIGNS_FONT, DRAWNSIGNS_FONT, DRAWNSIGNS_FONT,
        DRAWNSIGNS_FONT, DRAWNSIGNS_BROWSER, DRAWNSIGNS_NOT_SHOWN,
    };
    drawnsigns_walk_begin(&walk, core_str_from_cstr(text), letters, bundle);
    for (size_t index = 0; index < sizeof numbers / sizeof numbers[0]; index++) {
        CHECK(test, drawnsigns_walk_next(&walk, &sign));
        CHECK_EQ_U64(test, sign.number, numbers[index]);
        CHECK_EQ_U64(test, sign.kind, kinds[index]);
    }
    CHECK(test, !drawnsigns_walk_next(&walk, &sign));
}

static void drawnsigns_test_combining_excludes_keycap_mark(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    drawnsigns_walk_begin(&walk, core_str_from_cstr("a\u20e3"), letters, bundle);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.first, 'a');
    CHECK_EQ_U64(test, sign.bytes, 1);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.first, 0x20E3);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK(test, !drawnsigns_walk_next(&walk, &sign));
}

static void drawnsigns_test_sequence_limit(ctest_t *test) {
    static char seq_fit[256];
    static char seq_over[256];
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    core_buf_t fit;
    core_buf_t over;
    CHECK(test, core_buf_init(&fit, seq_fit, sizeof seq_fit));
    CHECK(test, core_buf_init(&over, seq_over, sizeof seq_over));
    core_buf_put_str(&fit, core_str_from_cstr("\U0001f468"));
    core_buf_put_str(&over, core_str_from_cstr("\U0001f468"));
    for (uint32_t index = 0; index < 15; index++) {
        core_buf_put_str(&fit, core_str_from_cstr("\u200d\U0001f468"));
        core_buf_put_str(&over, core_str_from_cstr("\u200d\U0001f468"));
    }
    core_buf_put_str(&fit, core_str_from_cstr("\U0001f3fd"));
    core_buf_put_str(&over, core_str_from_cstr("\u200d\U0001f468"));
    drawnsigns_sign sign = {0};
    CHECK(test, drawnsigns_kit_walk_one(core_buf_str(&fit), letters, bundle, &sign));
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count(core_buf_str(&fit), letters, bundle), 1);
    CHECK(test, drawnsigns_kit_walk_one(core_buf_str(&over), letters, bundle, &sign));
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count(core_buf_str(&over), letters, bundle), 1);
}

static char drawnsigns_test_memory[TEST_SENTENCE_CAP];

static void drawnsigns_test_sentence_two(ctest_t *test) {
    core_buf_t out;
    drawnsigns_report report = {0};
    drawnsigns_sign one = {.number = 3, .first = '1', .keycap = true};
    drawnsigns_sign two = {.number = 17, .first = 0x203C};
    const char *want = "\n(This page cannot show sign no. 3: keycap 1; sign no. 17: U+203C.)";
    drawnsigns_report_add(&report, &one, false);
    drawnsigns_report_add(&report, &two, false);
    CHECK(test, core_buf_init(&out, drawnsigns_test_memory, sizeof drawnsigns_test_memory));
    CHECK(test, drawnsigns_sentence_write(&report, &out));
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), want, strlen(want));
    CHECK_EQ_U64(test, drawnsigns_sentence_len(&report), strlen(want));
}

static void drawnsigns_test_sentence_more(ctest_t *test) {
    core_buf_t out;
    drawnsigns_report report = {0};
    drawnsigns_sign one = {.number = 3, .first = '1', .keycap = true};
    drawnsigns_sign two = {.number = 17, .first = 0x203C};
    drawnsigns_sign three = {.number = 18, .first = 0x200B, .hidden = true};
    drawnsigns_sign four = {.number = 19, .first = 0x1F346};
    drawnsigns_sign five = {.number = 20, .first = '#', .keycap = true};
    const char *want =
        "\n(This page cannot show sign no. 3: keycap 1; sign no. 17: U+203C; "
        "sign no. 18: hidden sign U+200B; sign no. 19: U+1F346, no room left; "
        "sign no. 20: keycap #; and 2 more.)";
    drawnsigns_report_add(&report, &one, false);
    drawnsigns_report_add(&report, &two, false);
    drawnsigns_report_add(&report, &three, false);
    drawnsigns_report_add(&report, &four, true);
    drawnsigns_report_add(&report, &five, false);
    drawnsigns_report_add(&report, &two, false);
    drawnsigns_report_add(&report, &two, false);
    CHECK(test, core_buf_init(&out, drawnsigns_test_memory, sizeof drawnsigns_test_memory));
    CHECK(test, drawnsigns_sentence_write(&report, &out));
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), want, strlen(want));
    CHECK_EQ_U64(test, drawnsigns_sentence_len(&report), strlen(want));
}

static void drawnsigns_test_sentence_max_bound(ctest_t *test) {
    core_buf_t out;
    drawnsigns_report report = {0};
    drawnsigns_sign worst = {.number = UINT32_MAX, .first = 0x10FFFF};
    for (uint32_t index = 0; index < DRAWNSIGNS_SHOW_MAX; index++) drawnsigns_report_add(&report, &worst, true);
    report.total = UINT32_MAX;
    CHECK(test, core_buf_init(&out, drawnsigns_test_memory, sizeof drawnsigns_test_memory));
    CHECK(test, drawnsigns_sentence_write(&report, &out));
    CHECK_EQ_U64(test, core_buf_len(&out), 270);
    CHECK_EQ_U64(test, drawnsigns_sentence_len(&report), 270);
}

static void drawnsigns_test_hostile_runs_linear(ctest_t *test) {
    static char hostile[TEST_HOSTILE_BYTES];
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    const char *joiner = "\u200d";
    size_t used = 0;
    while (used + 3 <= sizeof hostile) {
        memcpy(hostile + used, joiner, 3);
        used += 3;
    }
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count((core_str_t){.ptr = hostile, .len = used}, letters, bundle), used / 3);
    used = 0;
    while (used + 4 <= sizeof hostile) {
        memcpy(hostile + used, "\U0001f3f4", 4);
        used += 4;
    }
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count((core_str_t){.ptr = hostile, .len = used}, letters, bundle), used / 4);
}

static void drawnsigns_test_emoji_with_combining_mark(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    drawnsigns_walk_begin(&walk, core_str_from_cstr("\U0001f346\u0301a"), letters, bundle);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.start, 0);
    CHECK_EQ_U64(test, sign.bytes, 6);
    CHECK_EQ_U64(test, sign.number, 1);
    CHECK_EQ_U64(test, sign.first, 0x1F346);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK(test, sign.valid && !sign.hidden && !sign.keycap && !sign.line_break);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.start, 6);
    CHECK_EQ_U64(test, sign.bytes, 1);
    CHECK_EQ_U64(test, sign.number, 2);
    CHECK_EQ_U64(test, sign.first, 'a');
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK(test, !drawnsigns_walk_next(&walk, &sign));
}

static void drawnsigns_test_join_outside_bundle(ctest_t *test) {
    static const drawnsigns_range only_man_range[] = {{0x1F468, 0x1F468}};
    static const drawnsigns_bundle only_man = {
        .ranges = only_man_range,
        .range_count = 1,
        .places = 100,
        .mark = "testonlyman0",
    };
    const screenframe_letters *letters = drawnsigns_kit_letters();
    core_str_t pair = core_str_from_cstr("\U0001f468\u200d\U0001f469");
    core_str_t known_pair = core_str_from_cstr("\U0001f468\u200d\u203c");
    drawnsigns_sign sign = {0};
    CHECK(test, drawnsigns_kit_walk_one(pair, letters, &only_man, &sign));
    CHECK_EQ_U64(test, sign.bytes, 11);
    CHECK_EQ_U64(test, sign.first, 0x1F468);
    CHECK_EQ_U64(test, sign.number, 1);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count(pair, letters, &only_man), 1);
    CHECK(test, drawnsigns_kit_walk_one(known_pair, letters, drawnsigns_kit_bundle(), &sign));
    CHECK_EQ_U64(test, sign.bytes, 10);
    CHECK_EQ_U64(test, sign.first, 0x1F468);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count(known_pair, letters, drawnsigns_kit_bundle()), 1);
}

static void drawnsigns_test_flag_second_outside_bundle(ctest_t *test) {
    static const drawnsigns_range only_first_flag_range[] = {{0x1F1FA, 0x1F1FA}};
    static const drawnsigns_bundle only_first_flag = {
        .ranges = only_first_flag_range,
        .range_count = 1,
        .places = 100,
        .mark = "testflagone0",
    };
    const screenframe_letters *letters = drawnsigns_kit_letters();
    core_str_t flag = core_str_from_cstr("\U0001f1fa\U0001f1f8");
    drawnsigns_sign sign = {0};
    CHECK(test, drawnsigns_kit_walk_one(flag, letters, &only_first_flag, &sign));
    CHECK_EQ_U64(test, sign.bytes, 8);
    CHECK_EQ_U64(test, sign.first, 0x1F1FA);
    CHECK_EQ_U64(test, sign.number, 1);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK_EQ_U64(test, drawnsigns_kit_walk_count(flag, letters, &only_first_flag), 1);
}

static void drawnsigns_test_joiner_between_letters(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    drawnsigns_walk_begin(&walk, core_str_from_cstr("a\u200db"), letters, bundle);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.start, 0);
    CHECK_EQ_U64(test, sign.bytes, 1);
    CHECK_EQ_U64(test, sign.number, 1);
    CHECK_EQ_U64(test, sign.first, 'a');
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.start, 1);
    CHECK_EQ_U64(test, sign.bytes, 3);
    CHECK_EQ_U64(test, sign.number, 2);
    CHECK_EQ_U64(test, sign.first, 0x200D);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK(test, sign.hidden);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.start, 4);
    CHECK_EQ_U64(test, sign.bytes, 1);
    CHECK_EQ_U64(test, sign.number, 3);
    CHECK_EQ_U64(test, sign.first, 'b');
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK(test, !drawnsigns_walk_next(&walk, &sign));
}

static void drawnsigns_test_joiner_after_emoji(ctest_t *test) {
    const screenframe_letters *letters = drawnsigns_kit_letters();
    const drawnsigns_bundle *bundle = drawnsigns_kit_bundle();
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    drawnsigns_walk_begin(&walk, core_str_from_cstr("\U0001f468\u200db"), letters, bundle);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.start, 0);
    CHECK_EQ_U64(test, sign.bytes, 4);
    CHECK_EQ_U64(test, sign.number, 1);
    CHECK_EQ_U64(test, sign.first, 0x1F468);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_BROWSER);
    CHECK(test, !sign.hidden);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.start, 4);
    CHECK_EQ_U64(test, sign.bytes, 3);
    CHECK_EQ_U64(test, sign.number, 2);
    CHECK_EQ_U64(test, sign.first, 0x200D);
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_NOT_SHOWN);
    CHECK(test, sign.hidden);
    CHECK(test, drawnsigns_walk_next(&walk, &sign));
    CHECK_EQ_U64(test, sign.start, 7);
    CHECK_EQ_U64(test, sign.bytes, 1);
    CHECK_EQ_U64(test, sign.number, 3);
    CHECK_EQ_U64(test, sign.first, 'b');
    CHECK_EQ_U64(test, sign.kind, DRAWNSIGNS_FONT);
    CHECK(test, !drawnsigns_walk_next(&walk, &sign));
}

CTEST_SUITE(
    "drawnsigns",
    {"bundle_lookup", drawnsigns_test_bundle_lookup},
    {"emoji_sequences", drawnsigns_test_emoji_sequences},
    {"fonts_have_symbols", drawnsigns_test_fonts_have_symbols},
    {"keycaps_and_lones", drawnsigns_test_keycaps_and_lones},
    {"range_edges", drawnsigns_test_range_edges},
    {"outside_ranges", drawnsigns_test_outside_ranges},
    {"combining_and_numbers", drawnsigns_test_combining_and_numbers},
    {"combining_excludes_keycap_mark", drawnsigns_test_combining_excludes_keycap_mark},
    {"sequence_limit", drawnsigns_test_sequence_limit},
    {"sentence_two", drawnsigns_test_sentence_two},
    {"sentence_more", drawnsigns_test_sentence_more},
    {"sentence_max_bound", drawnsigns_test_sentence_max_bound},
    {"hostile_runs_linear", drawnsigns_test_hostile_runs_linear},
    {"emoji_with_combining_mark", drawnsigns_test_emoji_with_combining_mark},
    {"join_outside_bundle", drawnsigns_test_join_outside_bundle},
    {"flag_second_outside_bundle", drawnsigns_test_flag_second_outside_bundle},
    {"joiner_between_letters", drawnsigns_test_joiner_between_letters},
    {"joiner_after_emoji", drawnsigns_test_joiner_after_emoji}
)
