#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/blockpage.h"
#include "lib/view/screendoc/tests/screendoc_chart_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { CHART_ARENA = 1048576, CHART_ROWS = 65536, CHART_POINTS = 31, CHART_TURNS = 10 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char chart_read_bytes[CHART_ARENA];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char chart_scratch_bytes[CHART_ARENA];
static char chart_lines[BLOCKPAGE_BUFFER_BYTES];
static blockpage chart_build;
static blockpage_verdict chart_first;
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

static const char *chart_closed(blockpage_block *block, core_arena_t *scratch) {
    core_buf_t lines;
    CORE_BUF_START(&lines, chart_lines);
    for (uint32_t turn = 0; turn < CHART_TURNS; turn++) {
        if (!blockpage_put(&chart_build, 0, block, scratch)) return "not put";
        blockpage_verdict verdict = blockpage_close(&chart_build, &lines, scratch).verdict;
        if (turn == 0) chart_first = verdict;
        if (verdict == BLOCKPAGE_FITS) return core_buf_cstr(&lines);
        if (verdict == BLOCKPAGE_SPOILT) return "spoilt";
    }
    return "does not fit";
}

static const char *chart_page_with(const char *refused, const char *rows, bool told) {
    static blockpage_block block;
    core_arena_t arena;
    core_arena_t scratch;
    if (*refused != '\0') return refused;
    chart_source_named();
    CORE_ARENA_START(&arena, chart_read_bytes);
    CORE_ARENA_START(&scratch, chart_scratch_bytes);
    if (json_parse(&arena, core_str_from_cstr(rows), NULL, (json_output_t){&chart_source.rows, NULL}) != JSON_OK) return "no rows";
    block = (blockpage_block){.key = core_str_from_cstr("b1"), .title = core_str_from_cstr("Figures"), .doc = screendoc_kit_read(), .sources = &chart_source,
                             .source_count = 1};
    return chart_opened(told) ? chart_closed(&block, &scratch) : "not open";
}

static const char *chart_page_of(const char *parts, const char *rows, bool told) {
    return chart_page_with(screendoc_chart_kit_judged(parts), rows, told);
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
    CHECK(test, strstr(lines, "\"_labels\":[\"Thu\",\"Thu\"],\"asked\":[123456,123456],\"_u__asked\":[],\"slow\":[7890,7890],") != NULL);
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

static const char *chart_many_rows(uint32_t rows, const char *point) {
    static char text_bytes[CHART_ROWS];
    core_buf_t text;
    CORE_BUF_START(&text, text_bytes);
    for (uint32_t row = 0; row < rows; row++) {
        core_buf_put_str(&text, core_str_from_cstr(row == 0 ? "[{\"id\":\"r" : ",{\"id\":\"r"));
        core_buf_put_u64(&text, row);
        for (uint32_t index = 0; index < CHART_POINTS; index++) {
            core_buf_put_str(&text, core_str_from_cstr(index == 0 ? "\",\"days\":[" : ","));
            core_buf_put_str(&text, core_str_from_cstr(point));
        }
        core_buf_put_str(&text, core_str_from_cstr("]}"));
    }
    core_buf_put_char(&text, ']');
    return core_buf_overflow(&text) ? "" : core_buf_cstr(&text);
}

static bool chart_drawn(const char *lines) {
    return chart_first == BLOCKPAGE_FITS && strstr(lines, "\"_labels\":[") != NULL && chart_weighed();
}

static void t_the_heaviest_block_of_charts_fits(ctest_t *test) {
    static const char point[] = "{\"day\":\"2025-12-24\",\"asked_count\":1073741823}";
    static const char gap[] = "{\"day\":\"2025-12-24\"}";
    static const uint32_t shapes[][2] = {{4, 1}, {2, 2}, {1, 5}};
    for (uint32_t index = 0; index < sizeof shapes / sizeof *shapes; index++) {
        const char *parts = screendoc_chart_kit_many(shapes[index][0], shapes[index][1], "Own work");
        CHECK(test, chart_drawn(chart_page_of(parts, chart_many_rows(1, point), false)));
        CHECK(test, strstr(chart_page_of(parts, chart_many_rows(1, point), true), "\"_t__c0\":[{\"text\":\"Wed 24 Dec") != NULL);
        CHECK(test, strstr(chart_page_of(parts, chart_many_rows(1, gap), false), "not known") != NULL && chart_first == BLOCKPAGE_FITS);
    }
}

static const char *chart_edited(uint32_t charts, const char *old_text, const char *fresh) {
    return screendoc_chart_kit_everywhere(screendoc_chart_kit_many(charts, 1, "Requests"), (screendoc_kit_edit){.old = old_text, .fresh = fresh});
}

static void t_what_is_accepted_is_drawn_with_long_words_too(ctest_t *test) {
    static const char money[] = "{\"day\":\"2026-12-24\",\"taken_cents\":-1073741823}";
    static const char name[] = "{\"old\":\"A name of forty letters stands at a point\",\"asked_count\":123456}";
    static const char half[] = "{\"day\":\"2026-12-24\"},{\"day\":\"2026-12-24\",\"asked_count\":123456}";
    CHECK(test, chart_drawn(chart_page_of(chart_edited(4, "asked_count", "taken_cents"), chart_many_rows(1, money), false)));
    CHECK(test, chart_drawn(chart_page_of(chart_edited(3, "\"@path\":\"day\"", "\"@path\":\"old\""), chart_many_rows(1, name), false)));
    const char *parts = chart_edited(1, "\"not known\"", "\"not known, the counter did not run on this day and nobody wrote it down\"");
    CHECK(test, strstr(chart_page_of(parts, chart_many_rows(1, half), false), "at most 31.") != NULL);
    CHECK(test, strstr(chart_page_of(parts, chart_many_rows(1, "{\"day\":\"2026-12-24\"}"), false), "24 Dec: not known, the counter") != NULL);
}

static bool chart_stands(const char *lines) {
    return strstr(lines, "\"_labels\":[") != NULL && strstr(lines, "too long for this page now") == NULL && chart_weighed();
}

static void t_a_block_with_many_rows_becomes_shorter(ctest_t *test) {
    static const char point[] = "{\"day\":\"2026-12-24\",\"asked_count\":123456}";
    static const char money[] = "{\"day\":\"2025-12-24\",\"taken_cents\":-1073741823}";
    const char *parts = chart_edited(1, "asked_count", "taken_cents");
    CHECK(test, chart_stands(chart_page_with(screendoc_chart_kit_listed(parts), chart_many_rows(3, money), false)));
    CHECK(test, chart_stands(chart_page_with(screendoc_chart_kit_listed(parts), chart_many_rows(7, money), false)));
    parts = screendoc_chart_kit_many(1, 1, "Requests");
    CHECK(test, chart_drawn(chart_page_with(screendoc_chart_kit_listed(parts), chart_many_rows(3, point), false)));
    const char *lines = chart_page_with(screendoc_chart_kit_listed(parts), chart_many_rows(8, point), false);
    CHECK_EQ_U64(test, chart_first, BLOCKPAGE_SHORTER);
    CHECK(test, chart_stands(lines));
}

CTEST_SUITE("blockpage_chart", {"a_block_draws_its_charts_from_lists_of_the_row", t_a_block_draws_its_charts_from_lists_of_the_row},
            {"what_a_chart_tells_counts_as_spoken", t_what_a_chart_tells_counts_as_spoken},
            {"a_page_told_without_charts_has_none", t_a_page_told_without_charts_has_none},
            {"the_heaviest_block_of_charts_fits", t_the_heaviest_block_of_charts_fits},
            {"what_is_accepted_is_drawn_with_long_words_too", t_what_is_accepted_is_drawn_with_long_words_too},
            {"a_block_with_many_rows_becomes_shorter", t_a_block_with_many_rows_becomes_shorter})
