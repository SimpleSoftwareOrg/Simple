#include "tools/landwatch/tests/landwatch_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"

enum { TEXT_BYTES = 4194304, TREE_DIGITS = 40, TEN = 10 };

static char g_storage[LANDWATCH_KIT_FILES][TEXT_BYTES];
static core_buf_t g_texts[LANDWATCH_KIT_FILES];

void landwatch_kit_require(bool holds) {
    if (!holds) abort();
}

void landwatch_kit_begin(void) {
    for (uint32_t file = 0; file < LANDWATCH_KIT_FILES; file++) landwatch_kit_require(core_buf_init(&g_texts[file], g_storage[file], TEXT_BYTES));
}

void landwatch_kit_put(landwatch_kit_file file, core_str_t text) {
    core_buf_put_str(&g_texts[file], text);
    landwatch_kit_require(!core_buf_overflow(&g_texts[file]));
}

static void put(landwatch_kit_file file, const char *text) {
    landwatch_kit_put(file, core_str_from_cstr(text));
}

void landwatch_kit_tree(landwatch_kit_file file, uint32_t number) {
    static const char digits[] = "0123456789";
    char name[TREE_DIGITS];
    uint32_t rest = number;
    for (uint32_t place = TREE_DIGITS; place > 0; place--) {
        name[place - 1u] = digits[rest % TEN];
        rest /= TEN;
    }
    put(file, "git:");
    landwatch_kit_put(file, (core_str_t){name, sizeof name});
}

void landwatch_kit_line(landwatch_kit_file file, const landwatch_kit_told *told) {
    landwatch_kit_tree(file, told->number);
    put(file, "\t");
    put(file, told->word);
    put(file, "\t");
    core_buf_put_u64(&g_texts[file], told->seconds);
    put(file, "\t");
    put(file, told->check);
    put(file, "\n");
}

void landwatch_kit_greens(landwatch_kit_file file, uint32_t first, uint32_t last) {
    for (uint32_t number = first; number <= last; number++) landwatch_kit_line(file, &(landwatch_kit_told){number, "green", 60, "-"});
}

void landwatch_kit_reason(uint32_t number, const char *word, const char *sentence) {
    landwatch_kit_tree(LANDWATCH_KIT_REASONS, number);
    put(LANDWATCH_KIT_REASONS, "\t");
    put(LANDWATCH_KIT_REASONS, word);
    put(LANDWATCH_KIT_REASONS, "\t");
    put(LANDWATCH_KIT_REASONS, sentence);
    put(LANDWATCH_KIT_REASONS, "\n");
}

core_str_t landwatch_kit_text(landwatch_kit_file file) {
    return core_buf_str(&g_texts[file]);
}

landwatch_refusal landwatch_kit_read(landwatch *watch) {
    landwatch_refusal refusal;
    memset(watch, 0, sizeof *watch);
    refusal = landwatch_read_answers(watch, LANDWATCH_HERE, landwatch_kit_text(LANDWATCH_KIT_OURS));
    if (refusal.fault != LANDWATCH_GOOD) return refusal;
    refusal = landwatch_read_answers(watch, LANDWATCH_THERE, landwatch_kit_text(LANDWATCH_KIT_THEIRS));
    if (refusal.fault != LANDWATCH_GOOD) return refusal;
    return landwatch_read_reasons(watch, landwatch_kit_text(LANDWATCH_KIT_REASONS));
}

bool landwatch_kit_build(landwatch *watch) {
    return landwatch_kit_read(watch).fault == LANDWATCH_GOOD;
}
