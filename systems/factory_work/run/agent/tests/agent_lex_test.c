#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/agent/agent.h"

enum { MOST_LINES = 16 };

static agent_scan scan;
static agent_line lines[MOST_LINES];
static uint32_t line_count;

static void scan_text(const char *text, size_t len, uint32_t chunk) {
    agent_input input = {.bytes = (const unsigned char *)text, .len = len, .chunk = chunk, .offset = 0u};
    agent_line line;
    while (input.len > 0u) {
        size_t used = agent_feed(&scan, &input, &line);
        if (line.kind != AGENT_LINE_NONE && line_count < MOST_LINES) {
            lines[line_count] = line;
            line_count++;
        }
        input.bytes += used;
        input.len -= used;
        input.offset += (uint32_t)used;
    }
}

static void scan_fresh(void) {
    agent_begin(&scan);
    memset(lines, 0, sizeof lines);
    line_count = 0;
}

static void scan_all(const char *text) {
    scan_fresh();
    scan_text(text, strlen(text), 0u);
}

static bool all_are(uint8_t kind) {
    for (uint32_t index = 0; index < line_count; index++) {
        if (lines[index].kind != kind) return false;
    }
    return line_count > 0u;
}

static const char *deep_line(size_t arrays) {
    static char deep[160];
    memset(deep, 0, sizeof deep);
    memcpy(deep, "{\"a\":", 5u);
    memset(deep + 5, '[', arrays);
    memset(deep + 5 + arrays, ']', arrays);
    memcpy(deep + 5 + 2 * arrays, "}\n", 2u);
    return deep;
}

static void t_a_step_line_is_one_step(ctest_t *test) {
    scan_all("{\"type\":\"step_start\",\"part\":{\"type\":\"step-start\",\"id\":\"prt_1\"}}\n");
    CHECK_EQ_U64(test, line_count, 1u);
    CHECK_EQ_U64(test, lines[0].kind, AGENT_LINE_STEP);
    CHECK_EQ_U64(test, lines[0].chunk, 0u);
    CHECK_EQ_U64(test, lines[0].offset, 0u);
}

static void t_blank_lines_are_skipped(ctest_t *test) {
    scan_all("\n  \r\n{\"type\":\"text\",\"part\":{\"text\":\"hi\"}}\n\n");
    CHECK_EQ_U64(test, line_count, 1u);
    CHECK_EQ_U64(test, lines[0].kind, AGENT_LINE_TEXT);
    CHECK_EQ_U64(test, lines[0].offset, 5u);
}

static void t_nested_values_and_arrays_are_walked(ctest_t *test) {
    scan_all("{\"a\":[1,{\"type\":\"error\"},[true,null,-2.5e-3]],\"b\":{\"c\":{\"d\":{\"e\":{\"f\":\"g\"}}}},\"type\":\"text\"}\n");
    CHECK_EQ_U64(test, line_count, 1u);
    CHECK_EQ_U64(test, lines[0].kind, AGENT_LINE_TEXT);
    scan_all("{\"type\":\"text\",\"a\":[{\"type\":\"error\"}]}\n");
    CHECK_EQ_U64(test, lines[0].kind, AGENT_LINE_TEXT);
}

static void t_broken_lines_are_malformed(ctest_t *test) {
    scan_all("{\"type\":\"text\"\n[1,2]\n42\n\"text\"\n{\"type\":\"text\"}x\n{\"type\":\"text\",}\n{\"a\" 1}\n{\"a\":1]\n"
             "{\"a\":tru e}\n");
    CHECK_EQ_U64(test, line_count, 9u);
    CHECK(test, all_are(AGENT_LINE_MALFORMED));
}

static void t_objects_without_a_known_type_are_unknown(ctest_t *test) {
    scan_all("{\"event\":\"agy\"}\n{\"type\":\"session\"}\n{}\n{\"type\":7}\n{\"type\":\"step_start\",\"type\":\"other\"}\n");
    CHECK_EQ_U64(test, line_count, 5u);
    CHECK(test, all_are(AGENT_LINE_UNKNOWN));
}

static void t_depth_stops_at_sixty_four(ctest_t *test) {
    scan_all(deep_line(63u));
    CHECK_EQ_U64(test, line_count, 1u);
    CHECK_EQ_U64(test, lines[0].kind, AGENT_LINE_UNKNOWN);
    scan_all(deep_line(64u));
    CHECK_EQ_U64(test, line_count, 1u);
    CHECK_EQ_U64(test, lines[0].kind, AGENT_LINE_MALFORMED);
}

static void t_escapes_are_read_and_checked(ctest_t *test) {
    scan_all("{\"ty\\u0070e\":\"text\"}\n{\"type\":\"te\\u0078t\"}\n{\"type\":\"text\",\"x\":\"a\\\"b\\\\c\\/d\\n\\u00e9\"}\n"
             "{\"type\":\"text\",\"x\":\"\\q\"}\n{\"type\":\"text\",\"x\":\"\\u12g4\"}\n{\"type\":\"text\",\"x\":\"a\tb\"}\n");
    CHECK_EQ_U64(test, line_count, 6u);
    CHECK_EQ_U64(test, lines[0].kind, AGENT_LINE_UNKNOWN);
    CHECK_EQ_U64(test, lines[1].kind, AGENT_LINE_UNKNOWN);
    CHECK_EQ_U64(test, lines[2].kind, AGENT_LINE_TEXT);
    CHECK_EQ_U64(test, lines[3].kind, AGENT_LINE_MALFORMED);
    CHECK_EQ_U64(test, lines[4].kind, AGENT_LINE_MALFORMED);
    CHECK_EQ_U64(test, lines[5].kind, AGENT_LINE_MALFORMED);
}

static void t_a_line_split_across_chunks_keeps_its_start(ctest_t *test) {
    static const char text[] = "{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\"}}\n{\"type\":\"text\"}\n";
    scan_fresh();
    scan_text(text, 10u, 4u);
    CHECK_EQ_U64(test, line_count, 0u);
    scan_text(text + 10, sizeof text - 11u, 5u);
    CHECK_EQ_U64(test, line_count, 2u);
    CHECK_EQ_U64(test, lines[0].kind, AGENT_LINE_TOOL);
    CHECK_EQ_STR(test, lines[0].tool, "shell");
    CHECK_EQ_U64(test, lines[0].chunk, 4u);
    CHECK_EQ_U64(test, lines[0].offset, 0u);
    CHECK_EQ_U64(test, lines[1].kind, AGENT_LINE_TEXT);
    CHECK_EQ_U64(test, lines[1].chunk, 5u);
    CHECK_EQ_U64(test, lines[1].offset, 34u);
}

static void t_the_last_line_needs_no_newline(ctest_t *test) {
    agent_line line;
    scan_all("{\"type\":\"text\"}");
    CHECK_EQ_U64(test, line_count, 0u);
    CHECK(test, agent_finish(&scan, &line));
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_TEXT);
    CHECK(test, !agent_finish(&scan, &line));
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_NONE);
    scan_all("{\"type\":");
    CHECK(test, agent_finish(&scan, &line));
    CHECK_EQ_U64(test, line.kind, AGENT_LINE_MALFORMED);
    scan_all("  ");
    CHECK(test, !agent_finish(&scan, &line));
}

static void t_a_broken_scan_is_reset(ctest_t *test) {
    scan_fresh();
    CHECK(test, agent_scan_ok(&scan));
    scan.lex = 200u;
    CHECK(test, !agent_scan_ok(&scan));
    scan_text("{\"type\":\"text\"}\n{\"type\":\"text\"}\n", 32u, 0u);
    CHECK_EQ_U64(test, line_count, 2u);
    CHECK_EQ_U64(test, lines[0].kind, AGENT_LINE_MALFORMED);
    CHECK_EQ_U64(test, lines[1].kind, AGENT_LINE_TEXT);
    agent_break(&scan);
    scan_text("{\"type\":\"text\"}\n", 16u, 0u);
    CHECK_EQ_U64(test, line_count, 3u);
    CHECK_EQ_U64(test, lines[2].kind, AGENT_LINE_MALFORMED);
}

CTEST_SUITE("agent_lex",
            {"a_step_line_is_one_step", t_a_step_line_is_one_step},
            {"blank_lines_are_skipped", t_blank_lines_are_skipped},
            {"nested_values_and_arrays_are_walked", t_nested_values_and_arrays_are_walked},
            {"broken_lines_are_malformed", t_broken_lines_are_malformed},
            {"objects_without_a_known_type_are_unknown", t_objects_without_a_known_type_are_unknown},
            {"depth_stops_at_sixty_four", t_depth_stops_at_sixty_four},
            {"escapes_are_read_and_checked", t_escapes_are_read_and_checked},
            {"a_line_split_across_chunks_keeps_its_start", t_a_line_split_across_chunks_keeps_its_start},
            {"the_last_line_needs_no_newline", t_the_last_line_needs_no_newline},
            {"a_broken_scan_is_reset", t_a_broken_scan_is_reset})
