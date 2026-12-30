#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/landwatch/tests/landwatch_kit.h"

enum { NEXT_FILE = 0xff, REWRITTEN_BYTES = 4194304, EQUAL_TREES = 100 };

typedef struct landwatch_plain {
    uint32_t compared;
    uint32_t alone;
    uint32_t unexplained;
    uint32_t wrong_greens;
} landwatch_plain;

static landwatch g_watch;
static char g_rewritten[REWRITTEN_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void put_word(landwatch_kit_file file, uint8_t byte) {
    static const char *const words[] = {
        "git:0000000000000000000000000000000000000001", "git:0000000000000000000000000000000000000101", "git:000000000000000000000000000000000000000f",
        "\t", "\n", "green", "red", "none", "unsteady", "their machine", "our machine", "check is not asked here", "our fault", "-", "60",
        "git:0000000000000000000000000000000000000101\tgreen\t60\t-\n", "git:0000000000000000000000000000000000000101\tred\t7\tlint\n",
        "git:000000000000000000000000000000000000000f\tred\t0\t//lib/a:a_test\n", "git:000000000000000000000000000000000000000f\tnone\t0\t-\n",
        "git:000000000000000000000000000000000000000e\tgreen\t4294967295\t-\n",
        "git:0000000000000000000000000000000000000101\tour fault\tNot asked.\n", "git:0000000000000000000000000000000000000101\tunsteady\tTwice.\n",
        "git:000000000000000000000000000000000000000f\tour machine\tFull.\n"};
    char one = (char)byte;
    bool word = byte < sizeof words / sizeof words[0];
    landwatch_kit_put(file, word ? core_str_from_cstr(words[byte]) : (core_str_t){&one, 1});
}

static void put_files(const uint8_t *data, size_t size) {
    uint32_t file = LANDWATCH_KIT_OURS;
    landwatch_kit_begin();
    if (data[0] % 2u == 1u) {
        landwatch_kit_greens(LANDWATCH_KIT_OURS, 1, EQUAL_TREES);
        landwatch_kit_greens(LANDWATCH_KIT_THEIRS, 1, EQUAL_TREES);
    }
    for (size_t place = 1; place < size && file < LANDWATCH_KIT_FILES; place++) {
        if (data[place] == NEXT_FILE) file++;
        else put_word(file, data[place]);
    }
}

static bool has_word(const landwatch_answer *answer) {
    return answer->said > LANDWATCH_NONE;
}

static landwatch_plain count_plainly(void) {
    landwatch_plain plain = {0};
    for (uint32_t index = 0; index < g_watch.count; index++) {
        const landwatch_row *row = &g_watch.rows[index];
        const landwatch_answer *here = &row->answers[LANDWATCH_HERE];
        const landwatch_answer *there = &row->answers[LANDWATCH_THERE];
        bool both = has_word(here) && has_word(there);
        plain.compared += both ? 1u : 0u;
        plain.alone += both ? 0u : 1u;
        if (!both || here->said == there->said) continue;
        plain.unexplained += row->reason == LANDWATCH_NO_REASON ? 1u : 0u;
        plain.wrong_greens += there->said == LANDWATCH_RED && row->reason == LANDWATCH_OUR_FAULT ? 1u : 0u;
    }
    return plain;
}

static void check_sum(const landwatch_sum *sum) {
    landwatch_plain plain = count_plainly();
    bool reached = plain.compared >= EQUAL_TREES && plain.unexplained + plain.wrong_greens == 0;
    landwatch_kit_require(sum->compared == plain.compared);
    landwatch_kit_require(sum->only[LANDWATCH_HERE] + sum->only[LANDWATCH_THERE] + sum->neither == plain.alone);
    landwatch_kit_require(sum->pairs[0][0] + sum->pairs[0][1] + sum->pairs[1][0] + sum->pairs[1][1] == plain.compared);
    landwatch_kit_require(sum->unexplained == plain.unexplained && sum->wrong_greens == plain.wrong_greens);
    landwatch_kit_require(sum->middle_s[LANDWATCH_HERE] <= sum->longest_s[LANDWATCH_HERE]);
    landwatch_kit_require(sum->middle_s[LANDWATCH_THERE] <= sum->longest_s[LANDWATCH_THERE]);
    landwatch_kit_require(sum->reached == reached);
}

static void check_first_file(void) {
    static const char *const words[] = {"", "\tnone\t", "\tgreen\t", "\tred\t"};
    core_buf_t text;
    landwatch_kit_require(core_buf_init(&text, g_rewritten, sizeof g_rewritten));
    for (uint32_t index = 0; index < g_watch.count; index++) {
        const landwatch_answer *answer = &g_watch.rows[index].answers[LANDWATCH_HERE];
        if (answer->said == LANDWATCH_NOT_TOLD) continue;
        core_buf_put_str(&text, g_watch.rows[index].tree);
        core_buf_put_str(&text, core_str_from_cstr(words[answer->said]));
        core_buf_put_u64(&text, answer->seconds);
        core_buf_put_char(&text, '\t');
        core_buf_put_str(&text, answer->check);
        core_buf_put_char(&text, '\n');
    }
    landwatch_kit_require(core_str_eq(core_buf_str(&text), landwatch_kit_text(LANDWATCH_KIT_OURS)));
}

static bool count_line(void *context, const char *text, size_t length) {
    uint32_t *lines = context;
    ++*lines;
    return length > 0 && text[length - 1u] == '\n';
}

static void check_report(const landwatch_sum *sum) {
    enum { FIXED_LINES = 12 };
    uint32_t lines = 0;
    landwatch_kit_require(landwatch_write(&g_watch, sum, &(landwatch_out){&lines, count_line}));
    landwatch_kit_require(lines == FIXED_LINES + sum->unexplained + sum->wrong_greens);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    landwatch_sum sum;
    if (size == 0) return 0;
    put_files(data, size);
    if (!landwatch_kit_build(&g_watch)) return 0;
    sum = landwatch_add_up(&g_watch);
    check_sum(&sum);
    check_first_file();
    check_report(&sum);
    return 0;
}
