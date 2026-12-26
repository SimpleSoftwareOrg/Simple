#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/gitrows/tests/gitrows_kit.h"

enum { FUZZ_HEAD = 2, PRINT_ROOM = 512 };

static const core_str_t g_parts[] = {
    {GITROWS_KIT_OBJECT, 40},
    {" missing\n", 9},
    {" blob 3\n", 8},
    {" tree 0\n", 8},
    {"abc", 3},
    {"\n", 1},
    {" ", 1},
    {"x", 1},
    {GITROWS_KIT_OBJECT " commit 3\nabc\n", 54},
    {GITROWS_KIT_OBJECT " tag 0\n\n", 48},
};

static gitrows_contents g_contents;
static char g_print[PRINT_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *word_of(gitrows_type type) {
    switch (type) {
        case GITROWS_BLOB: return " blob ";
        case GITROWS_TREE: return " tree ";
        case GITROWS_COMMIT: return " commit ";
        case GITROWS_TAG: return " tag ";
        case GITROWS_NO_TYPE:
        default: return " missing";
    }
}

static core_str_t print_piece(gitrows_answer answer, const gitrows_piece *piece) {
    core_buf_t into;
    if (answer == GITROWS_BYTES) return piece->bytes;
    if (answer == GITROWS_WHOLE) return core_str_from_cstr("\n");
    gitrows_kit_require(core_buf_init(&into, g_print, sizeof g_print));
    core_buf_put_str(&into, piece->object);
    core_buf_put_str(&into, core_str_from_cstr(word_of(piece->type)));
    if (answer == GITROWS_OBJECT) core_buf_put_u64(&into, piece->size);
    core_buf_put_char(&into, '\n');
    return core_buf_str(&into);
}

static void check_end(core_str_t rest, gitrows_answer answer) {
    gitrows_piece piece;
    uint64_t number = g_contents.number;
    if (answer == GITROWS_MORE) {
        gitrows_kit_require(rest.len == 0);
        return;
    }
    gitrows_kit_require(!gitrows_contents_over(&g_contents));
    gitrows_kit_require(gitrows_contents_next(&g_contents, &rest, &piece) == answer && piece.number == number);
    gitrows_kit_require(gitrows_contents_next(&g_contents, &rest, &piece) == answer && piece.number == number);
}

static bool goes_on(gitrows_answer answer) {
    return answer != GITROWS_MORE && answer < GITROWS_BAD_ROW;
}

static void check_text(core_str_t text, size_t cut) {
    core_str_t rest = text;
    core_str_t before = text;
    gitrows_piece piece;
    gitrows_answer answer;
    memset(&g_contents, 0, sizeof g_contents);
    for (answer = gitrows_contents_next(&g_contents, &rest, &piece); goes_on(answer);
         answer = gitrows_contents_next(&g_contents, &rest, &piece)) {
        gitrows_kit_require(core_str_eq(print_piece(answer, &piece), (core_str_t){before.ptr, before.len - rest.len}));
        before = rest;
    }
    check_end(rest, answer);
    gitrows_kit_require(gitrows_kit_same(gitrows_kit_read_contents, text, cut % (text.len + 1u), GITROWS_KIT_PIECE));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const gitrows_kit_parts parts = {g_parts, sizeof g_parts / sizeof g_parts[0]};
    size_t cut;
    if (size < FUZZ_HEAD) return 0;
    cut = data[0] * 256u + data[1];
    data += FUZZ_HEAD;
    size -= FUZZ_HEAD;
    check_text((core_str_t){(const char *)data, size < GITROWS_KIT_PIECE ? size : GITROWS_KIT_PIECE}, cut);
    check_text(gitrows_kit_spell(&parts, data, size), cut);
    return 0;
}
