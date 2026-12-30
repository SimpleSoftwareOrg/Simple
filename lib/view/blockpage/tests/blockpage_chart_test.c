#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/blockpage.h"
#include "lib/view/screendoc/tests/screendoc_chart_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { CHART_ARENA = 1048576, CHART_ROWS = 32768, CHART_POINTS = 31 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char chart_read_bytes[CHART_ARENA];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char chart_scratch_bytes[CHART_ARENA];
static char chart_lines[BLOCKPAGE_BUFFER_BYTES];
static blockpage chart_build;
static screenframe_source chart_source;

__attribute__((noinline)) static bool chart_opened(bool told) {
    static blockpage_page page;
    page.title = core_str_from_cstr("System");
    page.route = core_str_from_cstr("/system");
    page.person = core_str_from_cstr("Ash");
    page.block_count = 1;
    page.next_answered = true;
    page.charts_told = told;
    return blockpage_open(&chart_build, &page);
}

__attribute__((noinline)) static void chart_source_named(void) {
    chart_source = (screenframe_source){.name = core_str_from_cstr("The figures"), .area = core_str_from_cstr("the program"),
                                        .calm = core_str_from_cstr("Nothing."), .one = core_str_from_cstr("row"),
                                        .many = core_str_from_cstr("rows"), .state = SCREENFRAME_ROWS};
}

static const char *chart_page_of(const char *parts, const char *rows, bool told) {
    static blockpage_block block;
    core_arena_t arena;
    core_arena_t scratch;
    core_buf_t lines;
    chart_source_named();
    CORE_ARENA_START(&arena, chart_read_bytes);
    CORE_ARENA_START(&scratch, chart_scratch_bytes);
    CORE_BUF_START(&lines, chart_lines);
    if (json_parse(&arena, core_str_from_cstr(rows), NULL, &chart_source.rows, NULL) != JSON_OK) return "no rows";
    if (*screendoc_chart_kit_judged(parts) != '\0') return "refused";
    block = (blockpage_block){.key = core_str_from_cstr("b1"), .title = core_str_from_cstr("Figures"), .doc = screendoc_kit_read(), .sources = &chart_source,
                             .source_count = 1};
    if (!chart_opened(told) || !blockpage_put(&chart_build, 0, &block, &scratch)) return "not put";
    return blockpage_close(&chart_build, &lines, &scratch).verdict == BLOCKPAGE_FITS ? core_buf_cstr(&lines) : "does not fit";
}

static const char *chart_page(const char *rows, bool told) {
    return chart_page_of(screendoc_chart_kit_parts, rows, told);
}

static bool chart_weighed(void) {
    static screenframe_room room;
    core_arena_t arena;
    CORE_ARENA_START(&arena, chart_read_bytes);
    if (!screenframe_room_of(&room, core_str_from_cstr(chart_lines), &arena) || !screenframe_room_enough(&room)) return false;
    return room.values == chart_build.room.values && room.bytes == chart_build.room.bytes && room.components == chart_build.room.components &&
           room.weight.kept == chart_build.room.kept;
}

static const char *chart_rows(uint32_t points) {
    static char rows[CHART_ROWS];
    core_buf_t text;
    CORE_BUF_START(&text, rows);
    core_buf_put_str(&text, core_str_from_cstr("[{\"id\":\"all\",\"total_count\":5,\"days\":["));
    for (uint32_t index = 0; index < points; index++) {
        core_buf_put_str(&text, core_str_from_cstr(index == 0 ? "" : ","));
        core_buf_put_str(&text, core_str_from_cstr("{\"day\":\"2026-12-24\",\"asked_count\":123456,\"slow_ms_count\":7890}"));
    }
    core_buf_put_str(&text, core_str_from_cstr("],\"parts\":[{\"part\":\"own\",\"share_count\":100}]}]"));
    return core_buf_overflow(&text) ? "" : core_buf_cstr(&text);
}

static void t_a_block_draws_its_charts_from_lists_of_the_row(ctest_t *test) {
    const char *lines = chart_page(chart_rows(2), false);
    CHECK(test, strstr(lines, "\"component\":\"BarChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\"") != NULL);
    CHECK(test, strstr(lines, "\"_labels\":[\"Thu\",\"Thu\"],\"asked\":[123456,123456],\"slow\":[7890,7890],") != NULL);
    CHECK(test, strstr(lines, "\"_values\":[100]") != NULL && strstr(lines, "\"rows\":{\"path\"") == NULL);
    CHECK(test, chart_weighed());
}

static void t_what_a_chart_tells_counts_as_spoken(ctest_t *test) {
    CHECK(test, strstr(chart_page(chart_rows(CHART_POINTS), false), "\"_told\":") != NULL && chart_weighed());
    uint64_t many = chart_build.pieces[0].all.cost[BLOCKPAGE_COSTS - 1];
    CHECK(test, strstr(chart_page(chart_rows(1), false), "\"_told\":") != NULL);
    CHECK(test, many > CHART_POINTS * 40 && chart_build.pieces[0].all.cost[BLOCKPAGE_COSTS - 1] < many / 10);
}

static void t_a_page_told_without_charts_has_none(ctest_t *test) {
    const char *lines = chart_page(chart_rows(2), true);
    CHECK(test, strstr(lines, "jui.chart") == NULL && strstr(lines, "_c__") == NULL);
    CHECK(test, strstr(lines, "\"_t__bars\":[{\"text\":\"Thu 24 Dec: Requests 123,456, Slow ones 7,890\u00a0ms; ") != NULL);
    CHECK(test, chart_weighed());
}

static void t_the_heaviest_block_of_charts_fits(ctest_t *test) {
    const char *six = chart_page_of(screendoc_chart_kit_many(6, 1, "Requests"), chart_rows(CHART_POINTS), false);
    CHECK(test, strstr(six, "\"_c__c5\":[{\"_labels\":[\"24 Dec\"") != NULL && chart_weighed());
    const char *two = chart_page_of(screendoc_chart_kit_many(2, 4, "Disk"), chart_rows(CHART_POINTS), false);
    CHECK(test, strstr(two, "\"_c__c1\":[{\"_labels\":[\"24 Dec\"") != NULL && chart_weighed());
    CHECK(test, strstr(chart_page_of(screendoc_chart_kit_many(2, 4, "Disk"), chart_rows(CHART_POINTS), true), "\"_t__c1\":[{\"text\":\"") != NULL);
}

CTEST_SUITE("blockpage_chart", {"a_block_draws_its_charts_from_lists_of_the_row", t_a_block_draws_its_charts_from_lists_of_the_row},
            {"what_a_chart_tells_counts_as_spoken", t_what_a_chart_tells_counts_as_spoken},
            {"a_page_told_without_charts_has_none", t_a_page_told_without_charts_has_none},
            {"the_heaviest_block_of_charts_fits", t_the_heaviest_block_of_charts_fits})
