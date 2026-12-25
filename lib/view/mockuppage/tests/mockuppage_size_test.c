#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/mockuppage/tests/mockuppage_kit.h"

static const char size_note[] = "[{\"words\":\"This proposal and the next one are too large to stand beside each other, so one is shown.\"}]";

static void size_show(ctest_t *test, const uint32_t *texts, uint32_t variants, size_t parts) {
    CHECK(test, mockuppage_kit_many(texts, variants));
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, mockuppage_kit_parts(), parts);
}

static void t_the_largest_pair_has_441_parts(ctest_t *test) {
    static const uint32_t texts[] = {189, 189};
    size_show(test, texts, 2, 441);
    CHECK_EQ_STR(test, mockuppage_kit_kind("LookShown"), "Compare");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/notes"), "[]");
}

static void t_a_pair_of_381_parts_shows_one_and_says_why(ctest_t *test) {
    static const uint32_t texts[] = {190, 189};
    size_show(test, texts, 2, 247);
    CHECK_EQ_STR(test, mockuppage_kit_kind("LookShown"), "Column");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/notes"), size_note);
    CHECK_EQ_I64(test, mockuppage_kit_look("pair 1"), MOCKUPPAGE_REFUSED);
    CHECK_EQ_I64(test, mockuppage_kit_look("only 2"), MOCKUPPAGE_LOOKED);
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, mockuppage_kit_parts(), 246);
}

static void t_the_largest_mockup_has_356_parts(ctest_t *test) {
    static const uint32_t texts[] = {299};
    size_show(test, texts, 1, 356);
}

static void t_of_three_proposals_each_pair_can_be_seen(ctest_t *test) {
    static const uint32_t texts[] = {2, 2, 2};
    size_show(test, texts, 3, 67);
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/proposals"),
                 "[{\"words\":\"A and B (shown)\",\"view\":\"pair 1\"},{\"words\":\"B and C\",\"view\":\"pair 2\"},{\"words\":\"A and C\",\"view\":\"pair 3\"},"
                 "{\"words\":\"Only A\",\"view\":\"only 1\"},{\"words\":\"Only B\",\"view\":\"only 2\"},{\"words\":\"Only C\",\"view\":\"only 3\"}]");
    CHECK_EQ_I64(test, mockuppage_kit_look("pair 3"), MOCKUPPAGE_LOOKED);
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockuppage_kit_prop("LookShown", "children"), "[\"LookSide1\",\"LookSide3\"]");
    CHECK_EQ_STR(test, mockuppage_kit_prop("LookShown", "labels"), "[\"Proposal A\",\"Proposal C\"]");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/why3"), "\"c\"");
}

static void t_parts_and_bytes_have_a_border(ctest_t *test) {
    static mockup_set set;
    set.variant_count = 2;
    set.screen_count = 2;
    set.parts[0][1] = 80;
    set.parts[1][1] = 300;
    set.bytes[0][1] = 27648;
    set.bytes[1][1] = 27648;
    CHECK(test, mockuppage_fits(&set, 1, 2));
    set.bytes[1][1] = 27649;
    CHECK(test, !mockuppage_fits(&set, 1, 2));
    set.bytes[1][1] = 0;
    set.parts[0][1] = 81;
    CHECK(test, !mockuppage_fits(&set, 2, 1));
    set.parts[0][1] = 0;
    CHECK(test, !mockuppage_fits(&set, 1, 1));
    CHECK(test, !mockuppage_fits(&set, 0, 1));
    CHECK(test, !mockuppage_fits(&set, 1, 3));
}

CTEST_SUITE("mockuppage_size",
            {"the_largest_pair_has_441_parts", t_the_largest_pair_has_441_parts},
            {"a_pair_of_381_parts_shows_one_and_says_why", t_a_pair_of_381_parts_shows_one_and_says_why},
            {"the_largest_mockup_has_356_parts", t_the_largest_mockup_has_356_parts},
            {"of_three_proposals_each_pair_can_be_seen", t_of_three_proposals_each_pair_can_be_seen},
            {"parts_and_bytes_have_a_border", t_parts_and_bytes_have_a_border})
