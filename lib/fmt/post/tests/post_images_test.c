#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/post/post.h"
#include "lib/fmt/post/tests/post_fixture.h"

static post_event g_event;
static post_limits g_lim_one;
static post_limits g_lim_two;
static post_ticket_row g_tickets[16];
static post_image_row g_images[16];
static post_image_choice g_choices_one[16];
static post_image_choice g_choices_two[16];

static void t_picks_by_variant_preference_then_ascending_order(ctest_t *test) {
    post_image_result res;
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_lim_one.image_max = 4u;
    g_lim_one.accepted_variants[0] = core_str_from_cstr("portrait");
    g_lim_one.accepted_variants[1] = core_str_from_cstr("square");
    g_lim_one.accepted_count = 2u;
    res = post_pick_images(&g_event, &g_lim_one, g_choices_one, 4u);
    CHECK_EQ_I64(test, res.status, 0);
    CHECK_EQ_U64(test, res.approvable, 1u);
    CHECK_EQ_U64(test, res.count, 3u);
    CHECK_EQ_U64(test, g_choices_one[0].source_index, 2u);
    CHECK_EQ_U64(test, g_choices_one[0].order, 10u);
    CHECK_EQ_U64(test, g_choices_one[1].source_index, 1u);
    CHECK_EQ_U64(test, g_choices_one[1].order, 20u);
    CHECK_EQ_U64(test, g_choices_one[2].source_index, 0u);
    CHECK_EQ_U64(test, g_choices_one[2].order, 30u);
}

static void t_tie_order_preserves_input_index_and_skips_dup_variant(ctest_t *test) {
    post_image_result res;
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_images[1].order = 10u;
    g_lim_one.image_max = 2u;
    g_lim_one.accepted_variants[0] = core_str_from_cstr("portrait");
    g_lim_one.accepted_variants[1] = core_str_from_cstr("portrait");
    g_lim_one.accepted_count = 2u;
    res = post_pick_images(&g_event, &g_lim_one, g_choices_one, 2u);
    CHECK_EQ_I64(test, res.status, 0);
    CHECK_EQ_U64(test, res.count, 2u);
    CHECK_EQ_U64(test, g_choices_one[0].source_index, 1u);
    CHECK_EQ_U64(test, g_choices_one[1].source_index, 2u);
}

static void t_missing_required_variant_marks_unapprovable(ctest_t *test) {
    post_image_result res;
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_lim_one.image_max = 4u;
    g_lim_one.require_variant = 1u;
    g_lim_one.accepted_variants[0] = core_str_from_cstr("banner");
    g_lim_one.accepted_count = 1u;
    res = post_pick_images(&g_event, &g_lim_one, g_choices_one, 4u);
    CHECK_EQ_I64(test, res.status, 1);
    CHECK_EQ_I64(test, res.reason, 2);
    CHECK_EQ_U64(test, res.approvable, 0u);
    CHECK_EQ_U64(test, res.missing_variant, 1u);
    CHECK_EQ_U64(test, res.count, 0u);
}

static void t_no_images_optional_is_ok_and_required_is_unapprovable(ctest_t *test) {
    post_image_result res_opt;
    post_image_result res_req;
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    g_lim_two = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.images = NULL;
    g_event.image_count = 0u;
    g_lim_one.image_max = 0u;
    g_lim_two.image_max = 2u;
    g_lim_two.image_min = 1u;
    g_lim_two.accepted_variants[0] = core_str_from_cstr("portrait");
    g_lim_two.accepted_count = 1u;
    res_opt = post_pick_images(&g_event, &g_lim_one, NULL, 0u);
    res_req = post_pick_images(&g_event, &g_lim_two, g_choices_one, 2u);
    CHECK_EQ_I64(test, res_opt.status, 0);
    CHECK_EQ_U64(test, res_opt.count, 0u);
    CHECK_EQ_I64(test, res_req.status, 1);
    CHECK_EQ_I64(test, res_req.reason, 2);
    CHECK_EQ_U64(test, res_req.missing_variant, 1u);
}

static void t_cut_images_bit_marks_unapprovable_with_cut_reason(ctest_t *test) {
    post_image_result res;
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.cut_mask = 256u;
    g_lim_one.image_max = 4u;
    g_lim_one.require_variant = 1u;
    g_lim_one.accepted_variants[0] = core_str_from_cstr("banner");
    g_lim_one.accepted_count = 1u;
    res = post_pick_images(&g_event, &g_lim_one, g_choices_one, 4u);
    CHECK_EQ_I64(test, res.status, 1);
    CHECK_EQ_I64(test, res.reason, 1);
    CHECK_EQ_U64(test, res.approvable, 0u);
    CHECK_EQ_U64(test, res.cut_fields_used, 256u);
    CHECK_EQ_U64(test, res.missing_variant, 1u);
}

static void t_image_choice_capacity_boundary_and_determinism(ctest_t *test) {
    post_image_result first;
    post_image_result second;
    post_image_result small;
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_lim_one.image_max = 3u;
    g_lim_one.accepted_variants[0] = core_str_from_cstr("portrait");
    g_lim_one.accepted_variants[1] = core_str_from_cstr("square");
    g_lim_one.accepted_count = 2u;
    small = post_pick_images(&g_event, &g_lim_one, g_choices_one, 2u);
    first = post_pick_images(&g_event, &g_lim_one, g_choices_one, 3u);
    second = post_pick_images(&g_event, &g_lim_one, g_choices_two, 3u);
    CHECK_EQ_I64(test, small.status, 7);
    CHECK_EQ_I64(test, first.status, 0);
    CHECK_EQ_U64(test, first.count, 3u);
    CHECK_EQ_U64(test, first.count, second.count);
    CHECK_EQ_MEM(test, g_choices_one, sizeof g_choices_one[0] * 3u,
                 g_choices_two, sizeof g_choices_two[0] * 3u);
}

CTEST_SUITE(
    "post_images",
    {"picks_by_variant_preference_then_ascending_order", t_picks_by_variant_preference_then_ascending_order},
    {"tie_order_preserves_input_index_and_skips_dup_variant", t_tie_order_preserves_input_index_and_skips_dup_variant},
    {"missing_required_variant_marks_unapprovable", t_missing_required_variant_marks_unapprovable},
    {"no_images_optional_is_ok_and_required_is_unapprovable", t_no_images_optional_is_ok_and_required_is_unapprovable},
    {"cut_images_bit_marks_unapprovable_with_cut_reason", t_cut_images_bit_marks_unapprovable_with_cut_reason},
    {"image_choice_capacity_boundary_and_determinism", t_image_choice_capacity_boundary_and_determinism})
