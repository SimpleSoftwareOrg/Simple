#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"
#include "ctest/ctest.h"

static const char cfg_pages_plan_line[] = "page_plan one.plan 1111111111111111111111111111111111111111111111111111111111111111\n";
static const char cfg_pages_site_line[] = "page_site one.site 2222222222222222222222222222222222222222222222222222222222222222\n";

static desk_ctl_parsed cfg_pages_parsed;
static desk_ctl_parse_err cfg_pages_err;
static char cfg_pages_text[512];

static bool cfg_pages_parse(const char *first, const char *second, const char *third) {
    core_buf_t out;
    if (!core_buf_init(&out, cfg_pages_text, sizeof cfg_pages_text)) return false;
    core_buf_put_str(&out, core_str_from_cstr(first));
    core_buf_put_str(&out, core_str_from_cstr(second));
    core_buf_put_str(&out, core_str_from_cstr(third));
    return desk_ctl_parse_settings(core_buf_str(&out), core_str_from_cstr(""), &cfg_pages_parsed, &cfg_pages_err);
}

static bool cfg_pages_refused(const char *first, const char *second, const char *third, const char *reason) {
    return !cfg_pages_parse(first, second, third) && strcmp(cfg_pages_err.reason, reason) == 0;
}

static void t_a_plan_and_its_description_are_taken(ctest_t *test) {
    CHECK(test, cfg_pages_parse(cfg_pages_site_line, cfg_pages_plan_line, ""));
    CHECK_EQ_MEM(test, cfg_pages_parsed.page_plan_file, cfg_pages_parsed.page_plan_file_len, "one.plan", 8u);
    CHECK_EQ_MEM(test, cfg_pages_parsed.page_site_file, cfg_pages_parsed.page_site_file_len, "one.site", 8u);
    CHECK_EQ_U64(test, cfg_pages_parsed.page_plan_expected_hash[31], 0x11);
    CHECK_EQ_U64(test, cfg_pages_parsed.page_site_expected_hash[31], 0x22);
}

static void t_one_without_the_other_is_refused(ctest_t *test) {
    CHECK(test, cfg_pages_refused(cfg_pages_plan_line, "", "", "page_plan_without_its_pair"));
    CHECK(test, cfg_pages_refused(cfg_pages_site_line, "", "", "page_plan_without_its_pair"));
    CHECK(test, cfg_pages_parse("", "", ""));
}

static void t_a_second_or_broken_line_is_refused(ctest_t *test) {
    CHECK(test, cfg_pages_refused(cfg_pages_plan_line, cfg_pages_site_line, cfg_pages_plan_line, "bad_page_ref"));
    CHECK(test, cfg_pages_refused(cfg_pages_plan_line, cfg_pages_site_line, cfg_pages_site_line, "bad_page_ref"));
    CHECK(test, cfg_pages_refused("page_plan one.plan 11\n", cfg_pages_site_line, "", "bad_page_ref"));
    CHECK(test, cfg_pages_refused("page_plan ../one.plan ", cfg_pages_plan_line + 19, cfg_pages_site_line, "bad_page_ref"));
    CHECK(test, cfg_pages_refused("page_plan\n", cfg_pages_site_line, "", "bad_page_ref"));
}

CTEST_SUITE("desk_cfg_pages",
            {"a_plan_and_its_description_are_taken", t_a_plan_and_its_description_are_taken},
            {"one_without_the_other_is_refused", t_one_without_the_other_is_refused},
            {"a_second_or_broken_line_is_refused", t_a_second_or_broken_line_is_refused})
