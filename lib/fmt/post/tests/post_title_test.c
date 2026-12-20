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
static char g_out_one[256];
static char g_out_two[256];

static void t_title_en_and_bg_include_name_and_short_date(ctest_t *test) {
    post_text_result res_en;
    post_text_result res_bg;
    g_lim_one = post_fx_limits(1u, 0u, 0u);
    g_lim_two = post_fx_limits(2u, 0u, 0u);
    g_lim_one.title_max_bytes = 58u;
    g_lim_two.title_max_bytes = 58u;
    post_fx_sample(&g_event, g_tickets, g_images);
    res_en = post_format_title(&g_event, &g_lim_one, g_out_one, 58u);
    res_bg = post_format_title(&g_event, &g_lim_two, g_out_two, 58u);
    CHECK_EQ_I64(test, res_en.status, 0);
    CHECK_EQ_U64(test, res_en.dropped_parts, 0u);
    CHECK_EQ_U64(test, res_en.truncated, 0u);
    CHECK_EQ_MEM(test, g_out_one, res_en.length, "Night Session - 15 May 2026", 27u);
    CHECK_EQ_I64(test, res_bg.status, 0);
    CHECK_EQ_MEM(test, g_out_two, res_bg.length, "Night Session - 15 май 2026", 30u);
}

static void t_title_at_exact_boundary_and_one_byte_over(ctest_t *test) {
    post_text_result res_exact;
    post_text_result res_short;
    g_lim_one = post_fx_limits(1u, 0u, 0u);
    g_lim_two = post_fx_limits(1u, 0u, 0u);
    g_lim_one.title_max_bytes = 27u;
    g_lim_two.title_max_bytes = 26u;
    post_fx_sample(&g_event, g_tickets, g_images);
    res_exact = post_format_title(&g_event, &g_lim_one, g_out_one, 27u);
    res_short = post_format_title(&g_event, &g_lim_two, g_out_two, 26u);
    CHECK_EQ_U64(test, res_exact.dropped_parts, 0u);
    CHECK_EQ_U64(test, res_exact.length, 27u);
    CHECK_EQ_MEM(test, g_out_one, res_exact.length, "Night Session - 15 May 2026", 27u);
    CHECK_EQ_U64(test, res_short.dropped_parts, 2u);
    CHECK_EQ_U64(test, res_short.truncated, 0u);
    CHECK_EQ_MEM(test, g_out_two, res_short.length, "Night Session", 13u);
}

static void t_title_drops_date_then_cuts_name_on_utf8_boundary(ctest_t *test) {
    post_text_result res;
    g_lim_one = post_fx_limits(2u, 0u, 0u);
    g_lim_one.title_max_bytes = 7u;
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.name = core_str_from_cstr("Нощна");
    res = post_format_title(&g_event, &g_lim_one, g_out_one, 7u);
    CHECK_EQ_I64(test, res.status, 0);
    CHECK_EQ_U64(test, res.dropped_parts, 2u);
    CHECK_EQ_U64(test, res.truncated, 1u);
    CHECK_EQ_U64(test, res.length, 6u);
    CHECK_EQ_MEM(test, g_out_one, res.length, "Нощ", 6u);
    CHECK(test, post_fx_valid_utf8(g_out_one, res.length));
}

static void t_title_without_name_formats_date_and_cuts_safely(ctest_t *test) {
    post_text_result res_fit;
    post_text_result res_cut;
    g_lim_one = post_fx_limits(2u, 0u, 0u);
    g_lim_two = post_fx_limits(2u, 0u, 0u);
    g_lim_one.title_max_bytes = 20u;
    g_lim_two.title_max_bytes = 6u;
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.name = core_str_from_cstr("");
    res_fit = post_format_title(&g_event, &g_lim_one, g_out_one, 20u);
    res_cut = post_format_title(&g_event, &g_lim_two, g_out_two, 6u);
    CHECK_EQ_U64(test, res_fit.truncated, 0u);
    CHECK_EQ_MEM(test, g_out_one, res_fit.length, "15 май 2026", 14u);
    CHECK_EQ_U64(test, res_cut.truncated, 1u);
    CHECK_EQ_U64(test, res_cut.length, 5u);
    CHECK_EQ_MEM(test, g_out_two, res_cut.length, "15 м", 5u);
    CHECK(test, post_fx_valid_utf8(g_out_two, res_cut.length));
}

static void t_title_ignores_cut_mask_and_is_deterministic(ctest_t *test) {
    post_text_result first;
    post_text_result second;
    g_lim_one = post_fx_limits(1u, 0u, 0u);
    g_lim_one.title_max_bytes = 58u;
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.cut_mask = 511u;
    first = post_format_title(&g_event, &g_lim_one, g_out_one, 58u);
    second = post_format_title(&g_event, &g_lim_one, g_out_two, 58u);
    CHECK_EQ_I64(test, first.status, 0);
    CHECK_EQ_U64(test, first.approvable, 1u);
    CHECK_EQ_U64(test, first.cut_fields_used, 0u);
    CHECK_EQ_MEM(test, g_out_one, first.length, g_out_two, second.length);
}

static void t_title_zero_limit_is_rejected(ctest_t *test) {
    post_text_result res;
    g_lim_one = post_fx_limits(1u, 0u, 0u);
    post_fx_sample(&g_event, g_tickets, g_images);
    res = post_format_title(&g_event, &g_lim_one, g_out_one, 64u);
    CHECK_EQ_I64(test, res.status, 2);
}

CTEST_SUITE(
    "post_title",
    {"title_en_and_bg_include_name_and_short_date", t_title_en_and_bg_include_name_and_short_date},
    {"title_at_exact_boundary_and_one_byte_over", t_title_at_exact_boundary_and_one_byte_over},
    {"title_drops_date_then_cuts_name_on_utf8_boundary", t_title_drops_date_then_cuts_name_on_utf8_boundary},
    {"title_without_name_formats_date_and_cuts_safely", t_title_without_name_formats_date_and_cuts_safely},
    {"title_ignores_cut_mask_and_is_deterministic", t_title_ignores_cut_mask_and_is_deterministic},
    {"title_zero_limit_is_rejected", t_title_zero_limit_is_rejected})
