#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/post/golden_bg_cut_utf8.h"
#include "lib/fmt/post/golden_bg_full.h"
#include "lib/fmt/post/golden_bg_longest.h"
#include "lib/fmt/post/golden_en_dropped_dress.h"
#include "lib/fmt/post/golden_en_full.h"
#include "lib/fmt/post/golden_en_longest.h"
#include "lib/fmt/post/post.h"
#include "lib/fmt/post/tests/post_fixture.h"

static post_event g_event;
static post_limits g_lim_one;
static post_limits g_lim_two;
static post_limits g_lim_three;
static post_limits g_lim_four;
static post_ticket_row g_tickets[16];
static post_image_row g_images[16];
static char g_out_one[8192];
static char g_out_two[8192];

static void check_same_twice(ctest_t *test, const unsigned char *gold, size_t gold_len) {
    post_text_result first = post_format_text(&g_event, &g_lim_one, g_out_one, sizeof g_out_one);
    post_text_result second = post_format_text(&g_event, &g_lim_one, g_out_two, sizeof g_out_two);
    CHECK_EQ_I64(test, first.status, 0);
    CHECK_EQ_I64(test, second.status, 0);
    CHECK_EQ_U64(test, first.approvable, 1);
    CHECK_EQ_U64(test, first.length, gold_len);
    CHECK_EQ_MEM(test, g_out_one, first.length, gold, gold_len);
    CHECK_EQ_MEM(test, g_out_one, first.length, g_out_two, second.length);
    CHECK_EQ_U64(test, first.dropped_parts, second.dropped_parts);
    CHECK_EQ_U64(test, first.truncated, second.truncated);
}

static void t_en_sample_matches_golden_and_is_deterministic(ctest_t *test) {
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    check_same_twice(test, golden_en_full, golden_en_full_len);
}

static void t_bg_sample_matches_golden_and_is_deterministic(ctest_t *test) {
    g_lim_one = post_fx_limits(2u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    check_same_twice(test, golden_bg_full, golden_bg_full_len);
}

static void t_en_longest_event_matches_golden(ctest_t *test) {
    g_lim_one = post_fx_limits(1u, 8192u, 1u);
    post_fx_longest(&g_event, g_tickets, g_images);
    check_same_twice(test, golden_en_longest, golden_en_longest_len);
}

static void t_bg_longest_event_matches_golden(ctest_t *test) {
    g_lim_one = post_fx_limits(2u, 8192u, 1u);
    post_fx_longest(&g_event, g_tickets, g_images);
    check_same_twice(test, golden_bg_longest, golden_bg_longest_len);
}

static void t_text_limit_at_exact_boundary_and_one_byte_over(ctest_t *test) {
    post_text_result res_exact;
    post_text_result res_tight;
    g_lim_one = post_fx_limits(1u, 230u, 1u);
    g_lim_two = post_fx_limits(1u, 229u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    res_exact = post_format_text(&g_event, &g_lim_one, g_out_one, 230u);
    res_tight = post_format_text(&g_event, &g_lim_two, g_out_two, 229u);
    CHECK_EQ_I64(test, res_exact.status, 0);
    CHECK_EQ_U64(test, res_exact.dropped_parts, 0u);
    CHECK_EQ_U64(test, res_exact.length, 230u);
    CHECK_EQ_MEM(test, g_out_one, res_exact.length, golden_en_full, golden_en_full_len);
    CHECK_EQ_I64(test, res_tight.status, 0);
    CHECK_EQ_U64(test, res_tight.dropped_parts, 16u);
    CHECK_EQ_U64(test, res_tight.truncated, 0u);
    CHECK_EQ_MEM(test, g_out_two, res_tight.length, golden_en_dropped_dress, golden_en_dropped_dress_len);
}

static void t_drop_order_drops_lowest_priority_parts_in_order(ctest_t *test) {
    post_text_result res;
    g_lim_one = post_fx_limits(1u, 203u, 1u);
    g_lim_two = post_fx_limits(1u, 111u, 1u);
    g_lim_three = post_fx_limits(1u, 82u, 1u);
    g_lim_four = post_fx_limits(1u, 36u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    res = post_format_text(&g_event, &g_lim_one, g_out_one, 203u);
    CHECK_EQ_U64(test, res.dropped_parts, 48u);
    res = post_format_text(&g_event, &g_lim_two, g_out_one, 111u);
    CHECK_EQ_U64(test, res.dropped_parts, 56u);
    res = post_format_text(&g_event, &g_lim_three, g_out_one, 82u);
    CHECK_EQ_U64(test, res.dropped_parts, 60u);
    res = post_format_text(&g_event, &g_lim_four, g_out_one, 36u);
    CHECK_EQ_U64(test, res.dropped_parts, 62u);
    CHECK_EQ_U64(test, res.truncated, 0u);
    CHECK_EQ_MEM(test, g_out_one, res.length, "Night Session", 13u);
}

static void t_utf8_cut_never_splits_cyrillic_or_four_byte_char(ctest_t *test) {
    post_text_result res;
    g_lim_one = post_fx_limits(2u, 7u, 1u);
    g_lim_two = post_fx_limits(1u, 5u, 0u);
    g_lim_three = post_fx_limits(2u, 1u, 0u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.name = core_str_from_cstr("Нощна");
    res = post_format_text(&g_event, &g_lim_one, g_out_one, 7u);
    CHECK_EQ_U64(test, res.truncated, 1u);
    CHECK_EQ_U64(test, res.length, 6u);
    CHECK_EQ_MEM(test, g_out_one, res.length, golden_bg_cut_utf8, golden_bg_cut_utf8_len);
    CHECK(test, post_fx_valid_utf8(g_out_one, res.length));
    g_event.name = core_str_from_cstr("ab\xf0\x9f\x8e\xb5" "c");
    res = post_format_text(&g_event, &g_lim_two, g_out_one, 5u);
    CHECK_EQ_U64(test, res.length, 2u);
    CHECK_EQ_U64(test, res.truncated, 1u);
    CHECK_EQ_MEM(test, g_out_one, res.length, "ab", 2u);
    CHECK(test, post_fx_valid_utf8(g_out_one, res.length));
    g_event.name = core_str_from_cstr("a\xe2\x82\xac" "b");
    res = post_format_text(&g_event, &g_lim_three, g_out_one, 1u);
    CHECK_EQ_U64(test, res.length, 1u);
    CHECK_EQ_U64(test, res.truncated, 1u);
    g_event.name = core_str_from_cstr("Нощ");
    res = post_format_text(&g_event, &g_lim_three, g_out_one, 1u);
    CHECK_EQ_U64(test, res.length, 0u);
    CHECK_EQ_U64(test, res.truncated, 1u);
}

static void t_text_limit_zero_and_above_max_use_8192_cap(ctest_t *test) {
    post_text_result res_zero;
    post_text_result res_big;
    g_lim_one = post_fx_limits(1u, 0u, 1u);
    g_lim_two = post_fx_limits(1u, 63206u, 1u);
    post_fx_longest(&g_event, g_tickets, g_images);
    res_zero = post_format_text(&g_event, &g_lim_one, g_out_one, 8192u);
    res_big = post_format_text(&g_event, &g_lim_two, g_out_two, 8192u);
    CHECK_EQ_I64(test, res_zero.status, 0);
    CHECK_EQ_I64(test, res_big.status, 0);
    CHECK_EQ_U64(test, res_zero.length, golden_en_longest_len);
    CHECK_EQ_MEM(test, g_out_one, res_zero.length, g_out_two, res_big.length);
}

static void t_cut_mask_used_field_marks_unapprovable_with_reason(ctest_t *test) {
    post_text_result res_en;
    post_text_result res_bg;
    g_lim_one = post_fx_limits(1u, 1024u, 1u);
    g_lim_two = post_fx_limits(2u, 1024u, 0u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.cut_mask = 1u | 8u | 128u;
    res_en = post_format_text(&g_event, &g_lim_one, g_out_one, 1024u);
    CHECK_EQ_I64(test, res_en.status, 1);
    CHECK_EQ_I64(test, res_en.reason, 1);
    CHECK_EQ_U64(test, res_en.approvable, 0u);
    CHECK_EQ_U64(test, res_en.cut_fields_used, 137u);
    CHECK_EQ_U64(test, res_en.length, 230u);
    res_bg = post_format_text(&g_event, &g_lim_two, g_out_two, 1024u);
    CHECK_EQ_I64(test, res_bg.status, 1);
    CHECK_EQ_U64(test, res_bg.cut_fields_used, 1u);
}

static void t_cut_mask_unused_field_stays_approvable(ctest_t *test) {
    post_text_result res;
    g_lim_one = post_fx_limits(1u, 1024u, 0u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.cut_mask = 2u | 4u | 16u | 64u | 128u | 256u;
    res = post_format_text(&g_event, &g_lim_one, g_out_one, 1024u);
    CHECK_EQ_I64(test, res.status, 0);
    CHECK_EQ_I64(test, res.reason, 0);
    CHECK_EQ_U64(test, res.approvable, 1u);
    CHECK_EQ_U64(test, res.cut_fields_used, 0u);
}

static void t_prices_hidden_and_empty_ticket_names(ctest_t *test) {
    post_text_result res;
    g_lim_one = post_fx_limits(1u, 1024u, 0u);
    g_lim_two = post_fx_limits(2u, 1024u, 1u);
    post_fx_sample(&g_event, g_tickets, g_images);
    res = post_format_text(&g_event, &g_lim_one, g_out_one, 1024u);
    CHECK_EQ_I64(test, res.status, 0);
    CHECK_EQ_U64(test, res.length, 138u);
    post_fx_set_ticket(&g_tickets[0], (post_fx_price){0, 0u}, "", "");
    post_fx_set_ticket(&g_tickets[1], (post_fx_price){55, 1u}, "", "");
    g_event.ticket_count = 2u;
    g_event.name = core_str_from_cstr("");
    g_event.djs = core_str_from_cstr("");
    g_event.short_description_bg = core_str_from_cstr("");
    g_event.dress_code_bg = core_str_from_cstr("");
    res = post_format_text(&g_event, &g_lim_two, g_out_two, 1024u);
    CHECK_EQ_I64(test, res.status, 0);
    g_out_two[res.length] = '\0';
    CHECK_EQ_STR(test, "Пет, 15 май 2026, 23:00\n\nБилети: Безплатно; 0.55 EUR / двойка", g_out_two);
}

static void t_empty_name_falls_back_to_date_and_cuts_on_utf8(ctest_t *test) {
    post_text_result res;
    g_lim_one = post_fx_limits(2u, 5u, 0u);
    post_fx_sample(&g_event, g_tickets, g_images);
    g_event.name = core_str_from_cstr("");
    g_event.djs = core_str_from_cstr("");
    g_event.short_description_bg = core_str_from_cstr("");
    g_event.dress_code_bg = core_str_from_cstr("");
    res = post_format_text(&g_event, &g_lim_one, g_out_one, 5u);
    CHECK_EQ_I64(test, res.status, 0);
    CHECK_EQ_U64(test, res.dropped_parts, 0u);
    CHECK_EQ_U64(test, res.truncated, 1u);
    CHECK_EQ_U64(test, res.length, 4u);
    CHECK_EQ_MEM(test, g_out_one, res.length, "Пе", 4u);
    CHECK(test, post_fx_valid_utf8(g_out_one, res.length));
}

CTEST_SUITE(
    "post_text",
    {"en_sample_matches_golden_and_is_deterministic", t_en_sample_matches_golden_and_is_deterministic},
    {"bg_sample_matches_golden_and_is_deterministic", t_bg_sample_matches_golden_and_is_deterministic},
    {"en_longest_event_matches_golden", t_en_longest_event_matches_golden},
    {"bg_longest_event_matches_golden", t_bg_longest_event_matches_golden},
    {"text_limit_at_exact_boundary_and_one_byte_over", t_text_limit_at_exact_boundary_and_one_byte_over},
    {"drop_order_drops_lowest_priority_parts_in_order", t_drop_order_drops_lowest_priority_parts_in_order},
    {"utf8_cut_never_splits_cyrillic_or_four_byte_char", t_utf8_cut_never_splits_cyrillic_or_four_byte_char},
    {"text_limit_zero_and_above_max_use_8192_cap", t_text_limit_zero_and_above_max_use_8192_cap},
    {"cut_mask_used_field_marks_unapprovable_with_reason", t_cut_mask_used_field_marks_unapprovable_with_reason},
    {"cut_mask_unused_field_stays_approvable", t_cut_mask_unused_field_stays_approvable},
    {"prices_hidden_and_empty_ticket_names", t_prices_hidden_and_empty_ticket_names},
    {"empty_name_falls_back_to_date_and_cuts_on_utf8", t_empty_name_falls_back_to_date_and_cuts_on_utf8})
