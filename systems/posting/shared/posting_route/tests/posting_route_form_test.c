#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_route/posting_route.h"

static posting_route_table form_table;
static posting_route_form form_found;
static const posting_route_subject FORM_POST = {.channel = 4, .brand = 2, .lang = "en"};

static posting_route_row form_row(uint16_t route_id) {
    return (posting_route_row){.route_id = route_id, .used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 1, .lang = "en"};
}

static posting_route_form form_with(uint16_t route_id, uint8_t parts) {
    return (posting_route_form){.route_id = route_id, .channel = 4, .parts = parts, .enabled = 1, .lang_two = "bg",
                                .text_max_chars = 768, .image_max = 1, .variant_count = 1, .variants = "square"};
}

static void form_open(void) {
    memset(&form_table, 0, sizeof form_table);
    for (uint16_t route_id = 1; route_id <= 3; route_id++) form_table.routes[route_id - 1u] = form_row(route_id);
}

static void form_take(ctest_t *test, posting_route_form form) {
    CHECK(test, posting_route_take_form(&form_table, &form));
}

static uint8_t form_parts_for(const posting_route_change *change) {
    return posting_route_form_for(&form_table, &FORM_POST, change, &form_found) ? form_found.parts : 255u;
}

static void t_a_route_keeps_its_last_form(ctest_t *test) {
    posting_route_form second = form_with(64, 3);
    form_open();
    CHECK(test, !posting_route_form_of(&form_table, 64, 4, &form_found));
    form_take(test, form_with(64, 127));
    form_take(test, second);
    CHECK(test, posting_route_form_of(&form_table, 64, 4, &form_found));
    CHECK_EQ_MEM(test, &form_found, sizeof form_found, &second, 140);
    CHECK(test, !posting_route_form_of(&form_table, 63, 4, &form_found));
    CHECK_EQ_U64(test, form_found.parts, 0);
}

static void t_a_form_is_only_for_its_channel(ctest_t *test) {
    form_open();
    form_take(test, form_with(2, 1));
    CHECK(test, !posting_route_form_of(&form_table, 2, 5, &form_found));
    form_table.forms[1].channel = 5;
    CHECK_EQ_U64(test, form_parts_for(NULL), 255);
}

static void t_a_removed_form_is_gone_on_every_channel(ctest_t *test) {
    posting_route_form removed = {.route_id = 2, .channel = 5};
    form_open();
    form_take(test, form_with(2, 1));
    form_take(test, removed);
    CHECK(test, !posting_route_form_of(&form_table, 2, 4, &form_found));
    CHECK_EQ_U64(test, form_table.forms[1].route_id, 0);
}

static void t_routes_outside_the_table_have_no_form(ctest_t *test) {
    posting_route_form form = form_with(0, 1);
    form_open();
    CHECK(test, !posting_route_take_form(&form_table, &form));
    form.route_id = 65;
    CHECK(test, !posting_route_take_form(&form_table, &form));
    CHECK(test, !posting_route_form_of(&form_table, 0, 4, &form_found));
    CHECK(test, !posting_route_form_of(&form_table, 65, 4, &form_found));
}

static void t_a_post_takes_the_first_fitting_route_that_has_a_form(ctest_t *test) {
    form_open();
    CHECK_EQ_U64(test, form_parts_for(NULL), 255);
    form_take(test, form_with(3, 3));
    CHECK_EQ_U64(test, form_parts_for(NULL), 3);
    form_take(test, form_with(2, 0));
    CHECK_EQ_U64(test, form_parts_for(NULL), 0);
    form_table.routes[1].enabled = 0;
    CHECK_EQ_U64(test, form_parts_for(NULL), 3);
    form_table.routes[2].brand = 7;
    CHECK_EQ_U64(test, form_parts_for(NULL), 255);
}

static void t_a_change_counts_before_the_table_holds_it(ctest_t *test) {
    posting_route_row row = form_row(2);
    static const posting_route_form removed = {.route_id = 2, .channel = 4};
    static posting_route_form form;
    form = form_with(2, 5);
    form_open();
    form_table.routes[1].enabled = 0;
    form_take(test, form_with(2, 9));
    CHECK_EQ_U64(test, form_parts_for(&(posting_route_change){.route = NULL}), 255);
    CHECK_EQ_U64(test, form_parts_for(&(posting_route_change){.route = &row}), 9);
    CHECK_EQ_U64(test, form_parts_for(&(posting_route_change){.route = &row, .form = &form}), 5);
    form_table.routes[1].enabled = 1;
    CHECK_EQ_U64(test, form_parts_for(&(posting_route_change){.form = &form}), 5);
    CHECK_EQ_U64(test, form_parts_for(&(posting_route_change){.form = &removed}), 255);
    row.enabled = 0;
    CHECK_EQ_U64(test, form_parts_for(&(posting_route_change){.route = &row}), 255);
}

CTEST_SUITE("posting_route_form",
            {"a_route_keeps_its_last_form", t_a_route_keeps_its_last_form},
            {"a_form_is_only_for_its_channel", t_a_form_is_only_for_its_channel},
            {"a_removed_form_is_gone_on_every_channel", t_a_removed_form_is_gone_on_every_channel},
            {"routes_outside_the_table_have_no_form", t_routes_outside_the_table_have_no_form},
            {"a_post_takes_the_first_fitting_route_that_has_a_form", t_a_post_takes_the_first_fitting_route_that_has_a_form},
            {"a_change_counts_before_the_table_holds_it", t_a_change_counts_before_the_table_holds_it})
