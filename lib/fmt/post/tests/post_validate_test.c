#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/post/post.h"
#include "lib/fmt/post/tests/post_fixture.h"

static post_event g_event;
static post_limits g_lim_one;
static post_limits g_lim_two;
static post_limits g_lim_three;
static post_ticket_row g_tickets[16];
static post_image_row g_images[16];
static post_image_choice g_choices[16];
static char g_out[8192];

static void t_pinned_bounds_and_struct_sizes_match_spec(ctest_t *test) {
    CHECK_EQ_U64(test, POST_NAME_MAX, 56u);
    CHECK_EQ_U64(test, POST_DJS_MAX, 16u);
    CHECK_EQ_U64(test, POST_DJ_BYTES_MAX, 64u);
    CHECK_EQ_U64(test, POST_DJS_BYTES_MAX, 1024u);
    CHECK_EQ_U64(test, POST_DESC_EN_MAX, 4096u);
    CHECK_EQ_U64(test, POST_DESC_BG_MAX, 8192u);
    CHECK_EQ_U64(test, POST_SHORT_EN_MAX, 512u);
    CHECK_EQ_U64(test, POST_SHORT_BG_MAX, 1024u);
    CHECK_EQ_U64(test, POST_DRESS_EN_MAX, 256u);
    CHECK_EQ_U64(test, POST_DRESS_BG_MAX, 512u);
    CHECK_EQ_U64(test, POST_TICKETS_MAX, 16u);
    CHECK_EQ_U64(test, POST_TICKET_NAME_EN_MAX, 64u);
    CHECK_EQ_U64(test, POST_TICKET_NAME_BG_MAX, 128u);
    CHECK_EQ_U64(test, POST_IMAGES_MAX, 16u);
    CHECK_EQ_U64(test, POST_VARIANT_MAX, 32u);
    CHECK_EQ_U64(test, POST_URL_MAX, 256u);
    CHECK_EQ_U64(test, POST_TEXT_OUTPUT_MAX, 8192u);
    CHECK_EQ_U64(test, POST_CUT_KNOWN_MASK, 511u);
    CHECK_EQ_U64(test, sizeof(post_local_date), 8u);
    CHECK_EQ_U64(test, sizeof(post_ticket_row), 208u);
    CHECK_EQ_U64(test, sizeof(post_image_row), 296u);
    CHECK_EQ_U64(test, sizeof(post_image_choice), 296u);
}

static void t_null_pointers_and_bad_enums_return_err_arg(ctest_t *test) {
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    g_lim_two = post_fx_limits(3u, 1024u, 1u);
    g_lim_three = post_fx_limits(1u, 1024u, 2u);
    post_fx_sample(&g_event, g_tickets, g_images);
    CHECK_EQ_I64(test, post_format_text(NULL, &g_lim_one, g_out, 1024u).status, 2);
    CHECK_EQ_I64(test, post_format_text(&g_event, NULL, g_out, 1024u).status, 2);
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, NULL, 1024u).status, 2);
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_two, g_out, 1024u).status, 2);
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_three, g_out, 1024u).status, 2);
    CHECK_EQ_I64(test, post_pick_images(&g_event, &g_lim_one, NULL, 1u).status, 2);
    g_lim_one.image_max = 1u;
    g_lim_one.require_variant = 1u;
    CHECK_EQ_I64(test, post_pick_images(&g_event, &g_lim_one, g_choices, 1u).status, 2);
}

static void t_overlong_fields_and_unknown_cut_mask_return_err_bound(ctest_t *test) {
    static char over_name[57];
    static char over_dj[65];
    static char seventeen_djs[35];
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    memset(over_name, 'a', sizeof over_name);
    memset(over_dj, 'b', sizeof over_dj);
    memset(seventeen_djs, 'x', sizeof seventeen_djs);
    for (size_t index = 1u; index < sizeof seventeen_djs; index += 2u) {
        seventeen_djs[index] = '\n';
    }
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.name = (core_str_t){over_name, 57u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 3);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.djs = (core_str_t){over_dj, 65u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 3);
    g_event.djs = (core_str_t){seventeen_djs, 33u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 3);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.cut_mask = 512u;
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 3);
}

static void t_invalid_utf8_in_text_and_ticket_fields_is_refused(ctest_t *test) {
    static const char bad_seq[2] = "\xc3\x28";
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.name = (core_str_t){bad_seq, 2u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 4);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.description_bg = (core_str_t){bad_seq, 2u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 4);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.dress_code_bg = (core_str_t){bad_seq, 2u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 4);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_tickets[0].name_bg_len = 1u;
    g_tickets[0].name_bg[0] = (char)0xFF;
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 4);
}

static void t_date_validation_checks_leap_years_and_ranges(ctest_t *test) {
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.start_local = (post_local_date){2024u, 2u, 29u, 23u, 59u, 3u, 0u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 0);
    g_event.start_local = (post_local_date){2100u, 2u, 29u, 23u, 59u, 0u, 0u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 5);
    g_event.start_local = (post_local_date){1969u, 12u, 31u, 0u, 0u, 2u, 0u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 5);
    g_event.start_local = (post_local_date){2026u, 5u, 15u, 24u, 0u, 4u, 0u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 5);
    g_event.start_local = (post_local_date){2026u, 5u, 15u, 23u, 0u, 7u, 0u};
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 1024u).status, 5);
}

static void t_image_variant_and_url_validation_refuses_bad_rows(ctest_t *test) {
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    post_fx_set_image(&g_images[0], 1u, "Portrait", "https://media.club.example/a.jpg");
    CHECK_EQ_I64(test, post_pick_images(&g_event, &g_lim_one, g_choices, 0u).status, 6);
    post_fx_set_image(&g_images[0], 1u, "portrait", "http://media.club.example/a.jpg");
    CHECK_EQ_I64(test, post_pick_images(&g_event, &g_lim_one, g_choices, 0u).status, 6);
    post_fx_set_image(&g_images[0], 1u, "portrait", "https://media.club.example/a b.jpg");
    CHECK_EQ_I64(test, post_pick_images(&g_event, &g_lim_one, g_choices, 0u).status, 6);
    post_fx_set_image(&g_images[0], 1u, "portrait", "https://");
    CHECK_EQ_I64(test, post_pick_images(&g_event, &g_lim_one, g_choices, 0u).status, 6);
}

static void t_ticket_and_output_buffer_boundaries(ctest_t *test) {
    g_lim_one = post_fx_limits(1u, 230u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 229u).status, 7);
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 230u).status, 0);
    g_tickets[0].price = -1;
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 230u).status, 3);
    g_tickets[0].price = 0;
    g_tickets[0].per_couple = 2u;
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 230u).status, 3);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.ticket_count = 17u;
    CHECK_EQ_I64(test, post_format_text(&g_event, &g_lim_one, g_out, 230u).status, 3);
}

CTEST_SUITE(
    "post_validate",
    {"pinned_bounds_and_struct_sizes_match_spec", t_pinned_bounds_and_struct_sizes_match_spec},
    {"null_pointers_and_bad_enums_return_err_arg", t_null_pointers_and_bad_enums_return_err_arg},
    {"overlong_fields_and_unknown_cut_mask_return_err_bound",
     t_overlong_fields_and_unknown_cut_mask_return_err_bound},
    {"invalid_utf8_in_text_and_ticket_fields_is_refused", t_invalid_utf8_in_text_and_ticket_fields_is_refused},
    {"date_validation_checks_leap_years_and_ranges", t_date_validation_checks_leap_years_and_ranges},
    {"image_variant_and_url_validation_refuses_bad_rows", t_image_variant_and_url_validation_refuses_bad_rows},
    {"ticket_and_output_buffer_boundaries", t_ticket_and_output_buffer_boundaries})
