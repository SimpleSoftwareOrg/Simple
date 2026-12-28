#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/run_tools/tests/run_tools_bench.h"

static run_view screen;
static char room[RUN_TOOLS_TEXT_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static void check_line(const uint8_t *data, size_t size) {
    core_buf_t text;
    require(core_buf_init(&text, room, sizeof room));
    if (size >= sizeof room) return;
    hide_put_line(&text, (core_str_t){.ptr = (const char *)data, .len = size});
    require(!core_buf_overflow(&text) && core_buf_len(&text) == size);
}

static void check_log(const uint8_t *data, size_t size) {
    core_buf_t text;
    memset(&screen, 0, sizeof screen);
    screen.run_id = 1;
    screen.log_count = 1;
    while (size > 0u && screen.text_bytes + size <= sizeof screen.text) {
        memcpy(screen.text + screen.text_bytes, data, size);
        screen.text_bytes += size & UINT32_MAX;
    }
    require(core_buf_init(&text, room, sizeof room));
    run_tools_say_log(&text, &screen, NULL);
    require(!core_buf_overflow(&text));
}

static void check_call(uint16_t tool, core_str_t args) {
    require(run_tools_bench_open(false));
    require(run_tools_bench_call_bytes(tool, 1, args) == EVTEST_OK);
    require(run_tools_bench_count(RUN_CALL_REPLY) <= 1u && run_tools_bench_count(RUN_ASKED) <= 1u);
    require(run_tools_bench_count(RUN_AGAIN_ASKED) == 0u);
    require(tool == RUN_TOOLS_HOLD || tool == RUN_TOOLS_OPEN || run_tools_bench_outputs() >= 1u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check_line(data, size);
    check_log(data, size);
    if (size == 0u || size > RUN_TOOLS_BENCH_ARGS_MAX) return 0;
    check_call(data[0] % (RUN_TOOLS_COUNT + 1u), (core_str_t){.ptr = (const char *)data + 1, .len = size - 1u});
    return 0;
}
