#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/mockuppage/tests/mockuppage_kit.h"

static bool agreed_begin(uint32_t variant, const uint8_t *digest) {
    static uint8_t saved_digest[MOCKUPPAGE_HASH_BYTES];
    mockuppage_kit *kit = mockuppage_kit_now();
    kit->opening.agreed = variant;
    if (digest != NULL) {
        memcpy(saved_digest, digest, sizeof saved_digest);
        kit->opening.digest = saved_digest;
    } else {
        kit->opening.digest = NULL;
    }
    return mockuppage_begin(&kit->state, &kit->opening);
}

static void t_an_agreed_page_opens_from_its_digest_and_asks_nothing(ctest_t *test) {
    uint8_t digest[MOCKUPPAGE_HASH_BYTES];
    CHECK(test, mockuppage_kit_round(2));
    CHECK(test, mockuppage_digest(&mockuppage_kit_now()->files, digest));
    CHECK(test, agreed_begin(2, digest));
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, mockuppage_kit_parts(), 21);
    CHECK_EQ_STR(test, mockuppage_kit_prop("LookPage", "children"), "[\"LookAsked\",\"LookProposals\",\"LookSizes\",\"LookNotes\",\"LookShown\"]");
    CHECK_EQ_STR(test, mockuppage_kit_prop("LookShown", "children"), "[\"LookSide2\"]");
    CHECK_EQ_STR(test, mockuppage_kit_prop("LookLayer2", "on"), "none");
    CHECK_EQ_STR(test, mockuppage_kit_prop("LookLayer2", "action"), "none");
    CHECK_EQ_STR(test, mockuppage_kit_kind("LookMark"), "none");
    CHECK_EQ_STR(test, mockuppage_kit_kind("answerbar"), "none");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/proposals"), "[]");
}

static void t_an_agreed_page_can_be_walked_and_sized(ctest_t *test) {
    uint8_t digest[MOCKUPPAGE_HASH_BYTES];
    CHECK(test, mockuppage_kit_round(2));
    CHECK(test, mockuppage_digest(&mockuppage_kit_now()->files, digest));
    CHECK(test, agreed_begin(2, digest));
    CHECK_EQ_I64(test, mockuppage_kit_look("mark"), MOCKUPPAGE_REFUSED);
    CHECK_EQ_I64(test, mockuppage_kit_look("only 1"), MOCKUPPAGE_REFUSED);
    CHECK_EQ_I64(test, mockuppage_kit_look("pair 1"), MOCKUPPAGE_REFUSED);
    CHECK_EQ_I64(test, mockuppage_kit_place("m2_pay", 1, 1), MOCKUPPAGE_NOTHING);
    CHECK_EQ_I64(test, mockuppage_kit_look("width 390"), MOCKUPPAGE_LOOKED);
    CHECK_EQ_I64(test, mockuppage_kit_tap("m1_pay"), MOCKUPPAGE_NOTHING);
    CHECK_EQ_I64(test, mockuppage_kit_tap("m2_pay"), MOCKUPPAGE_MOVED);
}

static void t_other_pages_do_not_open_as_agreed(ctest_t *test) {
    static const mockuppage_row row = {.number = 1};
    mockuppage_kit *kit = mockuppage_kit_now();
    uint8_t digest[MOCKUPPAGE_HASH_BYTES];
    CHECK(test, mockuppage_kit_round(2));
    CHECK(test, mockuppage_digest(&kit->files, digest));
    CHECK(test, !agreed_begin(1, NULL));
    CHECK(test, !agreed_begin(3, digest));
    digest[31] ^= 1;
    CHECK(test, !agreed_begin(1, digest));
    digest[31] ^= 1;
    kit->rows[2].text.len--;
    CHECK(test, !agreed_begin(1, digest));
    kit->rows[2].text.len++;
    kit->opening.rows = &row;
    kit->opening.row_count = 1;
    CHECK(test, !agreed_begin(1, digest));
}

static void t_the_digest_does_not_depend_on_the_order(ctest_t *test) {
    static const uint8_t expected[MOCKUPPAGE_HASH_BYTES] = {
        0xA8, 0x29, 0x14, 0xA9, 0xE3, 0x67, 0xF7, 0xA8, 0x55, 0x6C, 0x03, 0xF8, 0x15, 0x37, 0x13, 0x0E,
        0x6F, 0xA3, 0xB5, 0xF4, 0x42, 0xE2, 0xB5, 0xBF, 0x0D, 0x73, 0x70, 0xCD, 0xE1, 0xFF, 0x4B, 0xB1};
    mockup_file rows[2] = {{.name = core_str_from_cstr("about.json"), .text = core_str_from_cstr("y")},
                           {.name = core_str_from_cstr("1/a.jsonl"), .text = core_str_from_cstr("x")}};
    mockup_files files = {.rows = rows, .count = 2};
    uint8_t digest[MOCKUPPAGE_HASH_BYTES];
    mockup_file held = rows[0];
    CHECK(test, mockuppage_digest(&files, digest));
    CHECK_EQ_MEM(test, digest, sizeof digest, expected, sizeof expected);
    rows[0] = rows[1];
    rows[1] = held;
    CHECK(test, mockuppage_digest(&files, digest));
    CHECK_EQ_MEM(test, digest, sizeof digest, expected, sizeof expected);
    rows[0] = rows[1];
    CHECK(test, !mockuppage_digest(&files, digest));
    files.count = 0;
    CHECK(test, !mockuppage_digest(&files, digest));
}

CTEST_SUITE("mockuppage_agreed",
            {"an_agreed_page_opens_from_its_digest_and_asks_nothing", t_an_agreed_page_opens_from_its_digest_and_asks_nothing},
            {"an_agreed_page_can_be_walked_and_sized", t_an_agreed_page_can_be_walked_and_sized},
            {"other_pages_do_not_open_as_agreed", t_other_pages_do_not_open_as_agreed},
            {"the_digest_does_not_depend_on_the_order", t_the_digest_does_not_depend_on_the_order})
