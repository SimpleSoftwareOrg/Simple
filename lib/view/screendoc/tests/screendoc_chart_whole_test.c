#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_chart_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static const char whole_known[] = "\"value\":{\"@path\":\"spent_count\"},\"known\":{\"@path\":\"known\"}";

static const char *whole_with(const char *series, const char *line) {
    const char *parts = screendoc_chart_kit_everywhere(screendoc_chart_kit_parts,
        (screendoc_kit_edit){.old = "\"value\":{\"@path\":\"asked_count\"}", .fresh = series});
    return screendoc_chart_kit_judged(screendoc_chart_kit_everywhere(parts, (screendoc_kit_edit){.old = "\"children\":[\"bars\",\"pie\"]},", .fresh = line}));
}

static const char *whole_listed(const char *series, const char *line) {
    static const char frame[] = "\"children\":[\"bars\",\"pie\",\"list\"]},"
                                "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"days\",\"componentId\":\"line\"}},";
    return whole_with(series, screendoc_kit_joined(frame, line, ","));
}

static void t_an_amount_that_may_be_an_estimate_has_no_chart(ctest_t *test) {
    static const char used[] = "{\"id\":\"line\",\"component\":\"Column\",\"juiShown\":{\"@path\":\"estimated\"},\"children\":[\"dot\"]},"
                               "{\"id\":\"dot\",\"component\":\"Text\",\"text\":\"An estimate\"}";
    static const char cost[] = "\"value\":{\"@path\":\"line_cents\"},\"known\":{\"@path\":\"known\"}";
    CHECK(test, screendoc_kit_holds(whole_listed(cost, used), "so it cannot show this value yet."));
    CHECK(test, screendoc_kit_holds(whole_listed("\"value\":{\"@path\":\"line_cents\"}", used), "so it cannot show this value yet."));
    CHECK_EQ_STR(test, whole_listed(whole_known, used), "");
}

static void t_what_a_chart_knows_does_not_speak_for_a_text(ctest_t *test) {
    static const char bare[] = "{\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,"
                               "\"text\":{\"@call\":\"formatNumber\",\"args\":{\"value\":{\"@path\":\"spent_count\"}}}}";
    static const char shown[] = "{\"id\":\"line\",\"component\":\"Column\",\"juiShown\":{\"@path\":\"known\"},\"children\":[\"dot\"]},"
                                "{\"id\":\"dot\",\"component\":\"Text\",\"juiVerbatim\":true,"
                                "\"text\":{\"@call\":\"formatNumber\",\"args\":{\"value\":{\"@path\":\"spent_count\"}}}}";
    CHECK(test, screendoc_kit_holds(whole_listed(whole_known, bare), "in words or in a condition: known"));
    CHECK_EQ_STR(test, whole_listed(whole_known, shown), "");
    CHECK_EQ_STR(test, whole_with(whole_known, "\"children\":[\"bars\",\"pie\"]},"), "");
}

CTEST_SUITE("screendoc_chart_whole", {"an_amount_that_may_be_an_estimate_has_no_chart", t_an_amount_that_may_be_an_estimate_has_no_chart},
            {"what_a_chart_knows_does_not_speak_for_a_text", t_what_a_chart_knows_does_not_speak_for_a_text})
