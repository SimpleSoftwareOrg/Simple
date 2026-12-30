#include "ctest/ctest.h"
#include "lib/view/mockup/tests/mockup_kit.h"
#include "lib/view/mockup/walk_about.h"
#include "lib/view/mockup/walk_cart.h"
#include "lib/view/mockup/walk_expected.h"
#include "lib/view/mockup/walk_parts.h"
#include "lib/view/mockup/walk_parts_expected.h"
#include "lib/view/mockup/walk_pay.h"
#include "lib/view/mockup/walk_thanks.h"

static core_str_t walk_str(const char *text) {
    return core_str_from_cstr(text);
}

static core_str_t walk_text(const unsigned char *text) {
    return core_str_from_cstr((const char *)text);
}

static void walk_begin(ctest_t *test) {
    mockup_kit_begin();
    mockup_kit_file("1/thanks.jsonl", walk_text(walk_thanks));
    mockup_kit_file("1/pay.jsonl", walk_text(walk_pay));
    mockup_kit_file("about.json", walk_text(walk_about));
    mockup_kit_file("1/cart.jsonl", walk_text(walk_cart));
    CHECK(test, mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), "");
}

static uint32_t walk_show(ctest_t *test, core_buf_t *session, uint32_t screen, const char *part) {
    mockup_spot spot;
    CHECK_EQ_I64(test, mockup_kit_show(1, screen), A2UI_VIEW_OK);
    core_buf_put_str(session, walk_str(mockup_kit_sent()));
    CHECK(test, mockup_split(walk_str(part), &spot));
    CHECK_EQ_U64(test, spot.variant, 1);
    return mockup_tap(mockup_kit_set(), screen, spot.part);
}

static void t_a_walk_over_three_screens_and_back(ctest_t *test) {
    static char bytes[MOCKUP_KIT_BYTES];
    core_buf_t session;
    uint32_t screen;
    CHECK(test, core_buf_init(&session, bytes, sizeof bytes));
    walk_begin(test);
    CHECK_EQ_U64(test, mockup_kit_set()->start, 0);
    CHECK_EQ_U64(test, mockup_tap(mockup_kit_set(), 0, walk_str("title")), MOCKUP_STAYS);
    screen = walk_show(test, &session, mockup_kit_set()->start, "m1_pay");
    CHECK_EQ_U64(test, screen, 1);
    screen = walk_show(test, &session, screen, "m1_done");
    CHECK_EQ_U64(test, screen, 2);
    screen = walk_show(test, &session, screen, "m1_again");
    CHECK_EQ_U64(test, screen, 0);
    (void)walk_show(test, &session, screen, "m1_pay");
    CHECK_EQ_STR(test, core_buf_cstr(&session), (const char *)walk_expected);
}

static void t_the_size_of_a_page_is_counted(ctest_t *test) {
    walk_begin(test);
    CHECK_EQ_U64(test, mockup_kit_set()->parts[0][0], 6);
    CHECK_EQ_U64(test, mockup_kit_set()->bytes[0][0], 567);
    CHECK_EQ_U64(test, mockup_kit_set()->parts[0][1], 5);
    CHECK_EQ_U64(test, mockup_kit_set()->bytes[0][1], 419);
}

static void t_a_page_of_many_kinds_is_drawn(ctest_t *test) {
    mockup_kit_begin();
    mockup_kit_file("about.json", walk_str("{\"title\":\"Parts\",\"why\":{\"1\":\"One\",\"2\":\"Two\"}}"));
    mockup_kit_file("1/parts.jsonl", walk_text(walk_parts));
    mockup_kit_file("2/parts.jsonl", walk_text(walk_parts));
    CHECK(test, mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), "");
    CHECK_EQ_I64(test, mockup_kit_show(2, 0), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockup_kit_sent(), (const char *)walk_parts_expected);
    CHECK_EQ_I64(test, mockup_kit_show_pair(0), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, mockup_kit_surface()->comp_count, 35);
    CHECK_EQ_STR(test, mockup_kit_prop("m1_field", "value"), "{\"@path\":\"/m1/who\"}");
    CHECK_EQ_STR(test, mockup_kit_prop("m2_field", "value"), "{\"@path\":\"/m2/who\"}");
}

static bool walk_row(const mockup_parts *parts, uint32_t row, const char *name, const char *kind) {
    return core_str_eq(parts->rows[row].name, walk_str(name)) && core_str_eq(parts->rows[row].kind, walk_str(kind));
}

static void t_the_parts_around_a_part(ctest_t *test) {
    mockup_look look;
    mockup_parts parts;
    walk_begin(test);
    look = mockup_kit_look(1, 0);
    CHECK(test, mockup_parents(&look, walk_str("pay_words"), &parts));
    CHECK_EQ_U64(test, parts.count, 3);
    CHECK(test, walk_row(&parts, 0, "pay_words", "Text"));
    CHECK_EQ_U64(test, parts.rows[0].label.len, 0);
    CHECK(test, walk_row(&parts, 1, "pay", "Button"));
    CHECK(test, walk_row(&parts, 2, "root", "Column"));
    look.screen = 1;
    CHECK(test, mockup_parents(&look, walk_str("done"), &parts));
    CHECK_EQ_U64(test, parts.count, 3);
    CHECK(test, core_str_eq(parts.rows[0].label, walk_str("pay")));
    CHECK(test, !mockup_parents(&look, walk_str("m1_done"), &parts));
    CHECK_EQ_U64(test, parts.count, 0);
    look.variant = 2;
    CHECK(test, !mockup_parents(&look, walk_str("done"), &parts));
}

static void t_an_id_says_its_variant(ctest_t *test) {
    static const char *const bad[] = {"", "m1_", "m0_pay", "m4_pay", "m1Page", "x1_pay", "m12_pay", "m1_a-b", "pay"};
    mockup_spot spot;
    CHECK(test, mockup_split(walk_str("m3_pay_words"), &spot));
    CHECK_EQ_U64(test, spot.variant, 3);
    CHECK(test, core_str_eq(spot.part, walk_str("pay_words")));
    for (uint32_t index = 0; index < sizeof bad / sizeof *bad; index++) CHECK(test, !mockup_split(walk_str(bad[index]), &spot));
}

CTEST_SUITE("mockup_walk", {"a_walk_over_three_screens_and_back", t_a_walk_over_three_screens_and_back},
            {"the_size_of_a_page_is_counted", t_the_size_of_a_page_is_counted}, {"a_page_of_many_kinds_is_drawn", t_a_page_of_many_kinds_is_drawn},
            {"the_parts_around_a_part", t_the_parts_around_a_part}, {"an_id_says_its_variant", t_an_id_says_its_variant})
