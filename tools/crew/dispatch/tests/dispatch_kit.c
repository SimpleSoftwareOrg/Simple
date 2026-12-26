#include "tools/crew/dispatch/tests/dispatch_kit.h"

#include <stddef.h>
#include <stdlib.h>

#include "lib/base/core/buf.h"

enum { TEXT_BYTES = 4194304, WRITTEN_BYTES = 8192 };

static char g_text[TEXT_BYTES];
static char g_written[WRITTEN_BYTES];
static core_buf_t g_output;
static uint32_t g_refused_write;
static uint32_t g_writes;

static const dispatch_kit_row g_rows[DISPATCH_KIT_EVENTS] = {
    {"run\tdone\t100\tcoder\tno\tnothing\tnext_step\n", 1},
    {"interface\tdone\t107\tcoder\tno\tdeleting\town\n", 0},
    {"place\tdone\t114\tcoder\tyes\tnothing\twake\n", 11},
    {"run\tfailed\t121\tcoder\tno\tnothing\town\n", 0},
    {"answered\tdone\t105\tcoder\tyes\tnothing\twake\n", 9},
    {"landing\tdone\t112\tcoder\tno\tnothing\ttell\n", 8},
    {"run\tdone\t119\tcoder\tno\tnothing\tnext_step\n", 1},
    {"run\tlost\t103\tcoder\tno\tnothing\trepeat\n", 4},
    {"run\tdone\t110\treader\tno\tnothing\tnext_step\n", 2},
    {"run\tdone\t117\treader\tno\tnothing\tnext_step\n", 2},
    {"place\tdone\t0\tnone\tyes\tnothing\twake\n", 11},
    {"answered\tdone\t108\tcoder\tyes\tnothing\twake\n", 9},
    {"landing\tdone\t115\tcoder\tyes\tnothing\twake\n", 7},
    {"answered\tdone\t0\tdesigner\tyes\tnothing\twake\n", 9},
    {"check\tlost\t106\tcoder\tno\tnothing\trepeat\n", 5},
    {"limit\tdone\t0\tnone\tyes\tnothing\twake\n", 10},
    {"check\tlost\t120\tinvestigator\tyes\tnothing\trepeat\n", 5},
    {"run\tdone\t104\treader\tno\tnothing\tnext_step\n", 2},
    {"run\tdone\t111\tcoder\tno\tmoney\town\n", 0},
    {"run\tdone\t118\tcoder\tno\tnothing\tnext_step\n", 1},
    {"run\tdone\t102\treader\tno\tnothing\tnext_step\n", 2},
    {"answered\tdone\t109\tcoder\tyes\toutside\town\n", 0},
    {"check\tdone\t116\tcoder\tno\tnothing\tnext_step\n", 3},
    {"check\tdone\t100\tcoder\tno\tnothing\tnext_step\n", 3},
    {"check\tdone\t107\tcoder\tno\trights\town\n", 0},
    {"landing\tdone\t114\tcoder\tyes\tnothing\twake\n", 7},
    {"landing\tlost\t121\tcoder\tyes\tnothing\trepeat\n", 6},
    {"interface\tdone\t105\tcoder\tyes\tnothing\ttell\n", 12},
    {"run\tlost\t112\tclerk\tno\tnothing\trepeat\n", 4},
    {"asked\tdone\t119\tcoder\tyes\tnothing\town\n", 0},
    {"run\tdone\t103\treader\tno\tnothing\tnext_step\n", 2},
    {"check\tfailed\t110\tcoder\tno\tnothing\town\n", 0},
    {"run\tlost\t117\tcoder\tno\tnothing\trepeat\n", 4},
    {"landing\tdone\t101\tcoder\tyes\tnothing\twake\n", 7},
    {"limit\tfailed\t0\tnone\tyes\tnothing\town\n", 0},
    {"run\tdone\t115\tcoder\tno\tnothing\tnext_step\n", 1},
    {"check\tdone\t122\tinvestigator\tno\tnothing\tnext_step\n", 3},
    {"landing\tfailed\t106\tcoder\tyes\tnothing\town\n", 0},
    {"check\tdone\t113\tcoder\tno\tnothing\tnext_step\n", 3},
    {"landing\tdone\t120\tcoder\tno\tnothing\ttell\n", 8},
    {"run\tdone\t104\tcoder\tno\tnothing\tnext_step\n", 1},
    {"interface\tdone\t111\tcoder\tyes\tnothing\ttell\n", 12},
    {"run\tdone\t118\tcoder\tno\tnothing\tnext_step\n", 1},
    {"run\tlost_again\t102\tcoder\tno\tnothing\town\n", 0},
    {"check\tdone\t109\tinvestigator\tno\tnothing\tnext_step\n", 3},
    {"answered\tdone\t116\tcoder\tno\tnothing\t\n", 0},
    {"run\tdone\t100\tcoder\tno\tnothing\tnext_step\n", 1},
    {"run\tdone\t107\tdesigner\tno\tnothing\town\n", 0},
    {"landing\tdone\t114\tcoder\tno\tnothing\ttell\n", 8},
    {"asked\tdone\t121\tcritic\tyes\trights\town\n", 0},
    {"run\tdone\t105\tcoder\tno\tnothing\tnext_step\n", 1},
    {"landing\tdone\t112\tcoder\tyes\tnothing\t\n", 7},
    {"answered\tdone\t119\tcoder\tyes\tnothing\twake\n", 9},
    {"run\tdone\t103\treader\tno\tnothing\tnext_step\n", 2},
    {"other\tdone\t0\tnone\tno\tnothing\town\n", 0},
    {"landing\tdone\t117\tinvestigator\tno\tnothing\town\n", 8},
    {"run\tdone\t101\tcoder\tno\tnothing\tnext_step\n", 1},
    {"run\tlost\t108\tanalyst\tyes\tnothing\trepeat\n", 4},
    {"run\tdone\t115\tcoder\tno\tnothing\tnext_step\n", 1},
    {"run\tdone\t122\tcoder\tyes\tnothing\town\n", 0},
};

const dispatch_kit_row *dispatch_kit_rows(void) {
    return g_rows;
}

static void put(core_buf_t *text, const char *part) {
    core_buf_put_str(text, core_str_from_cstr(part));
}

core_str_t dispatch_kit_text(const char *day_line, const dispatch_kit_lines *lines, uint32_t count) {
    core_buf_t text;
    dispatch_kit_require(core_buf_init(&text, g_text, sizeof g_text));
    put(&text, day_line);
    put(&text, "what\tstate\titem\tjob\topen\ttouches\tdid\n");
    for (uint32_t index = 0; index < count; index++) {
        for (uint32_t time = 0; time < lines[index].times; time++) put(&text, lines[index].text);
    }
    dispatch_kit_require(!core_buf_overflow(&text));
    return core_buf_str(&text);
}

core_str_t dispatch_kit_whole_day(const char *date) {
    static dispatch_kit_lines lines[DISPATCH_KIT_EVENTS];
    static char day_line[64];
    core_buf_t line;
    dispatch_kit_require(core_buf_init(&line, day_line, sizeof day_line));
    put(&line, "day\t");
    put(&line, date);
    put(&line, "\twhole\t60\n");
    for (uint32_t index = 0; index < DISPATCH_KIT_EVENTS; index++) lines[index] = (dispatch_kit_lines){g_rows[index].text, 1};
    return dispatch_kit_text(day_line, lines, DISPATCH_KIT_EVENTS);
}

static bool write_line(void *context, const char *text, size_t length) {
    core_buf_t *output = context;
    g_writes++;
    if (g_writes == g_refused_write) return false;
    core_buf_put(output, text, length);
    return !core_buf_overflow(output);
}

dispatch_out dispatch_kit_out(uint32_t refused_write) {
    dispatch_kit_require(core_buf_init(&g_output, g_written, sizeof g_written));
    g_refused_write = refused_write;
    g_writes = 0;
    return (dispatch_out){&g_output, write_line};
}

const char *dispatch_kit_written(void) {
    return core_buf_cstr(&g_output);
}

void dispatch_kit_require(bool holds) {
    if (!holds) abort();
}
