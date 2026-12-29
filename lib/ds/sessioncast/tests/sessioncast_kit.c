#include "lib/ds/sessioncast/tests/sessioncast_kit.h"

#include <string.h>

enum { GUARD_BYTE = 0xA5, ROWS = SESSIONCAST_KIT_ROWS + 2 };

static sessioncast_row g_rows[ROWS];
static uint32_t g_capacity;
static uint32_t g_clock;

void sessioncast_kit_begin(uint32_t capacity) {
    memset(g_rows, GUARD_BYTE, sizeof g_rows);
    memset(g_rows + 1, 0, capacity * sizeof g_rows[0]);
    g_capacity = capacity;
    g_clock = 0;
}

sessioncast_who sessioncast_kit_who(uint32_t lines) {
    return (sessioncast_who){.role = SESSIONCAST_KIT_ROLE, .model = SESSIONCAST_KIT_MODEL, .lines = lines};
}

sessioncast_figures sessioncast_kit_all(uint32_t value) {
    sessioncast_figures figures;
    for (uint32_t index = 0; index < SESSIONCAST_FIGURES; index++) figures.of[index] = value;
    return figures;
}

sessioncast_figures sessioncast_kit_only(uint32_t figure, uint32_t value) {
    sessioncast_figures figures = sessioncast_kit_all(DEMAND_UNKNOWN);
    figures.of[figure] = value;
    return figures;
}

bool sessioncast_kit_add(sessioncast_who who, sessioncast_figures used, bool stopped) {
    sessioncast_end end = {.who = who, .stopped = stopped, .used = used};
    g_clock++;
    end.ended_at = g_clock;
    return sessioncast_add(g_rows + 1, g_capacity, &end);
}

bool sessioncast_kit_run(uint32_t lines, uint32_t value) {
    return !sessioncast_kit_add(sessioncast_kit_who(lines), sessioncast_kit_all(value), false);
}

bool sessioncast_kit_stop(uint32_t lines, uint32_t value) {
    return !sessioncast_kit_add(sessioncast_kit_who(lines), sessioncast_kit_all(value), true);
}

sessioncast_answer sessioncast_kit_ask(sessioncast_who who, sessioncast_figures first) {
    sessioncast_question question = {.who = who, .first = first};
    return sessioncast_expect(g_rows + 1, g_capacity, &question);
}

static sessioncast_answer ask_lines(uint32_t lines) {
    return sessioncast_kit_ask(sessioncast_kit_who(lines), sessioncast_kit_all(DEMAND_UNKNOWN));
}

sessioncast_forecast sessioncast_kit_time(uint32_t lines) {
    return ask_lines(lines).of[SESSIONCAST_TIME_MS];
}

sessioncast_forecast sessioncast_kit_peak(uint32_t lines) {
    return ask_lines(lines).of[SESSIONCAST_PEAK_KIB];
}

uint32_t sessioncast_kit_used_rows(void) {
    static const sessioncast_row empty;
    uint32_t used = 0;
    for (uint32_t index = 1; index <= g_capacity; index++) used += memcmp(&g_rows[index], &empty, sizeof empty) != 0 ? 1u : 0u;
    return used;
}

bool sessioncast_kit_outside_untouched(void) {
    static sessioncast_row guard;
    memset(&guard, GUARD_BYTE, sizeof guard);
    for (uint32_t index = g_capacity + 1; index < ROWS; index++) {
        if (memcmp(&g_rows[index], &guard, sizeof guard) != 0) return false;
    }
    return memcmp(&g_rows[0], &guard, sizeof guard) == 0;
}

static uint64_t plain_need(const sessioncast_mix *mix, uint32_t together) {
    uint64_t rest = 0;
    uint64_t largest = 0;
    uint64_t second = 0;
    for (uint32_t index = 0; index < together; index++) {
        const demand_session *session = &mix->sessions[index % mix->count];
        uint64_t rest_kib = session->rest.safe_memory_kib;
        uint64_t extra = session->safe_peak_kib > rest_kib ? session->safe_peak_kib - rest_kib : 0;
        rest += rest_kib;
        if (extra > largest) {
            second = largest;
            largest = extra;
        } else if (extra > second) {
            second = extra;
        }
    }
    return rest + largest + second;
}

uint32_t sessioncast_kit_plain_fit(const sessioncast_mix *mix) {
    uint32_t together = 0;
    while (together < mix->most && plain_need(mix, together + 1) <= mix->memory_kib) together++;
    return together;
}
