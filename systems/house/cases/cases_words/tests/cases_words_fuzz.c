#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "systems/house/cases/cases_words/cases_words.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { ARENA_BYTES = 65536, TEXT_BYTES = 1024, INPUT_MOST = 4096 };

static _Alignas(16) unsigned char arena_room[ARENA_BYTES];
static char text_room[TEXT_BYTES];
static char input[INPUT_MOST];
static const char *const levels[] = {"view", "contribute"};
static const cases_words_choice choice = {.name = "level", .words = levels, .wrong = "level is wrong", .count = 2, .first = 1};
static const cases_words_text_rule rule = {.name = "what", .wrong = "what is wrong", .least = 1, .most = 500, .long_text = true};

static void require(bool holds) {
    if (!holds) abort();
}

static void read_all(args_reader *reader) {
    uint32_t value = 0;
    int32_t day = 0;
    bool flag = false;
    core_str_t what = {0};
    if (cases_words_id(reader, "case", false, &value) == ARGS_GIVEN) require(value >= 1u);
    if (cases_words_offset(reader, &value) == ARGS_GIVEN) require(value <= CASES_WORDS_OFFSET_MOST);
    if (cases_words_day(reader, "due", &day) == ARGS_GIVEN) require(day >= CASES_WORDS_DAY_MIN && day <= CASES_WORDS_DAY_MAX);
    require(cases_words_pick(reader, &choice) <= 2u);
    if (cases_words_text(reader, &rule, &what) == ARGS_GIVEN) require(what.len >= 1u && what.len <= 500u);
    (void)cases_words_flag(reader, "done", &flag);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    size_t length = size < INPUT_MOST ? size : INPUT_MOST;
    memcpy(input, data, length);
    (void)cases_words_text_holds((core_str_t){input, length}, (length & 1u) != 0u);
    if (!core_arena_init(&arena, arena_room, sizeof arena_room) || !core_buf_init(&text, text_room, sizeof text_room)) return 0;
    if (args_open(&reader, &arena, (core_str_t){input, length}, &text)) read_all(&reader);
    return 0;
}
