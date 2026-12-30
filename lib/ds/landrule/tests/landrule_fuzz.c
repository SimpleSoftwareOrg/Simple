#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landline/landline.h"
#include "lib/ds/landrule/landrule.h"
#include "lib/ds/landrule/tests/landrule_kit.h"

enum { START = 1, RECORD = 2, HALF = 128, KINDS = 14, CHECKS = 20, WAITING = 24, SECONDS = 16, STEPS = 4096, CLASSES = 3, ALONE = 4 };

static landline g_line;
static landline g_before;
static uint32_t g_now;

typedef void (*fuzz_move)(uint8_t detail);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t seat_of(uint8_t detail) {
    return g_line.count == 0 ? 0 : g_line.changes[detail % g_line.count].seat;
}

static uint32_t depth_of(uint8_t detail) {
    return detail % (landline_waiting(&g_line) + 1u);
}

static uint32_t stack_of(uint8_t detail) {
    uint32_t waiting = landline_waiting(&g_line);
    return detail % ((waiting < LANDRULE_REPAIRS ? waiting : LANDRULE_REPAIRS) + 1u);
}

static const landline_build *row_of(uint8_t detail) {
    return &g_line.builds[detail % LANDLINE_BUILDS];
}

static bool is_current(const landline_build *build) {
    uint32_t depth;
    return build->number != 0 && landline_depth_of(&g_line, build->digest, &depth);
}

static void join_next(uint32_t detail) {
    static const uint16_t repairs[CLASSES] = {LANDLINE_USUAL, LANDLINE_REPAIR_OF_LATEST, LANDLINE_REPAIR_FOR_PRODUCTION};
    (void)rulekit_join_as(&g_line, g_line.newest_seat + 1u, repairs[detail % CLASSES], detail / CLASSES % ALONE == 1);
}

static void join(uint8_t detail) {
    join_next(detail);
}

static void leave(uint8_t detail) {
    (void)rulekit_leave(&g_line, seat_of(detail));
}

static void hold(uint8_t detail) {
    (void)rulekit_hold(&g_line, seat_of(detail), seat_of(detail / SECONDS));
}

static void open_landing(uint8_t detail) {
    (void)rulekit_open(&g_line, depth_of(detail));
}

static void land(uint8_t detail) {
    uint32_t depth = g_line.landing != 0 ? g_line.landing : depth_of(detail);
    (void)landline_apply(&g_line, &(landline_fact){.kind = LANDLINE_LANDED, .digest = landline_digest(&g_line, depth)});
}

static void move_main(uint8_t detail) {
    if (detail % LANDRULE_BATCH == 0) (void)rulekit_main_moved(&g_line, g_line.main_number + 1u);
}

static void redden(uint8_t detail) {
    (void)rulekit_main_red(&g_line, detail % CHECKS, g_now);
}

static void unmark(uint8_t detail) {
    if (g_line.mark_count != 0) (void)rulekit_main_green(&g_line, g_line.marks[detail % g_line.mark_count].check);
}

static void start(uint8_t detail) {
    (void)rulekit_start(&g_line, g_line.newest_build + 1u, stack_of(detail), g_now);
}

static void end(uint8_t detail) {
    uint32_t reds = detail < HALF ? 0 : detail % CHECKS;
    (void)rulekit_end(&g_line, row_of(detail)->number, (landline_how)(1u + detail / LANDLINE_BUILDS % LANDLINE_VOID), reds);
}

static void end_seen(uint8_t detail) {
    (void)rulekit_end_seen(&g_line, row_of(detail)->number, detail / HALF, detail / (HALF / 2) % 2u);
}

static void clear(uint8_t detail) {
    for (uint32_t index = 0; index <= detail % LANDLINE_NAMED_REDS; index++) (void)rulekit_clear(&g_line, row_of(detail)->number, KIT_CHECK + index);
}

static void build_green(uint8_t detail) {
    (void)rulekit_green(&g_line, g_line.newest_build + 1u, stack_of(detail), g_now);
}

static void pass_time(uint8_t detail) {
    g_now += (uint32_t)detail * SECONDS;
}

static const fuzz_move moves[KINDS] = {
    join, leave, hold, open_landing, land, move_main, redden, unmark, start, end, end_seen, clear, build_green, pass_time,
};

static bool is_green(const landline_build *build) {
    uint32_t cleared = 0;
    for (uint32_t bits = build->cleared; bits != 0; bits &= bits - 1u) cleared++;
    return build->how == LANDLINE_DONE && build->required > 0 && build->seen == build->required && cleared == build->reds;
}

static bool mends_main(const landline_build *build, uint32_t depth) {
    bool repair = false;
    bool after = true;
    for (uint32_t index = 0; index < depth; index++) repair = repair || g_line.changes[index].repair != 0;
    for (uint32_t index = 0; index < g_line.mark_count; index++) after = after && g_line.marks[index].time_s < build->started_s;
    return g_line.mark_count == 0 || (repair && after);
}

static bool may_stand(uint32_t depth) {
    uint32_t alone = 0;
    for (uint32_t index = 0; index < depth; index++) alone += g_line.changes[index].alone;
    return depth == 1 || alone == 0;
}

static uint32_t deepest(void) {
    uint32_t most = 0;
    for (uint32_t index = 0; index < LANDLINE_BUILDS && g_line.landing == 0; index++) {
        const landline_build *build = &g_line.builds[index];
        uint32_t depth;
        if (build->number == 0 || !landline_depth_of(&g_line, build->digest, &depth)) continue;
        if (depth > most && may_stand(depth) && is_green(build) && mends_main(build, depth)) most = depth;
    }
    return most;
}

static void check_landing(void) {
    landrule_landing landing = landrule_may_land(&g_line);
    require(landing.depth == deepest());
    require((landing.depth != 0) == (landing.reason == LANDRULE_LANDS));
}

static void check_void(uint32_t number) {
    bool found = false;
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &g_line.builds[index];
        if (build->number != number) continue;
        found = number != 0 && build->how == LANDLINE_RUNNING && build->started_s + LANDRULE_VOID_S <= g_now;
    }
    require(found);
}

static void check_missing(const landrule_build *next) {
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        const landline_build *build = &g_line.builds[index];
        if (build->number == 0 || build->digest != next->digest) continue;
        require(build->how != LANDLINE_RUNNING && !(is_green(build) && mends_main(build, next->depth)));
    }
}

static void check_start(const landrule_build *next) {
    uint32_t most = g_line.mark_count == 0 ? LANDRULE_BUILDS * LANDRULE_BATCH : LANDRULE_REPAIRS;
    uint32_t running = 0;
    require(next->digest != 0 && next->digest == landline_digest(&g_line, next->depth));
    require(next->depth != 0 && next->depth <= most && may_stand(next->depth));
    require(g_line.mark_count == 0 || g_line.changes[next->depth - 1u].repair != 0);
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        if (is_current(&g_line.builds[index]) && g_line.builds[index].how == LANDLINE_RUNNING) running++;
    }
    require(running < LANDRULE_BUILDS);
}

static landrule_build check(void) {
    landrule_build next;
    memcpy(&g_before, &g_line, sizeof g_before);
    next = landrule_next_build(&g_line, g_now);
    check_landing();
    if (next.step == LANDRULE_VOID) check_void(next.number);
    if (next.step == LANDRULE_START) {
        check_start(&next);
        check_missing(&next);
    }
    require(memcmp(&g_before, &g_line, sizeof g_line) == 0);
    if (next.step == LANDRULE_START) require(rulekit_start(&g_before, g_line.newest_build + 1u, next.depth, g_now) == LANDLINE_APPLIED);
    return next;
}

static void end_running(void) {
    for (uint32_t index = 0; index < LANDLINE_BUILDS; index++) {
        uint32_t number = g_line.builds[index].number;
        (void)rulekit_end(&g_line, number, LANDLINE_DONE, 0);
        for (uint32_t red = 0; red < LANDLINE_NAMED_REDS; red++) (void)rulekit_clear(&g_line, number, KIT_CHECK + red);
    }
}

static bool advance(void) {
    landrule_build next = check();
    landrule_landing landing = landrule_may_land(&g_line);
    g_now++;
    if (next.step == LANDRULE_VOID) return rulekit_end(&g_line, next.number, LANDLINE_VOID, 0) == LANDLINE_APPLIED;
    if (landing.depth != 0) return rulekit_land(&g_line, landing.depth) == LANDLINE_APPLIED;
    return next.step == LANDRULE_START && rulekit_start(&g_line, g_line.newest_build + 1u, next.depth, g_now) == LANDLINE_APPLIED;
}

static void check_that_all_land(void) {
    uint32_t steps = 0;
    if (g_line.landing != 0) land(0);
    end_running();
    for (; advance(); steps++) {
        require(steps < STEPS);
        end_running();
    }
    require(landline_waiting(&g_line) == 0 || g_line.main_number == 0 || (g_line.mark_count != 0 && g_line.changes[0].repair == 0));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t first = size == 0 ? 0 : data[0];
    if (!rulekit_begin(&g_line, 0)) abort();
    for (uint32_t seat = 1; seat <= first % WAITING; seat++) join_next(seat * first);
    g_now = SECONDS;
    if (size == 0 && !rulekit_begin_repairs(&g_line, g_now)) abort();
    if (first >= HALF) memset(&g_line, 0, sizeof g_line);
    for (size_t at = START; at + RECORD <= size; at += RECORD) {
        moves[data[at] % KINDS](data[at + 1u]);
        check();
    }
    check_that_all_land();
    return 0;
}
