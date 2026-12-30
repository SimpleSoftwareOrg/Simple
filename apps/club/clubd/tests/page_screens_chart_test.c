#include "apps/club/clubd/tests/page_screens_kit.h"
#include "ctest/ctest.h"

static const char chart_share[] =
    "{\"name\":\"bar_share\",\"title\":\"Groups of the bar\",\"says\":\"What each group came to\",\"need\":[\"owner\"],"
    "\"sources\":[{\"name\":\"bar\",\"read\":\"money.night_bar\",\"arguments\":{\"night\":\"2027-01-16\"},\"rows\":1,"
    "\"words\":{\"name\":\"What was sold\",\"area\":\"the money\",\"calm\":\"Nothing is known.\"}}],"
    "\"document\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/bar/rows\",\"componentId\":\"night\"}},"
    "{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"so_far\",\"sold\",\"share\"]},"
    "{\"id\":\"so_far\",\"component\":\"Column\",\"juiShown\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"final\"},\"b\":false}},"
    "\"children\":[\"so_far_t\"]},"
    "{\"id\":\"so_far_t\",\"component\":\"Text\",\"text\":\"So far\"},"
    "{\"id\":\"sold\",\"component\":\"Column\",\"children\":[\"sold_t\"],"
    "\"juiShown\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"sold\"},\"b\":\"known\"}}},"
    "{\"id\":\"sold_t\",\"component\":\"Text\",\"text\":\"What is sold\"},"
    "{\"id\":\"share\",\"component\":\"BarChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\","
    "\"@accessibility\":{\"label\":\"Groups\"},\"rows\":{\"path\":\"groups\"},\"label\":{\"@path\":\"name\"},\"unknown\":\"not known\","
    "\"children\":[\"came\"]},"
    "{\"id\":\"came\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"Amount\","
    "\"value\":{\"@path\":\"cents\"}}]}";
static const char chart_drawn[] = "\"component\":\"BarChart\"";
static const char chart_told[] = "\"path\":\"_t__share\"";
static const char chart_target[] = "/look?at=/nights&wide=1280&line=80";
static const char chart_target_drawn[] = "/look?at=/nights&wide=1280&line=80&charts=1";

static void t_a_page_that_draws_no_charts_gets_them_as_text(ctest_t *test) {
    CHECK(test, page_screens_start() && page_screens_try("block", "bar_share", chart_share) && page_screens_keep(1));
    CHECK(test, page_screens_kept_nights("{\"block\":\"bar_share\"}", 2, 0));
    CHECK_EQ_U64(test, page_kit_get(chart_target_drawn, "page01"), 200);
    CHECK(test, page_kit_says(chart_drawn));
    CHECK(test, page_kit_says(chart_told));
    clubd_kit_sim.client_count = 0;
    CHECK_EQ_U64(test, page_kit_get(chart_target, "page01"), 200);
    CHECK(test, !page_kit_says("jui.chart"));
    CHECK(test, !page_kit_says(chart_drawn) && page_kit_says(chart_told));
}

CTEST_SUITE("page_screens_chart", {"a_page_that_draws_no_charts_gets_them_as_text", t_a_page_that_draws_no_charts_gets_them_as_text})
