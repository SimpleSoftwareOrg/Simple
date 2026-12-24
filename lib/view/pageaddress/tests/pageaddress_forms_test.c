#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageaddress/tests/kit.h"

static void t_every_form_reads_as_its_own_row(ctest_t *t) {
    for (uint16_t index = 0; index < ADDRESS_KIT_FORMS; index++) {
        CHECK_EQ_STR(t, address_kit_row_of(address_kit_forms[index].sample), address_kit_forms[index].row.pattern);
    }
}

static void t_every_form_is_written_with_equal_bytes(ctest_t *t) {
    for (uint16_t index = 0; index < ADDRESS_KIT_FORMS; index++) CHECK(t, address_kit_round_trip(address_kit_forms[index].sample));
}

static void t_the_table_of_every_form_is_sound(ctest_t *t) {
    uint16_t bad = 0;
    CHECK_EQ_I64(t, pageaddress_sound(address_kit_table(), ADDRESS_KIT_FORMS, &bad), PAGEADDRESS_SOUND);
}

static void t_a_fixed_word_wins_over_a_placeholder(ctest_t *t) {
    CHECK_EQ_STR(t, address_kit_row_of("/team/rights"), "/team/rights");
    CHECK_EQ_STR(t, address_kit_row_of("/team/12"), "/team/{number}");
    CHECK_EQ_STR(t, address_kit_row_of("/bar/stock"), "/bar/stock");
    CHECK_EQ_STR(t, address_kit_row_of("/bar/15"), "/bar/{till}");
    CHECK_EQ_STR(t, address_kit_row_of("/change/new"), "/change/new");
    CHECK_EQ_STR(t, address_kit_row_of("/change/night"), "/change/{name}");
    CHECK_EQ_STR(t, address_kit_row_of("/change/new/add"), "/change/{name}/add");
}

static void t_the_path_values_are_given_in_order(ctest_t *t) {
    pageaddress address;
    CHECK(t, address_kit_reads("/bar/stock/123456789/42", &address));
    CHECK_EQ_U64(t, address.path_count, 2);
    CHECK(t, address_kit_value_is(address.path[0], "123456789"));
    CHECK(t, address_kit_value_is(address.path[1], "42"));
    CHECK_EQ_U64(t, address.named_count, 0);
}

static void t_an_address_of_no_row_is_refused(ctest_t *t) {
    static const char *const unknown[] = {"", "nights", "/night", "/night/", "/nights/", "//", "/nights//2026-12",
                                          "/unknown", "/bar/stock/123456789/1/2", "/ui/x", "/look", "/night/2026-12-26#top",
                                          "/nights?", "/nights?after=b.1#x"};
    pageaddress address;
    for (uint16_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) CHECK(t, !address_kit_reads(unknown[index], &address));
}

static void t_writing_refuses_what_reading_would_refuse(ctest_t *t) {
    pageaddress address;
    static char place[ADDRESS_KIT_TEXT_BYTES];
    core_buf_t written;
    CHECK(t, core_buf_init(&written, place, sizeof place));
    core_buf_put_char(&written, '>');
    CHECK(t, address_kit_reads("/team/4", &address));
    address.path[0] = core_str_from_cstr("0");
    CHECK(t, !pageaddress_write(address_kit_table(), ADDRESS_KIT_FORMS, &address, &written));
    address.path[0] = core_str_from_cstr("4/x");
    CHECK(t, !pageaddress_write(address_kit_table(), ADDRESS_KIT_FORMS, &address, &written));
    address.path_count = 0;
    CHECK(t, !pageaddress_write(address_kit_table(), ADDRESS_KIT_FORMS, &address, &written));
    CHECK_EQ_STR(t, core_buf_cstr(&written), ">");
}

static void t_writing_appends_and_refuses_a_full_buffer(ctest_t *t) {
    pageaddress address;
    char place[8];
    core_buf_t written;
    CHECK(t, address_kit_reads("/shifts", &address));
    CHECK(t, core_buf_init(&written, place, sizeof place));
    CHECK(t, pageaddress_write(address_kit_table(), ADDRESS_KIT_FORMS, &address, &written));
    CHECK_EQ_STR(t, core_buf_cstr(&written), "/shifts");
    CHECK(t, core_buf_init(&written, place, 7));
    CHECK(t, !pageaddress_write(address_kit_table(), ADDRESS_KIT_FORMS, &address, &written));
}

CTEST_SUITE("pageaddress_forms",
    { "every_form_reads_as_its_own_row", t_every_form_reads_as_its_own_row },
    { "every_form_is_written_with_equal_bytes", t_every_form_is_written_with_equal_bytes },
    { "the_table_of_every_form_is_sound", t_the_table_of_every_form_is_sound },
    { "a_fixed_word_wins_over_a_placeholder", t_a_fixed_word_wins_over_a_placeholder },
    { "the_path_values_are_given_in_order", t_the_path_values_are_given_in_order },
    { "an_address_of_no_row_is_refused", t_an_address_of_no_row_is_refused },
    { "writing_refuses_what_reading_would_refuse", t_writing_refuses_what_reading_would_refuse },
    { "writing_appends_and_refuses_a_full_buffer", t_writing_appends_and_refuses_a_full_buffer })
