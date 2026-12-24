#include "tools/landtrial/landtrial.h"

enum { LABEL = 50, CELL = 13, HUNDRED = 100, TEN = 10, MINUTE_S = 60 };

typedef enum { FOR_EACH_SEED = 0, FOR_EACH_LANDING, A_WAIT, WHOLE } share;

typedef struct row {
    const char *label;
    landtrial_measure measure;
    share share;
    uint32_t unit;
} row;

static const row rows[] = {
    {"wrong blame", LANDTRIAL_WRONG_BLAME, FOR_EACH_SEED, 1},
    {"wrong blame, worst seed", LANDTRIAL_WRONG_BLAME_WORST, WHOLE, 1},
    {"wrongly landed", LANDTRIAL_WRONGLY_LANDED, FOR_EACH_SEED, 1},
    {"wrongly landed, worst seed", LANDTRIAL_WRONGLY_LANDED_WORST, WHOLE, 1},
    {"landed, makes a check red now and then", LANDTRIAL_LANDED_UNSTEADY, FOR_EACH_SEED, 1},
    {"wait, median, minutes", LANDTRIAL_MEDIAN_S, A_WAIT, MINUTE_S},
    {"wait, 90th of 100, minutes", LANDTRIAL_90TH_S, A_WAIT, MINUTE_S},
    {"wait, longest, minutes", LANDTRIAL_LONGEST_S, A_WAIT, MINUTE_S},
    {"sent back", LANDTRIAL_SENT_BACK, FOR_EACH_SEED, 1},
    {"left over at the end", LANDTRIAL_LEFT_OVER, FOR_EACH_SEED, 1},
    {"build work for each landing, minutes", LANDTRIAL_BUILD_WORK_S, FOR_EACH_LANDING, MINUTE_S},
    {"builds for each landing", LANDTRIAL_BUILDS, FOR_EACH_LANDING, 1},
    {"runs of single checks", LANDTRIAL_RUNS, FOR_EACH_SEED, 1},
    {"waited for a red main they do not touch, minutes", LANDTRIAL_UNTOUCHED_S, FOR_EACH_SEED, MINUTE_S},
};

static const char *const names[LANDTRIAL_SIMPLE_RULES] = {"one after another, repeats on the same machine", "one after another, repeats on another machine",
                                                          "batches of 8, repeats on the same machine", "batches of 8, repeats on another machine"};
static const char columns[] = "                                                  one, same    one, other   8, same      8, other     the order\n";

static void put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void pad(core_buf_t *text, size_t from, size_t width) {
    while (core_buf_len(text) < from + width && !core_buf_overflow(text)) core_buf_put_char(text, ' ');
}

static void put_number(core_buf_t *text, uint64_t hundredths) {
    core_buf_put_u64(text, hundredths / HUNDRED);
    core_buf_put_char(text, '.');
    core_buf_put_u64(text, hundredths / TEN % TEN);
    core_buf_put_u64(text, hundredths % TEN);
}

static void put_cell(core_buf_t *text, const row *line, const landtrial_sum *sum, uint32_t seeds) {
    const uint64_t shares = (line->share == FOR_EACH_LANDING ? sum->all[LANDTRIAL_LANDED] : seeds) * line->unit;
    const bool has_waits = sum->all[LANDTRIAL_WORLDS_WITHOUT_LANDING] == 0;
    if (!has_waits && (line->share == FOR_EACH_LANDING || line->share == A_WAIT)) put(text, "none");
    else if (line->share == WHOLE) core_buf_put_u64(text, sum->all[line->measure]);
    else put_number(text, (sum->all[line->measure] * HUNDRED + shares / 2u) / shares);
}

static void put_row(core_buf_t *text, const row *line, const landtrial_sum *rules, uint32_t seeds) {
    const size_t from = core_buf_len(text);
    put(text, line->label);
    for (uint32_t rule = 0; rule < LANDTRIAL_RULES; rule++) {
        pad(text, from, LABEL + (size_t)CELL * rule);
        put_cell(text, line, &rules[rule], seeds);
    }
    put(text, "\n");
}

static void put_failures(core_buf_t *text, const char *name, uint32_t failures) {
    static const char *const words[] = {"wrongly landed", "wrong blame", "90th wait", "build work", "nothing landed or changes left over"};
    const char *before = ": ";
    put(text, name);
    for (uint32_t bit = 0; bit < sizeof words / sizeof words[0]; bit++) {
        if ((failures >> bit & 1u) == 0) continue;
        put(text, before);
        put(text, words[bit]);
        before = ", ";
    }
}

static void put_case(core_buf_t *text, const landtrial_request *request, const landtrial_room *room, uint32_t index) {
    const landtrial_case *tried = &request->cases[index];
    const uint32_t failures = room->failures[index];
    put(text, tried->name);
    put(text, tried->is_only_shown ? " (only shown, no condition): " : ": ");
    put_number(text, room->rules[LANDTRIAL_ORDER].all[LANDTRIAL_GUILTY_PERMILLE] * TEN / request->seeds);
    put(text, "% of the changes are guilty, ");
    put_number(text, room->rules[LANDTRIAL_ORDER].all[LANDTRIAL_OVERLAP_PERMILLE] * TEN / request->seeds);
    put(text, "% of the pairs overlap\n");
    put(text, columns);
    for (uint32_t line = 0; line < sizeof rows / sizeof rows[0]; line++) put_row(text, &rows[line], room->rules, request->seeds);
    put(text, "compared with: ");
    put(text, names[landtrial_best_simple(room->rules)]);
    put_failures(text, failures == 0 ? "; all conditions hold" : "; failed", failures);
    put(text, "\n\n");
}

bool landtrial_write(landtrial_room *room, const landtrial_request *request, core_buf_t *text) {
    const char *before = "not reached: ";
    if (request->case_count > LANDTRIAL_CASES || request->seeds == 0) return false;
    for (uint32_t index = 0; index < request->case_count; index++) {
        if (!landtrial_run_case(room, request, &request->cases[index])) return false;
        room->failures[index] = landtrial_failures(&room->rules[LANDTRIAL_ORDER], &room->rules[landtrial_best_simple(room->rules)]);
        put_case(text, request, room, index);
    }
    for (uint32_t index = 0; index < request->case_count; index++) {
        if (room->failures[index] == 0 || request->cases[index].is_only_shown) continue;
        put(text, before);
        put_failures(text, request->cases[index].name, room->failures[index]);
        before = "; ";
    }
    put(text, before[0] == ';' ? "\n" : "reached\n");
    return !core_buf_overflow(text);
}
